console.log("🟢 Script.js loaded!");

(function () {
    let baseUrl = "";

    if (location.hostname.startsWith("192.168.")) {
        baseUrl = "";
        console.log("📡 ESP režim – používám relativní cesty.");
    } else {
        baseUrl = "http://192.168.1.42";
        console.warn("💻 Lokální vývoj – používám baseUrl:", baseUrl);
    }

    window.baseUrl = baseUrl;
})();

function ansiToHtml(text) {
    return text
        .replace(/\x1b\[0;31m/g, '<span style="color: red;">')     // červená
        .replace(/\x1b\[0;32m/g, '<span style="color: green;">')   // zelená
        .replace(/\x1b\[0;33m/g, '<span style="color: orange;">')  // oranžová
        .replace(/\x1b\[0;34m/g, '<span style="color: blue;">')    // modrá
        .replace(/\x1b\[0;36m/g, '<span style="color: cyan;">')    // azurová
        .replace(/\x1b\[1m/g, '<span style="font-weight: bold;">') // tučné
        .replace(/\x1b\[0m/g, '</span>');                           // reset
}

window.startFirmwareProgressPolling = function (progressBar, progressText) {
    console.log("📡 Zahajuji polling /fw_progress...");
    let tries = 0;
    let polling = setInterval(async () => {
        try {
            const res = await fetch(baseUrl + "/fw_progress");
            const { sent, total } = await res.json();

            if (total < 100 && tries++ < 10) return;

            const percent = total > 0 ? Math.round((sent / total) * 100) : 0;
            progressBar.value = percent;
            progressText.textContent = `Nahrávám do SPC58: ${percent}%`;

            if (sent >= total) {
                clearInterval(polling);
                progressText.textContent = "✅ Hotovo!";
            }
        } catch (e) {
            console.error("❌ Chyba při čtení fw_progress:", e);
            clearInterval(polling);
            progressText.textContent = "❌ Chyba při sledování postupu.";
        }
    }, 500);
};

window.motorGui = {
    async sendCommand(cmd) {
        const res = await fetch(baseUrl + "/send_cmd", {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ cmd })
        });
        const text = await res.text();
        console.log("📩 Odpověď:", text);
        const logBox = document.getElementById("logBox");
        if (logBox) {
            logBox.innerHTML = ansiToHtml(text);
        }
        return text;
    },

    async sendWrite(path, value) {
        const text = await this.sendCommand(`write ${path} ${value}`);
        return text;
    },

    async sendCustomCommand() {
        const cmd = document.getElementById("customCmd").value.trim();
        if (cmd.length === 0) {
            alert("⚠️ Zadej příkaz.");
            return;
        }
        const text = await this.sendCommand(cmd);
        return text;
    },

    async listVariables(scope = "") {
        const res = await fetch(`${baseUrl}/motor_vars?scope=${encodeURIComponent(scope)}`);
        const json = await res.json();
        return json.raw.split('\n').filter(l => l.includes('='));
    },

    async drawVariables(scope, containerId) {
        const vars = await this.listVariables(scope);
        const container = document.getElementById(containerId);
        container.innerHTML = "";

        container.style.display = "grid";
        container.style.gridTemplateColumns = "250px 120px 30px";
        container.style.rowGap = "6px";
        container.style.columnGap = "10px";
        container.style.alignItems = "center";
        container.style.fontFamily = "monospace";

        vars.forEach(line => {
            const [key, val] = line.split('=');
            const name = key.replace(/\.\.\//, '').trim();
            const value = val.trim();

            const label = document.createElement("span");
            label.textContent = name;

            const input = document.createElement("input");
            input.id = `var_${name}`;
            input.value = value;
            input.style.width = "100%";

            const save = document.createElement("span");
            save.innerHTML = "💾";
            save.title = "Uložit";
            save.style.cursor = "pointer";
            save.style.fontSize = "18px";
            save.onclick = () => this.sendWrite(`${scope}/${name}`, input.value);

            container.appendChild(label);
            container.appendChild(input);
            container.appendChild(save);
        });
    }
};

window.uploadFirmware = async function (fileInput, progressBar, progressText) {
    const file = fileInput.files[0];
    if (!file) {
        alert("⚠️ Vyber soubor k nahrání.");
        return;
    }

    const progressBox = document.getElementById("progressBox");
    const responseBox = document.getElementById("fwResponse");
    progressBox.style.display = "block";

    progressBar.value = 0;
    progressText.textContent = "Nahrávám do ESP...";
    responseBox.textContent = "";

    try {
        const res = await fetch(baseUrl + "/upload_firmware", {
            method: "POST",
            body: file,
        });

        const result = await res.text();
        responseBox.textContent = result;

        if (!res.ok) throw new Error(result);

        console.log("🟢 Firmware odeslán:", result);

        setTimeout(() => {
            startFirmwareProgressPolling(progressBar, progressText);
        }, 500);

    } catch (err) {
        console.error("❌ Upload selhal:", err);
        progressText.textContent = "❌ Chyba při nahrávání do ESP";
        alert("⚠️ Chyba: " + err.message);
    }
};

// funkce nasteni hlavicky
window.loadHeader = function (targetId = "header", callback) {
    fetch("header.html")
        .then(res => res.text())
        .then(html => {
            document.getElementById(targetId).innerHTML = html;
            if (typeof callback === "function") callback();

            // ✅ verze.json automaticky po nacteni hlavicky
            fetch("/version.json")
                .then(r => r.json())
                .then(data => {
                    const fwSpan = document.getElementById("fw");
                    if (fwSpan) fwSpan.textContent = data.fw;

                    const log = document.getElementById("log");
                    if (log) log.textContent += `\nℹ️ FW: ${data.fw} | Build: ${data.build}`;
                })
                .catch(err => {
                    const fwSpan = document.getElementById("fw");
                    if (fwSpan) fwSpan.textContent = "neznámá";
                    console.warn("❌ Chyba při načítání verze:", err);
                });

        })
        .catch(err => {
            console.warn("❌ Nepodařilo se načíst hlavicku:", err);
        });
};

window.klik = function () {
    const log = document.getElementById("log");
    log.textContent += "\nTlačítko bylo stisknuto.";

    fetch("/test")
        .then(r => r.text())
        .then(txt => {
            log.textContent += `\n📡 ESP odpovědělo: ${txt}`;
        })
        .catch(err => {
            log.textContent += `\n❌ Chyba: ${err}`;
        });
};

//spusteni stranky spiffs browser
window.browser = function () {
    window.location.href = "/spiffs_browser.html";
};

//spusteni stranky nastaveni hodin
window.Watch_setting = function () {
    window.location.href = "/watch_setting.html";
};

window.goHome = function () {
    window.location.href = "/index.html";
};

function aktualizujAmbientSensor() {
  fetch("/ambient.json")
    .then(r => r.json())
    .then(data => {
      const el = document.getElementById("ambient-value");
      if (el && data.ambient_sensor_light !== undefined) {
        el.textContent = data.ambient_sensor_light;
      }
    })
    .catch(err => {
      console.warn("Chyba při načítání ambient hodnoty:", err);
    });
}

// muzes volat hned po načtení
window.addEventListener("DOMContentLoaded", () => {
  aktualizujAmbientSensor();
  setInterval(aktualizujAmbientSensor, 3000); // obnovuj každé 3 sekundy
});
