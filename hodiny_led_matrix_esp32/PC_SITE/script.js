console.log("🟢 Script.js loaded!");

// musi byt nacteno PRED loadHeader: definuj baseUrl + helper api()

// init API base (pouzito i na Live Serveru)
(function () {
  // natvrdo IP ESP pro vyvoj; nech prazdne pro automat
  const HARDCODED_ESP = "192.168.1.42";

  const isLocal = ["127.0.0.1", "localhost"].includes(location.hostname);
  let host = null;

  if (HARDCODED_ESP && isLocal) {
    host = HARDCODED_ESP;
  } else {
    const q = new URLSearchParams(location.search);
    const fromUrl = q.get("esp"); // mozno prepsat IP: ?esp=192.168.1.77
    if (fromUrl) localStorage.setItem("esp_host", fromUrl);
    const saved = localStorage.getItem("esp_host");
    host = fromUrl || saved || (isLocal ? null : location.host);
  }

  window.baseUrl = host ? `http://${host}` : "";
  // helper api: zajisti spravne lomitka
  window.api = (path) =>
    (window.baseUrl ? window.baseUrl.replace(/\/+$/, "") : "") + "/" + String(path).replace(/^\/+/, "");

  console.log("API base:", window.baseUrl || "(same-origin)");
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


// funkce nasteni hlavicky
// funkce nastaveni hlavicky
window.loadHeader = async function (targetId = "header", callback) {
  try {
    // header.html bereme relativne (stejny puvod)
    const res = await fetch("header.html");
    const html = await res.text();
    const target = document.getElementById(targetId);
    if (target) target.innerHTML = html;

    if (typeof callback === "function") callback();

    // ✅ verze.json automaticky po nacteni hlavicky PRES api()
    const ver = await fetch(api("/version.json"));
    if (!ver.ok) throw new Error(`HTTP ${ver.status}`);
    const data = await ver.json();

    const fwSpan = document.getElementById("fw");
    if (fwSpan) fwSpan.textContent = data.fw ?? "neznamá";

    const log = document.getElementById("log");
    if (log) {
      log.textContent += `\nℹ️ FW: ${data.fw} | Build: ${data.build}` +
        (data.time ? `, time = ${data.time}` : "") +
        (data.branch ? ` | Branch: ${data.branch}` : "");
    }
  } catch (err) {
    const fwSpan = document.getElementById("fw");
    if (fwSpan) fwSpan.textContent = "neznamá";
    console.warn("Chyba pri nacitani hlavicky/verze:", err);
  }
};


window.klik = function () {
    const log = document.getElementById("log");
    log.textContent += "\nTlačítko bylo stisknuto.";

    fetch(api("/test"))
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
  fetch(api("/ambient.json"))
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
