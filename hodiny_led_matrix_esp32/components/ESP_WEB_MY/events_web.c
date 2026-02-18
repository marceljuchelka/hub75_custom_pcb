#include "events_web.h"

#include "esp_log.h"
#include "esp_web_my.h"
#include <cJSON.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EVENTS_FILE_PATH "/spiffs/events.json"
#define EVENTS_MAX_TEXT_CHARS 50
#define EVENTS_MAX_BODY_LEN 1024
#define EVENTS_MAX_FILE_SIZE 16384

static const char *TAG = "EVENTS_WEB";

/* Odesle surovy JSON a volitelny HTTP status. */
static esp_err_t send_json_raw(httpd_req_t *req, const char *status, const char *json) {
    if (status) {
        httpd_resp_set_status(req, status);
    }
    httpd_resp_set_type(req, "application/json; charset=utf-8");
    return httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
}

/* Serializuje cJSON objekt a odesle ho jako JSON odpoved. */
static esp_err_t send_json_obj(httpd_req_t *req, const char *status, cJSON *obj) {
    char *json = cJSON_PrintUnformatted(obj);
    if (!json) {
        return send_json_raw(req, "500 Internal Server Error", "{\"ok\":false,\"error\":\"json encode failed\"}");
    }
    esp_err_t r = send_json_raw(req, status, json);
    free(json);
    return r;
}

/* Vytvori standardni JSON chybu a odesle ji. */
static esp_err_t send_error(httpd_req_t *req, const char *status, const char *msg) {
    cJSON *obj = cJSON_CreateObject();
    if (!obj) {
        return send_json_raw(req, "500 Internal Server Error", "{\"ok\":false,\"error\":\"oom\"}");
    }
    cJSON_AddBoolToObject(obj, "ok", 0);
    cJSON_AddStringToObject(obj, "error", msg ? msg : "error");
    esp_err_t r = send_json_obj(req, status, obj);
    cJSON_Delete(obj);
    return r;
}

/* Nacte cele telo HTTP pozadavku do bufferu s kontrolou velikosti. */
static int read_body(httpd_req_t *req, char *buf, size_t buf_size) {
    if (!buf || buf_size == 0) return -1;
    size_t total = (size_t)req->content_len;
    if (total == 0 || total >= buf_size || total > EVENTS_MAX_BODY_LEN) {
        return -1;
    }

    size_t got = 0;
    while (got < total) {
        int r = httpd_req_recv(req, buf + got, total - got);
        if (r <= 0) return -1;
        got += (size_t)r;
    }
    buf[got] = '\0';
    return (int)got;
}

/* Oreze uvodni a koncove ASCII mezery primo v retezci. */
static void trim_ascii(char *s) {
    if (!s) return;

    char *start = s;
    while (*start && isspace((unsigned char)*start)) {
        start++;
    }

    if (start != s) {
        memmove(s, start, strlen(start) + 1);
    }

    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[len - 1] = '\0';
        len--;
    }
}

/* Spocita znaky UTF-8 a overi platnost UTF-8 sekvence. */
static int utf8_count_chars(const char *s) {
    const unsigned char *p = (const unsigned char *)s;
    int count = 0;

    while (*p) {
        unsigned char c = *p;

        if (c <= 0x7F) {
            p += 1;
        } else if (c >= 0xC2 && c <= 0xDF) {
            if ((p[1] & 0xC0) != 0x80) return -1;
            p += 2;
        } else if (c >= 0xE0 && c <= 0xEF) {
            unsigned char c1 = p[1];
            unsigned char c2 = p[2];
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) return -1;
            if (c == 0xE0 && c1 < 0xA0) return -1;
            if (c == 0xED && c1 >= 0xA0) return -1;
            p += 3;
        } else if (c >= 0xF0 && c <= 0xF4) {
            unsigned char c1 = p[1];
            unsigned char c2 = p[2];
            unsigned char c3 = p[3];
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80) return -1;
            if (c == 0xF0 && c1 < 0x90) return -1;
            if (c == 0xF4 && c1 > 0x8F) return -1;
            p += 4;
        } else {
            return -1;
        }

        count++;
    }

    return count;
}

/* Vrati 1 pokud je rok prestupny, jinak 0. */
static int is_leap_year(int y) {
    if ((y % 400) == 0) return 1;
    if ((y % 100) == 0) return 0;
    return (y % 4) == 0;
}

/* Parsuje 2 desetinne cislice, pri chybe vrati -1. */
static int parse_2d(const char *s) {
    if (!isdigit((unsigned char)s[0]) || !isdigit((unsigned char)s[1])) return -1;
    return (s[0] - '0') * 10 + (s[1] - '0');
}

/* Parsuje 4 desetinne cislice, pri chybe vrati -1. */
static int parse_4d(const char *s) {
    int v = 0;
    for (int i = 0; i < 4; ++i) {
        if (!isdigit((unsigned char)s[i])) return -1;
        v = (v * 10) + (s[i] - '0');
    }
    return v;
}

/* Overi datum ve formatu YYYY-MM-DD vcetne rozsahu mesice a dne. */
static int validate_date_ymd(const char *date) {
    if (!date || strlen(date) != 10) return 0;
    if (date[4] != '-' || date[7] != '-') return 0;

    int year = parse_4d(date);
    int mon = parse_2d(date + 5);
    int day = parse_2d(date + 8);
    if (year < 1900 || year > 2200) return 0;
    if (mon < 1 || mon > 12) return 0;

    static const int mdays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    int max_day = mdays[mon - 1];
    if (mon == 2 && is_leap_year(year)) max_day = 29;
    if (day < 1 || day > max_day) return 0;

    return 1;
}

/* Vytvori prazdne JSON pole jako nahradni hodnotu pro eventy. */
static cJSON *create_empty_events_array(void) {
    /* Pri GET nezapisuje soubor; vrati jen prazdne pole.
       Soubor vznikne pri prvnim uspesnem ulozeni v POST. */
    cJSON *arr = cJSON_CreateArray();
    return arr;
}

/* Nacte pole eventu ze SPIFFS, pri chybe vrati prazdne pole. */
static cJSON *load_events_array(void) {
    FILE *f = fopen(EVENTS_FILE_PATH, "rb");
    if (!f) {
        return create_empty_events_array();
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return create_empty_events_array();
    }

    long size = ftell(f);
    if (size < 0 || size > EVENTS_MAX_FILE_SIZE) {
        fclose(f);
        return create_empty_events_array();
    }

    rewind(f);
    char *buf = (char *)malloc((size_t)size + 1U);
    if (!buf) {
        fclose(f);
        return NULL;
    }

    size_t rd = fread(buf, 1, (size_t)size, f);
    fclose(f);
    buf[rd] = '\0';

    cJSON *root = cJSON_Parse(buf);
    free(buf);

    if (!root || !cJSON_IsArray(root)) {
        if (root) cJSON_Delete(root);
        return create_empty_events_array();
    }

    return root;
}

/* Ulozi pole eventu do souboru ve SPIFFS. */
static esp_err_t save_events_array(const cJSON *arr) {
    char *json = cJSON_PrintUnformatted((cJSON *)arr);
    if (!json) return ESP_FAIL;

    FILE *f = fopen(EVENTS_FILE_PATH, "wb");
    if (!f) {
        free(json);
        return ESP_FAIL;
    }

    size_t len = strlen(json);
    size_t wr = fwrite(json, 1, len, f);
    fclose(f);
    free(json);

    return (wr == len) ? ESP_OK : ESP_FAIL;
}

/* Obsluha GET /events.json, vraci pole eventu. */
static esp_err_t events_get_handler(httpd_req_t *req) {
    cJSON *arr = load_events_array();
    if (!arr) {
        return send_error(req, "500 Internal Server Error", "cannot load events");
    }

    esp_err_t r = send_json_obj(req, "200 OK", arr);
    cJSON_Delete(arr);
    return r;
}

/* Obsluha POST /events, prida novy overeny event. */
static esp_err_t events_post_handler(httpd_req_t *req) {
    char body[EVENTS_MAX_BODY_LEN + 1];
    if (read_body(req, body, sizeof(body)) < 0) {
        return send_error(req, "400 Bad Request", "invalid body");
    }

    cJSON *root = cJSON_Parse(body);
    if (!root || !cJSON_IsObject(root)) {
        if (root) cJSON_Delete(root);
        return send_error(req, "400 Bad Request", "invalid json");
    }

    cJSON *date_j = cJSON_GetObjectItem(root, "date");
    cJSON *text_j = cJSON_GetObjectItem(root, "text");
    if (!cJSON_IsString(date_j) || !cJSON_IsString(text_j) || !date_j->valuestring || !text_j->valuestring) {
        cJSON_Delete(root);
        return send_error(req, "400 Bad Request", "date and text are required");
    }

    if (!validate_date_ymd(date_j->valuestring)) {
        cJSON_Delete(root);
        return send_error(req, "400 Bad Request", "date must be YYYY-MM-DD");
    }

    char text_buf[512];
    strncpy(text_buf, text_j->valuestring, sizeof(text_buf) - 1);
    text_buf[sizeof(text_buf) - 1] = '\0';
    trim_ascii(text_buf);

    if (text_buf[0] == '\0') {
        cJSON_Delete(root);
        return send_error(req, "400 Bad Request", "text must not be empty");
    }

    int chars = utf8_count_chars(text_buf);
    if (chars < 0) {
        cJSON_Delete(root);
        return send_error(req, "400 Bad Request", "text is not valid UTF-8");
    }
    if (chars > EVENTS_MAX_TEXT_CHARS) {
        cJSON_Delete(root);
        return send_error(req, "400 Bad Request", "text exceeds 50 characters");
    }

    cJSON *arr = load_events_array();
    if (!arr) {
        cJSON_Delete(root);
        return send_error(req, "500 Internal Server Error", "cannot load events");
    }

    cJSON *item = cJSON_CreateObject();
    if (!item) {
        cJSON_Delete(root);
        cJSON_Delete(arr);
        return send_error(req, "500 Internal Server Error", "oom");
    }

    cJSON_AddStringToObject(item, "date", date_j->valuestring);
    cJSON_AddStringToObject(item, "text", text_buf);
    cJSON_AddItemToArray(arr, item);

    if (save_events_array(arr) != ESP_OK) {
        cJSON_Delete(root);
        cJSON_Delete(arr);
        return send_error(req, "500 Internal Server Error", "cannot save events");
    }

    int index = cJSON_GetArraySize(arr) - 1;

    cJSON *resp = cJSON_CreateObject();
    cJSON_AddBoolToObject(resp, "ok", 1);
    cJSON_AddNumberToObject(resp, "index", index);
    cJSON_AddNumberToObject(resp, "chars", chars);

    cJSON_Delete(root);
    cJSON_Delete(arr);

    esp_err_t r = send_json_obj(req, "200 OK", resp);
    cJSON_Delete(resp);
    return r;
}

/* Smaze prvni event, ktery odpovida date+text, a vrati index. */
static int remove_by_match(cJSON *arr, const char *date, const char *text) {
    int n = cJSON_GetArraySize(arr);
    for (int i = 0; i < n; ++i) {
        cJSON *it = cJSON_GetArrayItem(arr, i);
        cJSON *d = cJSON_GetObjectItem(it, "date");
        cJSON *t = cJSON_GetObjectItem(it, "text");
        if (cJSON_IsString(d) && cJSON_IsString(t) && d->valuestring && t->valuestring) {
            if (strcmp(d->valuestring, date) == 0 && strcmp(t->valuestring, text) == 0) {
                cJSON_DeleteItemFromArray(arr, i);
                return i;
            }
        }
    }
    return -1;
}

/* Obsluha DELETE /events podle indexu nebo podle date+text. */
static esp_err_t events_delete_handler(httpd_req_t *req) {
    char body[EVENTS_MAX_BODY_LEN + 1];
    if (read_body(req, body, sizeof(body)) < 0) {
        return send_error(req, "400 Bad Request", "invalid body");
    }

    cJSON *root = cJSON_Parse(body);
    if (!root || !cJSON_IsObject(root)) {
        if (root) cJSON_Delete(root);
        return send_error(req, "400 Bad Request", "invalid json");
    }

    cJSON *arr = load_events_array();
    if (!arr) {
        cJSON_Delete(root);
        return send_error(req, "500 Internal Server Error", "cannot load events");
    }

    int removed_index = -1;

    cJSON *index_j = cJSON_GetObjectItem(root, "index");
    if (cJSON_IsNumber(index_j)) {
        int idx = index_j->valueint;
        int n = cJSON_GetArraySize(arr);
        if (idx < 0 || idx >= n) {
            cJSON_Delete(root);
            cJSON_Delete(arr);
            return send_error(req, "404 Not Found", "index out of range");
        }
        cJSON_DeleteItemFromArray(arr, idx);
        removed_index = idx;
    } else {
        cJSON *date_j = cJSON_GetObjectItem(root, "date");
        cJSON *text_j = cJSON_GetObjectItem(root, "text");
        if (!cJSON_IsString(date_j) || !cJSON_IsString(text_j) || !date_j->valuestring || !text_j->valuestring) {
            cJSON_Delete(root);
            cJSON_Delete(arr);
            return send_error(req, "400 Bad Request", "provide index or date+text");
        }

        if (!validate_date_ymd(date_j->valuestring)) {
            cJSON_Delete(root);
            cJSON_Delete(arr);
            return send_error(req, "400 Bad Request", "date must be YYYY-MM-DD");
        }

        char text_buf[512];
        strncpy(text_buf, text_j->valuestring, sizeof(text_buf) - 1);
        text_buf[sizeof(text_buf) - 1] = '\0';
        trim_ascii(text_buf);
        if (text_buf[0] == '\0') {
            cJSON_Delete(root);
            cJSON_Delete(arr);
            return send_error(req, "400 Bad Request", "text must not be empty");
        }

        removed_index = remove_by_match(arr, date_j->valuestring, text_buf);
        if (removed_index < 0) {
            cJSON_Delete(root);
            cJSON_Delete(arr);
            return send_error(req, "404 Not Found", "event not found");
        }
    }

    if (save_events_array(arr) != ESP_OK) {
        cJSON_Delete(root);
        cJSON_Delete(arr);
        return send_error(req, "500 Internal Server Error", "cannot save events");
    }

    cJSON *resp = cJSON_CreateObject();
    cJSON_AddBoolToObject(resp, "ok", 1);
    cJSON_AddNumberToObject(resp, "removed_index", removed_index);

    cJSON_Delete(root);
    cJSON_Delete(arr);

    esp_err_t r = send_json_obj(req, "200 OK", resp);
    cJSON_Delete(resp);
    return r;
}

/* Zaregistruje vsechny HTTP cesty pro events API. */
void register_events_web_handlers(httpd_handle_t server) {
    register_api(server, "/events.json", HTTP_GET, events_get_handler);
    register_api(server, "/events", HTTP_POST, events_post_handler);
    register_api(server, "/events", HTTP_DELETE, events_delete_handler);
}

