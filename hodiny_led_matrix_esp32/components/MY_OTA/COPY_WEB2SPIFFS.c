/*
 * COPY_WEB2SPIFFS.c
 *
 *  Created on: 4. 9. 2025
 *      Author: marcel
 */

// web_to_spiffs.c
// komentare bez diakritiky

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h> // pro strcasecmp/strncasecmp
#include <sys/stat.h>
#include <unistd.h>

#include "esp_crt_bundle.h"
#include "esp_err.h"
#include "esp_http_client.h"
#include "esp_log.h"

#include "../MY_MAX7219/include/MY_MAX7219.h"
#include "MY_OTA.h"
#include "OTA_PATHS.h"

// #include "esp_vfs.h"

static const char *TAG = "COPY_WEB2SPIFFS";

// mkdir -p pro cilovy adresar
static int mkdir_p(const char *path) {
	char tmp[256];
	size_t len = strnlen(path, sizeof(tmp) - 1);
	if (len == 0 || len >= sizeof(tmp)) return -1;
	memcpy(tmp, path, len + 1);
	// odstrihnout pripadny trailing slash
	if (tmp[len - 1] == '/') tmp[len - 1] = 0;
	for (char *p = tmp + 1; *p; ++p) {
		if (*p == '/') {
			*p = 0;
			mkdir(tmp, 0775);
			*p = '/';
		}
	}
	// final mkdir (nevadi pokud uz existuje)
	mkdir(tmp, 0775);
	return 0;
}

// hlavni funkce: stahne URL a ulozi do dst_path ve SPIFFS pres .tmp a rename
esp_err_t download_to_spiffs(const char *url, const char *dst_path) {
	if (!url || !dst_path) return ESP_ERR_INVALID_ARG;

	// ensure parent dir
	char dir[256];
	strncpy(dir, dst_path, sizeof(dir));
	dir[sizeof(dir) - 1] = 0;
	char *slash = strrchr(dir, '/');
	if (slash) {
		*slash = 0;
		mkdir_p(dir);
	}

	esp_http_client_config_t cfg = {
	    .url = url,
	    .timeout_ms = 20000,
	    .keep_alive_enable = true,
	    .crt_bundle_attach = esp_crt_bundle_attach,
	    .disable_auto_redirect = false, // kdyby server vracel 30x
	};
	esp_http_client_handle_t cli = esp_http_client_init(&cfg);
	if (!cli) return ESP_ERR_NO_MEM;

	// nektere servery chteji slusny UA
	esp_http_client_set_header(cli, "User-Agent", "esp32/esp-idf");

	esp_err_t err = esp_http_client_open(cli, 0);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "http open fail: %s", esp_err_to_name(err));
		esp_http_client_cleanup(cli);
		return err;
	}

	// DULEZITE: nacti hlavicky, at je k dispozici status code
	int hdr = esp_http_client_fetch_headers(cli);
	if (hdr < 0) {
		ESP_LOGE(TAG, "fetch headers fail");
		esp_http_client_close(cli);
		esp_http_client_cleanup(cli);
		return ESP_FAIL;
	}

	int sc = esp_http_client_get_status_code(cli);
	if (sc < 200 || sc >= 300) {
		ESP_LOGE(TAG, "http status %d", sc);
		esp_http_client_close(cli);
		esp_http_client_cleanup(cli);
		return ESP_FAIL;
	}

	// docasny soubor
	char tmp_path[300];
	snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", dst_path);
	FILE *f = fopen(tmp_path, "wb");
	if (!f) {
		ESP_LOGE(TAG, "fopen fail: %s", tmp_path);
		esp_http_client_close(cli);
		esp_http_client_cleanup(cli);
		return ESP_FAIL;
	}

	const size_t CHUNK = 2048;
	uint8_t *buf = (uint8_t *)malloc(CHUNK);
	if (!buf) {
		ESP_LOGE(TAG, "no mem");
		fclose(f);
		unlink(tmp_path);
		esp_http_client_close(cli);
		esp_http_client_cleanup(cli);
		return ESP_ERR_NO_MEM;
	}

	size_t written = 0;
	while (1) {
		int r = esp_http_client_read(cli, (char *)buf, CHUNK);
		if (r > 0) {
			if (fwrite(buf, 1, r, f) != (size_t)r) {
				ESP_LOGE(TAG, "fwrite fail at %u", (unsigned)written);
				free(buf);
				fclose(f);
				unlink(tmp_path);
				esp_http_client_close(cli);
				esp_http_client_cleanup(cli);
				return ESP_FAIL;
			}
			written += r;
			continue;
		}
		if (r == 0) break; // EOF
		// r < 0
		ESP_LOGE(TAG, "http read error");
		free(buf);
		fclose(f);
		unlink(tmp_path);
		esp_http_client_close(cli);
		esp_http_client_cleanup(cli);
		return ESP_FAIL;
	}

	free(buf);
	fflush(f);
	fsync(fileno(f));
	fclose(f);
	esp_http_client_close(cli);
	esp_http_client_cleanup(cli);

	// neber prazdny soubor jako chybu
	// if (written == 0) {
	//     ESP_LOGE(TAG, "empty body");
	//     unlink(tmp_path);
	//     return ESP_ERR_INVALID_SIZE;
	// }

	// SPIFFS: rename na existujici cil selhava -> nejdrive cil smaz
	unlink(dst_path); // ignoruj navrat; cil nemusel existovat

	if (rename(tmp_path, dst_path) != 0) {
		// fallback: kdyby rename stejne selhal, prekopiruj data rucne
		FILE *rf = fopen(tmp_path, "rb");
		FILE *wf = fopen(dst_path, "wb");
		if (!rf || !wf) {
			if (rf) fclose(rf);
			if (wf) fclose(wf);
			ESP_LOGE(TAG, "rename fail %s -> %s", tmp_path, dst_path);
			unlink(tmp_path);
			return ESP_FAIL;
		}
		uint8_t buf2[2048];
		size_t r2;
		while ((r2 = fread(buf2, 1, sizeof(buf2), rf)) > 0) {
			if (fwrite(buf2, 1, r2, wf) != r2) {
				ESP_LOGE(TAG, "copy fallback fwrite fail");
				fclose(rf);
				fclose(wf);
				unlink(tmp_path);
				return ESP_FAIL;
			}
		}
		fflush(wf);
		fsync(fileno(wf));
		fclose(rf);
		fclose(wf);
		unlink(tmp_path);
	}

	ESP_LOGI(TAG, "ok: %s (%u B)", dst_path, (unsigned)written);
	return ESP_OK;
}

/*
Priklad pouziti:

// 1) (volitelne) mount SPIFFS, pokud ho nemas jinde
ESP_ERROR_CHECK(spiffs_mount_if_needed("/spiffs", NULL));

// 2) stazeni favicon.ico do /spiffs
ESP_ERROR_CHECK(download_to_spiffs(
    "https://example.com/static/favicon.ico",
    "/spiffs/favicon.ico"));

// 3) stazeni html
ESP_ERROR_CHECK(download_to_spiffs(
    "https://example.com/web/index.html",
    "/spiffs/index.html"));
*/

// --- COPY_WEB2SPIFFS.c: seznam -> kopirovani do SPIFFS ---------------------

// predpokladame, ze uz mas v tomto souboru download_to_spiffs()
// pokud ne, vloz sem pred tim definici download_to_spiffs(...)

static const char *TAG_LIST = "WEB_LIST";

// helper: orez whitespace zleva/ zprava (in place)
static char *trim(char *s) {
	if (!s) return s;
	while (isspace((unsigned char)*s)) s++;
	if (*s == 0) return s;
	char *e = s + strlen(s) - 1;
	while (e > s && isspace((unsigned char)*e)) *e-- = 0;
	return s;
}

// helper: preskocime protected soubory (podle basenamu)
static bool should_skip_file(const char *path) {
	const char *b = strrchr(path, '/');
	b = b ? b + 1 : path;
	return strcasecmp(b, "config.ini") == 0 || strcasecmp(b, "event.ini") == 0 || strcasecmp(b, "events.json") == 0;
}

// stahne textovy soubor (files.txt) do RAM a vrati malloc buffer (nutne free)
static char *http_get_text(const char *url) {
	esp_http_client_config_t cfg = {
	    .url = url,
	    .timeout_ms = 20000, // trochu delsi timeout
	    .keep_alive_enable = true,
	    .crt_bundle_attach = esp_crt_bundle_attach,
	    .disable_auto_redirect = false, // pro 301/302
	};
	esp_http_client_handle_t cli = esp_http_client_init(&cfg);
	if (!cli) {
		ESP_LOGE(TAG_LIST, "init fail");
		return NULL;
	}

	// volitelny UA nektere servery to chteji
	esp_http_client_set_header(cli, "User-Agent", "esp32/esp-idf");

	esp_err_t err = esp_http_client_open(cli, 0);
	if (err != ESP_OK) {
		ESP_LOGE(TAG_LIST, "open fail: %s", esp_err_to_name(err));
		esp_http_client_cleanup(cli);
		return NULL;
	}

	// tady si vynutime nacteni hlavicek (status, len, atd.)
	int hdr = esp_http_client_fetch_headers(cli);
	if (hdr < 0) {
		ESP_LOGE(TAG_LIST, "fetch headers fail");
		esp_http_client_close(cli);
		esp_http_client_cleanup(cli);
		return NULL;
	}

	int sc = esp_http_client_get_status_code(cli);
	if (sc < 200 || sc >= 300) {
		ESP_LOGE(TAG_LIST, "HTTP %d", sc);
		esp_http_client_close(cli);
		esp_http_client_cleanup(cli);
		return NULL;
	}

	// zjisti content-length (muze byt -1 pro chunked)
	int expected = esp_http_client_get_content_length(cli);
	if (expected <= 0) expected = 1024;

	int cap = expected + 1;
	char *buf = (char *)malloc(cap);
	if (!buf) {
		ESP_LOGE(TAG_LIST, "no mem");
		esp_http_client_close(cli);
		esp_http_client_cleanup(cli);
		return NULL;
	}

	int off = 0;
	while (1) {
		if (off + 512 > cap) {
			int ncap = cap * 2;
			char *nb = (char *)realloc(buf, ncap);
			if (!nb) {
				ESP_LOGE(TAG_LIST, "realloc fail (off=%d cap=%d)", off, cap);
				free(buf);
				esp_http_client_close(cli);
				esp_http_client_cleanup(cli);
				return NULL;
			}
			buf = nb;
			cap = ncap;
		}
		int r = esp_http_client_read(cli, buf + off, cap - 1 - off);
		if (r > 0) {
			off += r;
			continue;
		}
		if (r == 0) break; // EOF
		ESP_LOGE(TAG_LIST, "read err");
		free(buf);
		esp_http_client_close(cli);
		esp_http_client_cleanup(cli);
		return NULL;
	}
	buf[off] = 0;

	esp_http_client_close(cli);
	esp_http_client_cleanup(cli);
	return buf; // volajici MUSI free()
}

// posklada cilovou spiffs cestu: dest_root + "/" + rel
static void make_spiffs_path(char *out, size_t outsz, const char *dest_root, const char *rel) {
	if (!dest_root || dest_root[0] == 0) dest_root = "/spiffs";
	if (rel[0] == '/') rel++; // nechceme dvojite lomitko
	snprintf(out, outsz, "%s/%s", dest_root, rel);
}

// posklada URL pro soubor: pokud je radek absolutni URL, vezme se primo,
// jinak base_url + rel
static void make_url(char *out, size_t outsz, const char *base_url, const char *rel) {
	if (strncasecmp(rel, "http://", 7) == 0 || strncasecmp(rel, "https://", 8) == 0) {
		snprintf(out, outsz, "%s", rel);
		return;
	}
	// normalni pripad: prefix + rel (hlidat lomitka)
	if (!base_url || base_url[0] == 0) {
		snprintf(out, outsz, "%s", rel); // nic jineho nemame
		return;
	}
	size_t bl = strlen(base_url);
	bool slash = (bl > 0 && base_url[bl - 1] == '/');
	if (rel[0] == '/') rel++; // at nemame //
	snprintf(out, outsz, slash ? "%s%s" : "%s/%s", base_url, rel);
}

/* vypocet procent pro displej */
static inline int8_t percent_progress(int done, int total) {
	if (total <= 0) return 0;
	int p = (done * 100 + total / 2) / total; // zaokrouhli na nejblizsi
	if (p > 100) p = 100;
	if (p < 0) p = 0;
	return (int8_t)p;
}

static int count_total_all(const char *txt) {
	int total = 0;
	for (const char *p = txt; *p;) {
		const char *nl = strchr(p, '\n');
		size_t L = nl ? (size_t)(nl - p) : strlen(p);

		char buf[512];
		size_t n = L < sizeof(buf) - 1 ? L : sizeof(buf) - 1;
		memcpy(buf, p, n);
		buf[n] = 0;

		char *s = trim(buf); // tvoje trim()
		if (*s && *s != '#') {
			const char *rel = s;
			if (!strncasecmp(s, "http://", 7) || !strncasecmp(s, "https://", 8)) {
				const char *last = strrchr(s, '/');
				rel = (last && *(last + 1)) ? last + 1 : NULL; // bez jmena -> preskoc
			}
			if (rel && !should_skip_file(rel)) total++; // tvoje should_skip_file()
		}
		p = nl ? nl + 1 : p + L;
	}
	return total;
}

// Hlavni funkce: stahne seznam a kazdy soubor zkopiruje do SPIFFS.
// list_url  ... URL na files.txt (1 soubor na radek, "#" = komentar)
// base_url  ... prefix pro soubory v listu (kdyz radek neni absolutni URL)
// dest_root ... koren na SPIFFS (typicky "/spiffs")
esp_err_t copy_files_from_list(const char *list_url, const char *base_url, const char *dest_root) {
	if (!list_url) return ESP_ERR_INVALID_ARG;
	ESP_LOGI(TAG_LIST, "download list: %s", list_url);

	char *txt = http_get_text(list_url);
	if (!txt) {
		ESP_LOGE(TAG_LIST, "cannot get list");
		return ESP_FAIL;
	}

	const int total_all = count_total_all(txt);
	
	
	if (total_all <= 0) {
		max_729_send_percent(100);
		free(txt);
		return ESP_OK;
	}
	
	max_729_send_percent(0);                       // pocatecni 0 %

	int ok = 0, fail = 0, skip = 0;
	int processed = 0;    // kolik uz jsme zkusili zapsat (ok + fail)
	int8_t last_pct = -1; // pro odfiltrovani duplicitnich zobrazeni

	// parsuj po radcich
	for (char *p = txt; *p;) {
		char *line = p;
		char *nl = strchr(p, '\n');
		if (nl) {
			*nl = 0;
			p = nl + 1;
		} else {
			p += strlen(p);
		}

		// orez whitespace
		line = trim(line);
		if (*line == 0) continue;   // prazdny radek
		if (*line == '#') continue; // komentar

		// spis chceme relativni cestu pro cil; kdyz prisla absolutni URL, vyzobneme basename
		const char *rel = line;
		char relbuf[256];
		if (strncasecmp(line, "http://", 7) == 0 || strncasecmp(line, "https://", 8) == 0) {
			// vyber basename z URL
			const char *last = strrchr(line, '/');
			if (!last || !*(last + 1)) {
				ESP_LOGW(TAG_LIST, "skip (cannot derive name) : %s", line);
				skip++;
				continue;
			}
			snprintf(relbuf, sizeof(relbuf), "%s", last + 1);
			rel = relbuf;
		}

		if (should_skip_file(rel)) {
			ESP_LOGI(TAG_LIST, "skip protected: %s", rel);
			skip++;
			continue;
		}

		char url[512];
		make_url(url, sizeof(url), base_url, line);

		char dst[320];
		make_spiffs_path(dst, sizeof(dst), dest_root, rel);

		ESP_LOGI(TAG_LIST, "copy: %s -> %s", url, dst);
		esp_err_t r = download_to_spiffs(url, dst);
		if (r == ESP_OK)
			ok++;
		else
			fail++;

		processed = ok + fail; // jen skutecne pokusy o ulozeni
		
		int8_t pct = percent_progress(processed, total_all);  // vzpocti procenta
		
		ESP_LOGI(TAG_LIST, "PCT %d", pct);
		if (pct != last_pct) { // zobraz jen kdyz se hodnota zmeni
			max_729_send_percent(pct);
			last_pct = pct;
		}
	}

	free(txt);
	ESP_LOGI(TAG_LIST, "done: total=%d ok=%d fail=%d skip=%d", total_all, ok, fail, skip);
	return (fail == 0) ? ESP_OK : ESP_FAIL;
}

// --- FS OTA TASK ------------------------------------------------------------
void vTaskFsUpdate(void *arg) {
	const char *TAG = "FS_OTA_TASK";
	ESP_LOGI(TAG, "FS OTA manifest URL: %s", OTA_FILES_URL);
	ESP_LOGI(TAG, "FS OTA files base: %s", OTA_FILES_BASE_URL);

	// spust kopirovani ze seznamu
	esp_err_t r = copy_files_from_list(OTA_FILES_URL, // manifest: .../spiffs/files.txt
	    OTA_FILES_BASE_URL,				  // base URL (prefix)
	    "/spiffs"					  // cilova root cesta
	);

	if (r == ESP_OK) {
		ESP_LOGI(TAG, "FS OTA OK, restart");
		schedule_fs_ota_after_fw(0); // vynuluj flag az po uspechu
		vTaskDelay(pdMS_TO_TICKS(300));
		esp_restart();
	} else {
		ESP_LOGE(TAG, "FS OTA fail: %s", esp_err_to_name(r));
		// nech flag = 1 -> pristi boot to zkusi znovu
	}

	vTaskDelete(NULL);
}
