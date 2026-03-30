console.log("🟢 Script.js loaded!");

// musi byt nacteno PRED loadHeader: definuj baseUrl + helper api()

// init API base (pouzito i na Live Serveru)
(function () {
  // natvrdo IP ESP pro vyvoj; nech prazdne pro automat
  const HARDCODED_ESP = "192.168.1.74";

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

// Helper funkce pro navigaci - dynamicky volí cestu podle kontextu
window.navigate = function(page) {
  // Pokud běžíme lokálně (Live Server), vždy použij relativní cestu.
  const isLocal = ["127.0.0.1", "localhost"].includes(location.hostname);
  if (window.baseUrl && !isLocal) {
    // Na zařízení/remote: použij absolutní cestu (root)
    window.location.href = "/" + String(page).replace(/^\/+/, "");
  } else {
    // Lokálně (Live Server) nebo pokud baseUrl není nastavené: použij relativní cestu
    window.location.href = String(page).replace(/^\/+/, "");
  }
};

// kdyz bezis z localhostu, veme favicon z ESP (api('/favicon.ico'))
// kdyz bezis primo z ESP, relative 'favicon.ico' funguje taky
(function () {
  const link = document.createElement('link');
  link.rel = 'icon';
  link.type = 'image/x-icon'; // pro .ico; pro .png dej image/png
  link.href = window.baseUrl ? api('/favicon.ico') : 'favicon.ico';
  document.head.appendChild(link);
})();

function ansiToHtml(text) {
  return text
    .replace(/\x1b\[0;31m/g, '<span style="color: red;">')     // cervena
    .replace(/\x1b\[0;32m/g, '<span style="color: green;">')   // zelena
    .replace(/\x1b\[0;33m/g, '<span style="color: orange;">')  // oranzova
    .replace(/\x1b\[0;34m/g, '<span style="color: blue;">')    // modra
    .replace(/\x1b\[0;36m/g, '<span style="color: cyan;">')    // azurova
    .replace(/\x1b\[1m/g, '<span style="font-weight: bold;">') // tucne
    .replace(/\x1b\[0m/g, '</span>');                          // reset
}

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
  if (log) log.textContent += "\nTlacitko bylo stisknuto.";
  fetch(api("/test"))
    .then(r => r.text())
    .then(txt => { if (log) log.textContent += `\n📡 ESP odpovedelo: ${txt}`; })
    .catch(err => { if (log) log.textContent += `\n❌ Chyba: ${err}`; });
};

//spusteni stranky spiffs browser
window.browser = function () {
  window.navigate("spiffs_browser.html");
};

//spusteni stranky nastaveni hodin
window.Watch_setting = function () {
  window.navigate("watch_setting.html");
};

//spusteni stranky eventy
window.events = function () {
  window.navigate("events.html");
};

//spusteni stranky budiky
window.alarms = function () {
  window.navigate("alarm.html");
};

//spusteni stranky nastaveni menice
window.inverter_settings = function () {
  window.navigate("inverter_settings.html");
};

window.goHome = function () {
  window.navigate("index.html");
};

function aktualizujAmbientSensor() {
  fetch(api(`/ambient.json?t=${Date.now()}`), { cache: "no-store" })
    .then(r => r.json())
    .then(data => {
      const el = document.getElementById("ambient-value");
      if (el && data.ambient_sensor_light !== undefined) {
        el.textContent = data.ambient_sensor_light;
      }
    })
    .catch(err => {
      console.warn("Chyba pri nacitani ambient hodnoty:", err);
    });
}

// muzes volat hned po nacteni
window.addEventListener("DOMContentLoaded", () => {
  aktualizujAmbientSensor();
  setInterval(aktualizujAmbientSensor, 1000); // obnovuj kazdou 1 sekundu
});


// =========================
// 🔧 UNIFIKOVANE API HELPERY
// (komentare bez diakritiky)
// =========================

async function okOrThrow(res) {
  if (!res.ok) {
    let msg;
    try { msg = await res.text(); } catch { msg = ""; }
    throw new Error(`HTTP ${res.status}${msg ? " – " + msg : ""}`);
  }
  return res;
}
window.apiGetText = async (path) => (await okOrThrow(await fetch(api(path)))).text();
window.apiGetJSON = async (path) => (await okOrThrow(await fetch(api(path)))).json();
window.apiDelete = async (path) => (await okOrThrow(await fetch(api(path), { method: "DELETE" }))).text();
window.apiPostJSON = async (path, obj) => {
  const txt = await (await okOrThrow(await fetch(api(path), {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(obj)
  }))).text();
  try { return JSON.parse(txt); } catch { return txt; }
};
window.apiUploadBinary = async (path, arrayBuffer) =>
  (await okOrThrow(await fetch(api(path), {
    method: "POST",
    headers: { "Content-Type": "application/octet-stream" },
    body: arrayBuffer
  }))).text();


// =========================
// 📁 SPIFFS BROWSER FUNKCE
// (pouzivej ve spiffs_browser.html)
// =========================

// pomocna funkce: je tento soubor editovatelny jako text?
function isEditableName(name) {
  return /\.(ini|txt|json|html|css|js)$/i.test(name);
}

window.spiffsList = async function () {
  const container = document.getElementById("fileList");
  if (container) container.textContent = "📡 Nacitam...";
  try {
    const files = await window.apiGetJSON("/spiffs_list");
    if (!container) return files;
    container.innerHTML = "";
    files.forEach(f => {
      const div = document.createElement("div");
      div.className = "file-entry";
      const editBtn = isEditableName(f)
        ? `<button class="file-action-btn" onclick="spiffsEdit('${f}')">✏️</button>`
        : ``; // jen pro textove soubory
      div.innerHTML = `
        <b class="file-name">${f}</b>
        <div class="file-actions">
          <button class="file-action-btn" onclick="spiffsView('${f}')">📄</button>
          ${editBtn}
          <button class="file-action-btn file-action-danger" onclick="spiffsDelete('${f}')">🗑️</button>
        </div>`;
      container.appendChild(div);
    });
  } catch (e) {
    console.error(e);
    if (container) container.textContent = "❌ Nelze nacist seznam souboru.";
  }
};

window.spiffsOpenInNewTab = function (filename) {
  window.open(api(`/spiffs_file?name=${encodeURIComponent(filename)}`), "_blank");
};

window.spiffsView = async function (filename) {
  const viewer = document.getElementById("viewer");
  try {
    const txt = await window.apiGetText(`/spiffs_file?name=${encodeURIComponent(filename)}`);
    if (viewer) viewer.textContent = txt;
  } catch (e) {
    if (viewer) viewer.textContent = "❌ Nelze nacist soubor.";
  }
};

window.spiffsDelete = async function (filename) {
  if (!confirm(`Smazat ${filename}?`)) return;
  try {
    await window.apiDelete(`/spiffs_delete?name=${encodeURIComponent(filename)}`);
    await window.spiffsList();
  } catch (e) {
    alert("❌ Smazani selhalo: " + e.message);
  }
};

window.spiffsUploadFromInput = async function (inputId = "uploadInput") {
  const inp = document.getElementById(inputId);
  if (!inp || !inp.files || !inp.files[0]) return alert("📂 Vyber soubor.");
  const f = inp.files[0];
  try {
    await window.apiUploadBinary(`/spiffs_upload?name=${encodeURIComponent(f.name)}`, await f.arrayBuffer());
    await window.spiffsList();
    alert("✅ Upload OK");
  } catch (e) {
    alert("❌ Upload selhal: " + e.message);
  }
};

// =========================
// ✏️ SPIFFS inline editor
// (komentare bez diakritiky)
// =========================

let _spiffsEditingName = null;

window.spiffsEdit = async function (filename) {
  if (!isEditableName(filename)) {
    alert("Tento soubor neni podporovany pro inline editaci.");
    return;
  }
  try {
    const txt = await window.apiGetText(`/spiffs_file?name=${encodeURIComponent(filename)}`);
    _spiffsEditingName = filename;
    const panel = document.getElementById("editorPanel");
    const nameEl = document.getElementById("editorFilename");
    const ta    = document.getElementById("editorTextarea");
    if (panel && nameEl && ta) {
      nameEl.textContent = filename;
      ta.value = txt;
      panel.style.display = "";
    }
  } catch (e) {
    alert("❌ Nelze nacist soubor: " + e.message);
  }
};

window.spiffsCancelEdit = function () {
  _spiffsEditingName = null;
  const panel = document.getElementById("editorPanel");
  if (panel) panel.style.display = "none";
};

window.spiffsSaveEdit = async function () {
  if (!_spiffsEditingName) return;
  const ta = document.getElementById("editorTextarea");
  const text = ta ? ta.value : "";
  try {
    // z textu udelej UTF-8 binarni buffer a nahraj pres spiffs_upload
    const enc = new TextEncoder();
    const buf = enc.encode(text);
    await window.apiUploadBinary(`/spiffs_upload?name=${encodeURIComponent(_spiffsEditingName)}`, buf);
    alert("✅ Ulozeno");
    window.spiffsCancelEdit();
    await window.spiffsList(); // obnov seznam
    // volitelne: znovu zobraz nahled aktualizovane verze
    // await window.spiffsView(_spiffsEditingName);
  } catch (e) {
    alert("❌ Ulozeni selhalo: " + e.message);
  }
};

// =========================
// ⚙️ CONFIG.INI EDITOR
// (GET/POST plain text)
// =========================

window.cfgLoad = async function (targetId = "cfg") {
  try {
    const txt = await window.apiGetText("/config.ini");
    const ta = document.getElementById(targetId);
    if (ta) ta.value = txt;
    return txt;
  } catch (e) {
    alert("❌ Nelze nacist config.ini: " + e.message);
  }
};

window.cfgSave = async function (sourceId = "cfg") {
  const ta = document.getElementById(sourceId);
  const body = ta ? ta.value : "";
  try {
    // text/plain
    await okOrThrow(await fetch(api("/config.ini"), {
      method: "POST",
      headers: { "Content-Type": "text/plain" },
      body
    }));
    alert("✅ Ulozeno");
  } catch (e) {
    alert("❌ Ulozeni selhalo: " + e.message);
  }
};


// =========================
// 🔄 OTA UPLOAD (octet-stream)
// =========================

window.doOTAFromInput = async function (inputId = "otaFile") {
  const inp = document.getElementById(inputId);
  if (!inp || !inp.files || !inp.files[0]) return alert("Vyber .bin soubor");
  const f = inp.files[0];
  try {
    const buf = await f.arrayBuffer();
    // sanity: prvni bajt by mel byt 0xE9 (app image)
    const first = new Uint8Array(buf, 0, 1)[0];
    if (first !== 0xE9) {
      if (!confirm(`Prvni byte je 0x${first.toString(16)} (cekam 0xE9). Pokracovat?`)) return;
    }
    await window.apiUploadBinary("/ota_upload", buf);
    alert("✅ OTA odeslano, zarizeni se restartuje...");
  } catch (e) {
    alert("❌ OTA selhalo: " + e.message);
  }
};


// =========================
// 🌙 Ambient offset (JSON)
// =========================

window.setAmbientOffset = async function (value) {
  try {
    const v = parseInt(value, 10);
    await window.apiPostJSON("/set_ambient_offset", { offset: v });
    alert("✅ Offset ulozen");
  } catch (e) {
    alert("❌ Ulozeni offsetu selhalo: " + e.message);
  }
};

// =========================
// ⏱ Watch setting (offset)
// =========================

// posila offset na ESP s malym zpozdenim (debounce), bez alertu
let _ambientSaveTimer = null;
window.handleSliderChange = function (value) {
  const label = document.getElementById("calibrationLabel");
  if (label) label.textContent = value;

  clearTimeout(_ambientSaveTimer);
  _ambientSaveTimer = setTimeout(() => {
    apiPostJSON("/set_ambient_offset", { offset: parseInt(value, 10) })
      .catch(err => console.warn("Kalibrace selhala:", err));
  }, 400); // debounce
};

  // ulozeni do config.ini
window.saveAllToConfig = async function () {
  const msg = document.getElementById("save-config-msg");
  try {
    await apiPostJSON("/config/save", {}); // nic neposilame, jen trigger
    if (msg) { msg.textContent = "✔ ulozeno"; setTimeout(() => msg.textContent = "", 1500); }
  } catch (e) {
    console.warn("config save fail:", e);
    if (msg) { msg.textContent = "❌ chyba ulozeni"; setTimeout(() => msg.textContent = "", 2500); }
  }
};

// ========== EVENTS MANAGER ==========
window.EventsManager = {
  init: function() {
    const eventDate = document.getElementById('eventDate');
    const eventText = document.getElementById('eventText');
    const addBtn = document.getElementById('addBtn');
    const eventsList = document.getElementById('eventsList');
    const messageDiv = document.getElementById('message');
    const charCount = document.getElementById('charCount');

    if (!eventDate || !eventText || !addBtn) {
      console.log("Events manager: elementy nenalezeny, zkousim pozdeji...");
      setTimeout(() => this.init(), 500);
      return;
    }

    // ✅ Inicializace datepickeru
    this.initDatepicker();

    // ✅ Nastavit dnešní datum jako výchozí
    const today = new Date();
    const year = today.getFullYear();
    const month = String(today.getMonth() + 1).padStart(2, '0');
    const day = String(today.getDate()).padStart(2, '0');
    eventDate.value = `${year}-${month}-${day}`;
    this.updateDateDisplay();

    // Počítadlo znaků
    eventText.addEventListener('input', () => {
      const len = eventText.value.length;
      charCount.textContent = `${len}/50`;
      
      if (len === 0) {
        charCount.className = 'char-count';
      } else if (len > 50) {
        charCount.className = 'char-count error';
      } else if (len >= 40) {
        charCount.className = 'char-count warning';
      } else {
        charCount.className = 'char-count';
      }
    });

    // Přidání eventu
    addBtn.addEventListener('click', async (e) => {
      e.preventDefault();
      
      const date = eventDate.value;
      const text = eventText.value.trim();
      
      if (!date || !text) {
        this.showMessage('Vyplň prosím datum a popis', 'error');
        return;
      }
      
      if (text.length > 50) {
        this.showMessage('Text nesmí přesáhnout 50 znaků', 'error');
        return;
      }
      
      addBtn.disabled = true;
      
      try {
        const response = await fetch(api('/events'), {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ date, text })
        });
        
        const result = await response.json();
        
        if (result.ok) {
          this.showMessage(`✓ Event přidán (${result.chars} znaků)`, 'success');
          eventText.value = '';
          charCount.textContent = '0/50';
          charCount.className = 'char-count';
          eventText.focus();
          this.updateDateDisplay();
          this.loadEvents();
        } else {
          this.showMessage(`❌ Chyba: ${result.error}`, 'error');
        }
      } catch (error) {
        this.showMessage('❌ Chyba při přidávání', 'error');
        console.error(error);
      } finally {
        addBtn.disabled = false;
      }
    });

    // Počáteční načtení
    this.loadEvents();
    
    // Automatické refreshování každých 5 sekund
    setInterval(() => this.loadEvents(), 5000);
  },

  showMessage: function(text, type = 'info') {
    const messageDiv = document.getElementById('message');
    if (!messageDiv) return;
    
    messageDiv.textContent = text;
    messageDiv.className = 'message ' + type;
    setTimeout(() => {
      messageDiv.className = 'message';
    }, 4000);
  },

  loadEvents: async function() {
    try {
      const response = await fetch(api('/events.json'));
      const events = await response.json();
      this.renderEvents(events);
    } catch (error) {
      console.error('Chyba při načítání:', error);
      const eventsList = document.getElementById('eventsList');
      if (eventsList) {
        eventsList.innerHTML = '<div class="empty-state">❌ Chyba při načítání eventů</div>';
      }
    }
  },

  renderEvents: function(events) {
    const eventsList = document.getElementById('eventsList');
    if (!eventsList) return;

    if (!Array.isArray(events) || events.length === 0) {
      eventsList.innerHTML = '<div class="empty-state">📭 Zatím žádné eventy</div>';
      return;
    }
    
    eventsList.innerHTML = events.map((event, index) => `
      <div class="event-item">
        <div class="event-info">
          <div class="event-date">${this.formatDate(event.date)}</div>
          <div class="event-text">${this.escapeHtml(event.text)}</div>
        </div>
        <button class="event-delete" onclick="EventsManager.deleteEvent(${index})">🗑 Smazat</button>
      </div>
    `).join('');
  },

  deleteEvent: async function(index) {
    if (!confirm('Opravdu chceš smazat tento event?')) return;
    
    try {
      const response = await fetch(api('/events'), {
        method: 'DELETE',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ index })
      });
      
      const result = await response.json();
      
      if (result.ok) {
        this.showMessage('✓ Event smazán', 'success');
        this.loadEvents();
      } else {
        this.showMessage(`❌ Chyba: ${result.error}`, 'error');
      }
    } catch (error) {
      this.showMessage('❌ Chyba při mazání', 'error');
      console.error(error);
    }
  },

  formatDate: function(dateStr) {
    const date = new Date(dateStr + 'T00:00:00');
    return date.toLocaleDateString('cs-CZ', {
      month: 'long',
      day: 'numeric'
    });
  },

  escapeHtml: function(text) {
    const map = {
      '&': '&amp;',
      '<': '&lt;',
      '>': '&gt;',
      '"': '&quot;',
      "'": '&#039;'
    };
    return text.replace(/[&<>"']/g, m => map[m]);
  },

  // ========== DATEPICKER METODY ==========
  initDatepicker: function() {
    const eventDateDisplay = document.getElementById('eventDateDisplay');
    const calendar = document.getElementById('calendar');
    const prevMonth = document.getElementById('prevMonth');
    const nextMonth = document.getElementById('nextMonth');

    if (!eventDateDisplay || !calendar) return;

    this.currentDate = new Date();
    
    // Klik na input → otevření kalendáře
    eventDateDisplay.addEventListener('click', () => {
      calendar.style.display = calendar.style.display === 'none' ? 'block' : 'none';
      if (calendar.style.display === 'block') {
        this.renderCalendar();
      }
    });

    // Navigace měsíců
    prevMonth.addEventListener('click', () => {
      this.currentDate.setMonth(this.currentDate.getMonth() - 1);
      this.renderCalendar();
    });

    nextMonth.addEventListener('click', () => {
      this.currentDate.setMonth(this.currentDate.getMonth() + 1);
      this.renderCalendar();
    });

    // Zavření kalendáře kliknutím mimo
    document.addEventListener('click', (e) => {
      const datepickerWrapper = document.querySelector('.datepicker-wrapper');
      if (datepickerWrapper && !datepickerWrapper.contains(e.target)) {
        calendar.style.display = 'none';
      }
    });
  },

  renderCalendar: function() {
    const monthYear = document.getElementById('monthYear');
    const calendarDays = document.getElementById('calendarDays');
    const eventDate = document.getElementById('eventDate');

    const year = this.currentDate.getFullYear();
    const month = this.currentDate.getMonth();

    // Nastavit nadpis měsíce (bez roku — opakuje se každoročně)
    const monthNames = ['Leden', 'Únor', 'Březen', 'Duben', 'Květen', 'Červen',
              'Červenec', 'Srpen', 'Září', 'Říjen', 'Listopad', 'Prosince'];
    monthYear.textContent = `${monthNames[month]}`;

    // Zjistit první den měsíce a počet dní
    // JS: 0=Ne..6=So, UI: 0=Po..6=Ne
    const firstDay = (new Date(year, month, 1).getDay() + 6) % 7;
    const daysInMonth = new Date(year, month + 1, 0).getDate();
    const daysInPrevMonth = new Date(year, month, 0).getDate();

    calendarDays.innerHTML = '';

    // Dny z předchozího měsíce
    for (let i = firstDay - 1; i >= 0; i--) {
      const day = daysInPrevMonth - i;
      const div = document.createElement('div');
      div.className = 'calendar-day other-month';
      div.textContent = day;
      calendarDays.appendChild(div);
    }

    // Dny aktuálního měsíce
    const today = new Date();
    const selectedDate = eventDate.value ? new Date(eventDate.value + 'T00:00:00') : null;

    for (let day = 1; day <= daysInMonth; day++) {
      const div = document.createElement('div');
      const date = new Date(year, month, day);
      const dateStr = `${year}-${String(month + 1).padStart(2, '0')}-${String(day).padStart(2, '0')}`;

      div.className = 'calendar-day';
      div.textContent = day;

      // Zvýraznit dnešek
      if (date.toDateString() === today.toDateString()) {
        div.classList.add('today');
      }

      // Zvýraznit vybrané datum
      if (selectedDate && date.toDateString() === selectedDate.toDateString()) {
        div.classList.add('selected');
      }

      // Klik na den
      div.addEventListener('click', () => {
        document.getElementById('eventDate').value = dateStr;
        this.updateDateDisplay();
        document.getElementById('calendar').style.display = 'none';
      });

      calendarDays.appendChild(div);
    }

    // Dny z příštího měsíce
    const totalCells = calendarDays.children.length;
    const remainingCells = 42 - totalCells;
    for (let day = 1; day <= remainingCells; day++) {
      const div = document.createElement('div');
      div.className = 'calendar-day other-month';
      div.textContent = day;
      calendarDays.appendChild(div);
    }
  },

  updateDateDisplay: function() {
    const eventDate = document.getElementById('eventDate');
    const eventDateDisplay = document.getElementById('eventDateDisplay');

    if (!eventDate.value) {
      eventDateDisplay.value = '';
      return;
    }

    const date = new Date(eventDate.value + 'T00:00:00');
    // Zobrazit pouze den a měsíc — rok se vynechává
    const options = { month: '2-digit', day: '2-digit' };
    eventDateDisplay.value = date.toLocaleDateString('cs-CZ', options);
  }
};

// Spusť events manager když je stránka připravena
document.addEventListener('DOMContentLoaded', () => {
  if (document.getElementById('eventDate')) {
    window.EventsManager.init();
  }
});

// =========================
// Watch setting override (clock + display MVP)
// =========================

let _ambientSaveTimerV2 = null;
let _clockSettingsSaveTimerV2 = null;
let _watchAlarmVolumeTestResetTimer = null;
let _watchAlarmVolumePreviewTimer = null;
let _watchToneTestResetTimer = null;

function getLastSundayOfMonth(year, monthIndex) {
  const d = new Date(year, monthIndex + 1, 0); // posledni den mesice
  const day = d.getDay(); // 0=Ne..6=So
  d.setDate(d.getDate() - day); // posun na posledni nedeli
  return d;
}

function formatDateCzShort(d) {
  const dd = String(d.getDate()).padStart(2, "0");
  const mm = String(d.getMonth() + 1).padStart(2, "0");
  const yyyy = d.getFullYear();
  return `${dd}.${mm}.${yyyy}`;
}

function formatHm(hour, min) {
  return `${String(hour).padStart(2, "0")}:${String(min).padStart(2, "0")}`;
}

function getNthWeekdayOfMonth(year, monthIndex, week, weekday) {
  if (week === 5) {
    const d = new Date(year, monthIndex + 1, 0); // posledni den mesice
    const delta = (d.getDay() - weekday + 7) % 7;
    d.setDate(d.getDate() - delta);
    return d;
  }
  const first = new Date(year, monthIndex, 1);
  const offset = (weekday - first.getDay() + 7) % 7;
  const day = 1 + offset + (week - 1) * 7;
  const d = new Date(year, monthIndex, day);
  if (d.getMonth() !== monthIndex) return null;
  return d;
}

function parsePosixMRule(ruleText) {
  const m = /^M(\d{1,2})\.(\d)\.(\d)(?:\/(\d{1,2})(?::(\d{1,2}))?)?$/.exec(String(ruleText || "").trim());
  if (!m) return null;
  const month = parseInt(m[1], 10);
  const week = parseInt(m[2], 10);
  const weekday = parseInt(m[3], 10);
  const hour = (m[4] != null) ? parseInt(m[4], 10) : 2;
  const min = (m[5] != null) ? parseInt(m[5], 10) : 0;

  if (month < 1 || month > 12) return null;
  if (week < 1 || week > 5) return null;
  if (weekday < 0 || weekday > 6) return null;
  if (hour < 0 || hour > 23) return null;
  if (min < 0 || min > 59) return null;
  return { month, week, weekday, hour, min };
}

function parseCustomDstTransitions(tzRule, year) {
  const parts = String(tzRule || "").split(",");
  if (parts.length < 3) return null;

  const startRule = parsePosixMRule(parts[parts.length - 2]);
  const endRule = parsePosixMRule(parts[parts.length - 1]);
  if (!startRule || !endRule) return null;

  const startDate = getNthWeekdayOfMonth(year, startRule.month - 1, startRule.week, startRule.weekday);
  const endDate = getNthWeekdayOfMonth(year, endRule.month - 1, endRule.week, endRule.weekday);
  if (!startDate || !endDate) return null;

  return {
    startDate,
    startHour: startRule.hour,
    startMin: startRule.min,
    endDate,
    endHour: endRule.hour,
    endMin: endRule.min
  };
}

function buildDstHintByMode(mode, tzRule) {
  if (mode === 0) {
    return "Staly zimni cas (CET-1): letni/zimni prechod je vypnuty.";
  }
  if (mode === 3) {
    return "Staly letni cas (CEST-2): letni/zimni prechod je vypnuty.";
  }
  if (mode === 2) {
    const year = new Date().getFullYear();
    const parsed = parseCustomDstTransitions(tzRule, year);
    if (!parsed) {
      return "Vlastni pravidlo: nelze spocitat datum (podporeno M...,..., napr. CET-1CEST,M3.5.0/2,M10.5.0/3).";
    }
    return `Vlastni ${year}: letni cas ${formatDateCzShort(parsed.startDate)} ve ${formatHm(parsed.startHour, parsed.startMin)}, zimni cas ${formatDateCzShort(parsed.endDate)} ve ${formatHm(parsed.endHour, parsed.endMin)}.`;
  }

  const year = new Date().getFullYear();
  const start = getLastSundayOfMonth(year, 2);   // brezen
  const end = getLastSundayOfMonth(year, 9);     // rijen
  return `EU ${year}: letni cas ${formatDateCzShort(start)} ve 02:00, zimni cas ${formatDateCzShort(end)} ve 03:00.`;
}

function updateDstHintText(dstModeEl, tzRuleEl, dstHintEl) {
  if (!dstModeEl || !dstHintEl) return;
  const mode = parseInt(dstModeEl.value || "1", 10);
  const rule = tzRuleEl ? String(tzRuleEl.value || "") : "";
  dstHintEl.textContent = buildDstHintByMode(mode, rule);
}

function normalizeMdnsHostInput(raw) {
  return String(raw || "").trim().toLowerCase();
}

function isValidMdnsHost(host) {
  if (!/^[a-z0-9-]{1,31}$/.test(host)) return false;
  if (host.startsWith("-") || host.endsWith("-")) return false;
  return true;
}

function setCurrentMdnsHostLabel(host) {
  const el = document.getElementById("wifi-current-mdns");
  if (!el) return;
  const h = String(host || "").trim();
  el.textContent = h ? `${h}.local` : "hodiny2.local";
}

function scheduleClockSettingsPatchV2(patch, delay = 300) {
  clearTimeout(_clockSettingsSaveTimerV2);
  _clockSettingsSaveTimerV2 = setTimeout(() => {
    apiPostJSON("/clock/settings", patch).catch(err => console.warn("clock settings update fail:", err));
  }, delay);
}

function bindClockSettingsControlsV2() {
  const time24h = document.getElementById("time24h");
  const showAmbientBar = document.getElementById("showAmbientBar");
  const hourlyChimeEnable = document.getElementById("hourlyChimeEnable");
  const scrollSpeed = document.getElementById("scrollSpeed");
  const scrollSpeedLabel = document.getElementById("scrollSpeedLabel");
  const displayTheme = document.getElementById("displayTheme");
  const bgR = document.getElementById("bgR");
  const bgG = document.getElementById("bgG");
  const bgB = document.getElementById("bgB");
  const bgRLabel = document.getElementById("bgRLabel");
  const bgGLabel = document.getElementById("bgGLabel");
  const bgBLabel = document.getElementById("bgBLabel");
  const bgPreview = document.getElementById("bgPreview");
  const clockR = document.getElementById("clockR");
  const clockG = document.getElementById("clockG");
  const clockB = document.getElementById("clockB");
  const clockRLabel = document.getElementById("clockRLabel");
  const clockGLabel = document.getElementById("clockGLabel");
  const clockBLabel = document.getElementById("clockBLabel");
  const clockPreview = document.getElementById("clockPreview");
  const nightEnable = document.getElementById("nightEnable");
  const nightStart = document.getElementById("nightStart");
  const nightStartMin = document.getElementById("nightStartMin");
  const nightEnd = document.getElementById("nightEnd");
  const nightEndMin = document.getElementById("nightEndMin");
  const nightIntensity = document.getElementById("nightIntensity");
  const nightIntensityLabel = document.getElementById("nightIntensityLabel");
  const dstMode = document.getElementById("dstMode");
  const tzRule = document.getElementById("tzRule");
  const dstHint = document.getElementById("dstHint");

  if (time24h) time24h.addEventListener("change", () => scheduleClockSettingsPatchV2({ time_24h: !!time24h.checked }));
  if (showAmbientBar) showAmbientBar.addEventListener("change", () => scheduleClockSettingsPatchV2({ show_ambient_bar: !!showAmbientBar.checked }));
  if (hourlyChimeEnable) hourlyChimeEnable.addEventListener("change", () => scheduleClockSettingsPatchV2({ hourly_chime_enable: !!hourlyChimeEnable.checked }));

  if (scrollSpeed && scrollSpeedLabel) {
    scrollSpeed.addEventListener("input", () => { scrollSpeedLabel.textContent = String(scrollSpeed.value); });
    scrollSpeed.addEventListener("change", () => scheduleClockSettingsPatchV2({ scroll_speed: parseInt(scrollSpeed.value, 10) }));
  }

  if (displayTheme) {
    displayTheme.addEventListener("change", () => scheduleClockSettingsPatchV2({ display_theme: parseInt(displayTheme.value, 10) }));
  }

  function setRgbSliderGradient(slider, fromColor, toColor) {
    if (!slider) return;
    slider.style.background = `linear-gradient(90deg, ${fromColor}, ${toColor})`;
  }

  function updateRgbPreviewAndGradients() {
    const rBg = bgR ? parseInt(bgR.value || "0", 10) : 0;
    const gBg = bgG ? parseInt(bgG.value || "0", 10) : 0;
    const bBg = bgB ? parseInt(bgB.value || "0", 10) : 0;
    const rClk = clockR ? parseInt(clockR.value || "0", 10) : 0;
    const gClk = clockG ? parseInt(clockG.value || "0", 10) : 0;
    const bClk = clockB ? parseInt(clockB.value || "0", 10) : 0;

    if (bgPreview) bgPreview.style.background = `rgb(${rBg}, ${gBg}, ${bBg})`;
    if (clockPreview) clockPreview.style.background = `rgb(${rClk}, ${gClk}, ${bClk})`;

    setRgbSliderGradient(bgR, `rgb(0, ${gBg}, ${bBg})`, `rgb(255, ${gBg}, ${bBg})`);
    setRgbSliderGradient(bgG, `rgb(${rBg}, 0, ${bBg})`, `rgb(${rBg}, 255, ${bBg})`);
    setRgbSliderGradient(bgB, `rgb(${rBg}, ${gBg}, 0)`, `rgb(${rBg}, ${gBg}, 255)`);

    setRgbSliderGradient(clockR, `rgb(0, ${gClk}, ${bClk})`, `rgb(255, ${gClk}, ${bClk})`);
    setRgbSliderGradient(clockG, `rgb(${rClk}, 0, ${bClk})`, `rgb(${rClk}, 255, ${bClk})`);
    setRgbSliderGradient(clockB, `rgb(${rClk}, ${gClk}, 0)`, `rgb(${rClk}, ${gClk}, 255)`);
  }

  function pushCustomColors() {
    if (!bgR || !bgG || !bgB || !clockR || !clockG || !clockB) return;
    if (displayTheme && displayTheme.value !== "4") {
      displayTheme.value = "4";
    }
    scheduleClockSettingsPatchV2({
      display_theme: 4,
      display_bg_r: parseInt(bgR.value, 10),
      display_bg_g: parseInt(bgG.value, 10),
      display_bg_b: parseInt(bgB.value, 10),
      display_clock_r: parseInt(clockR.value, 10),
      display_clock_g: parseInt(clockG.value, 10),
      display_clock_b: parseInt(clockB.value, 10),
    });
  }

  if (bgR && bgRLabel) {
    bgR.addEventListener("input", () => { bgRLabel.textContent = String(bgR.value); updateRgbPreviewAndGradients(); });
    bgR.addEventListener("change", pushCustomColors);
  }
  if (bgG && bgGLabel) {
    bgG.addEventListener("input", () => { bgGLabel.textContent = String(bgG.value); updateRgbPreviewAndGradients(); });
    bgG.addEventListener("change", pushCustomColors);
  }
  if (bgB && bgBLabel) {
    bgB.addEventListener("input", () => { bgBLabel.textContent = String(bgB.value); updateRgbPreviewAndGradients(); });
    bgB.addEventListener("change", pushCustomColors);
  }
  if (clockR && clockRLabel) {
    clockR.addEventListener("input", () => { clockRLabel.textContent = String(clockR.value); updateRgbPreviewAndGradients(); });
    clockR.addEventListener("change", pushCustomColors);
  }
  if (clockG && clockGLabel) {
    clockG.addEventListener("input", () => { clockGLabel.textContent = String(clockG.value); updateRgbPreviewAndGradients(); });
    clockG.addEventListener("change", pushCustomColors);
  }
  if (clockB && clockBLabel) {
    clockB.addEventListener("input", () => { clockBLabel.textContent = String(clockB.value); updateRgbPreviewAndGradients(); });
    clockB.addEventListener("change", pushCustomColors);
  }

  if (nightEnable) nightEnable.addEventListener("change", () => scheduleClockSettingsPatchV2({ night_mode_enable: !!nightEnable.checked }));
  if (nightStart) nightStart.addEventListener("change", () => scheduleClockSettingsPatchV2({ night_start_hh: parseInt(nightStart.value, 10) }));
  if (nightStartMin) nightStartMin.addEventListener("change", () => scheduleClockSettingsPatchV2({ night_start_mm: parseInt(nightStartMin.value, 10) }));
  if (nightEnd) nightEnd.addEventListener("change", () => scheduleClockSettingsPatchV2({ night_end_hh: parseInt(nightEnd.value, 10) }));
  if (nightEndMin) nightEndMin.addEventListener("change", () => scheduleClockSettingsPatchV2({ night_end_mm: parseInt(nightEndMin.value, 10) }));

  if (nightIntensity && nightIntensityLabel) {
    nightIntensity.addEventListener("input", () => { nightIntensityLabel.textContent = String(nightIntensity.value); });
    nightIntensity.addEventListener("change", () => scheduleClockSettingsPatchV2({ night_intensity: parseInt(nightIntensity.value, 10) }));
  }

  if (dstMode) {
    dstMode.addEventListener("change", () => {
      const mode = parseInt(dstMode.value, 10);
      if (tzRule) tzRule.disabled = (mode !== 2);
      updateDstHintText(dstMode, tzRule, dstHint);
      scheduleClockSettingsPatchV2({ dst_mode: mode });
    });
  }
  if (tzRule) {
    tzRule.addEventListener("input", () => {
      updateDstHintText(dstMode, tzRule, dstHint);
    });
    tzRule.addEventListener("change", () => {
      const value = String(tzRule.value || "").trim();
      if (!value) return;
      updateDstHintText(dstMode, tzRule, dstHint);
      scheduleClockSettingsPatchV2({ tz_rule: value }, 100);
    });
  }

  updateRgbPreviewAndGradients();
}

function applyClockSettingsToUiV2(data) {
  const time24h = document.getElementById("time24h");
  const showAmbientBar = document.getElementById("showAmbientBar");
  const hourlyChimeEnable = document.getElementById("hourlyChimeEnable");
  const scrollSpeed = document.getElementById("scrollSpeed");
  const scrollSpeedLabel = document.getElementById("scrollSpeedLabel");
  const displayTheme = document.getElementById("displayTheme");
  const bgR = document.getElementById("bgR");
  const bgG = document.getElementById("bgG");
  const bgB = document.getElementById("bgB");
  const bgRLabel = document.getElementById("bgRLabel");
  const bgGLabel = document.getElementById("bgGLabel");
  const bgBLabel = document.getElementById("bgBLabel");
  const bgPreview = document.getElementById("bgPreview");
  const clockR = document.getElementById("clockR");
  const clockG = document.getElementById("clockG");
  const clockB = document.getElementById("clockB");
  const clockRLabel = document.getElementById("clockRLabel");
  const clockGLabel = document.getElementById("clockGLabel");
  const clockBLabel = document.getElementById("clockBLabel");
  const clockPreview = document.getElementById("clockPreview");
  const nightEnable = document.getElementById("nightEnable");
  const nightStart = document.getElementById("nightStart");
  const nightStartMin = document.getElementById("nightStartMin");
  const nightEnd = document.getElementById("nightEnd");
  const nightEndMin = document.getElementById("nightEndMin");
  const nightIntensity = document.getElementById("nightIntensity");
  const nightIntensityLabel = document.getElementById("nightIntensityLabel");
  const dstMode = document.getElementById("dstMode");
  const tzRule = document.getElementById("tzRule");
  const dstHint = document.getElementById("dstHint");
  const mdnsInput = document.getElementById("wifiMdnsHostInput");

  if (time24h && data.time_24h != null) time24h.checked = !!data.time_24h;
  if (showAmbientBar && data.show_ambient_bar != null) showAmbientBar.checked = !!data.show_ambient_bar;
  if (hourlyChimeEnable && data.hourly_chime_enable != null) hourlyChimeEnable.checked = !!data.hourly_chime_enable;
  if (scrollSpeed && data.scroll_speed != null) {
    scrollSpeed.value = String(data.scroll_speed);
    if (scrollSpeedLabel) scrollSpeedLabel.textContent = String(data.scroll_speed);
  }
  if (displayTheme && data.display_theme != null) {
    displayTheme.value = String(data.display_theme);
  }
  if (bgR && data.display_bg_r != null) {
    bgR.value = String(data.display_bg_r);
    if (bgRLabel) bgRLabel.textContent = String(data.display_bg_r);
  }
  if (bgG && data.display_bg_g != null) {
    bgG.value = String(data.display_bg_g);
    if (bgGLabel) bgGLabel.textContent = String(data.display_bg_g);
  }
  if (bgB && data.display_bg_b != null) {
    bgB.value = String(data.display_bg_b);
    if (bgBLabel) bgBLabel.textContent = String(data.display_bg_b);
  }
  if (clockR && data.display_clock_r != null) {
    clockR.value = String(data.display_clock_r);
    if (clockRLabel) clockRLabel.textContent = String(data.display_clock_r);
  }
  if (clockG && data.display_clock_g != null) {
    clockG.value = String(data.display_clock_g);
    if (clockGLabel) clockGLabel.textContent = String(data.display_clock_g);
  }
  if (clockB && data.display_clock_b != null) {
    clockB.value = String(data.display_clock_b);
    if (clockBLabel) clockBLabel.textContent = String(data.display_clock_b);
  }
  if (bgPreview) {
    const r = bgR ? parseInt(bgR.value || "0", 10) : 0;
    const g = bgG ? parseInt(bgG.value || "0", 10) : 0;
    const b = bgB ? parseInt(bgB.value || "0", 10) : 0;
    bgPreview.style.background = `rgb(${r}, ${g}, ${b})`;
  }
  if (clockPreview) {
    const r = clockR ? parseInt(clockR.value || "0", 10) : 0;
    const g = clockG ? parseInt(clockG.value || "0", 10) : 0;
    const b = clockB ? parseInt(clockB.value || "0", 10) : 0;
    clockPreview.style.background = `rgb(${r}, ${g}, ${b})`;
  }
  if (nightEnable && data.night_mode_enable != null) nightEnable.checked = !!data.night_mode_enable;
  if (nightStart && data.night_start_hh != null) nightStart.value = String(data.night_start_hh);
  if (nightStartMin && data.night_start_mm != null) nightStartMin.value = String(data.night_start_mm);
  if (nightEnd && data.night_end_hh != null) nightEnd.value = String(data.night_end_hh);
  if (nightEndMin && data.night_end_mm != null) nightEndMin.value = String(data.night_end_mm);
  if (nightIntensity && data.night_intensity != null) {
    nightIntensity.value = String(data.night_intensity);
    if (nightIntensityLabel) nightIntensityLabel.textContent = String(data.night_intensity);
  }
  if (dstMode && data.dst_mode != null) {
    dstMode.value = String(data.dst_mode);
  }
  if (tzRule && data.tz_rule != null) {
    tzRule.value = String(data.tz_rule || "");
  }
  if (mdnsInput && data.mdns_host != null) {
    mdnsInput.value = String(data.mdns_host || "");
    mdnsInput.dataset.current = String(data.mdns_host || "");
  }
  setCurrentMdnsHostLabel(data.mdns_host);
  if (tzRule && dstMode) {
    tzRule.disabled = (parseInt(dstMode.value || "1", 10) !== 2);
  }
  updateDstHintText(dstMode, tzRule, dstHint);
}

window.initWatchSetting = async function () {
  setCurrentMdnsHostLabel("hodiny2");
  const mdnsInput = document.getElementById("wifiMdnsHostInput");
  if (mdnsInput && mdnsInput.dataset) mdnsInput.dataset.current = "hodiny2";
  loadWatchAlarmVolume();
  loadCurrentWifiInfo();
  try {
    const data = await apiGetJSON("/clock/settings");
    const v = parseInt((data && data.ambient_offset != null) ? data.ambient_offset : 0, 10);
    const slider = document.getElementById("calibrationSlider");
    const label = document.getElementById("calibrationLabel");
    if (slider) slider.value = v;
    if (label) label.textContent = v;

    applyClockSettingsToUiV2(data);
    bindClockSettingsControlsV2();
  } catch (e) {
    console.warn("nelze nacist /clock/settings:", e);
  }
};

window.loadCurrentWifiInfo = async function () {
  const el = document.getElementById("wifi-current-ssid");
  if (!el) return;
  try {
    const data = await apiGetJSON("/wifi/current");
    if (data && data.connected && data.ssid) {
      const ip = (data.ip || "").trim();
      el.textContent = ip ? `${data.ssid} (IP: ${ip})` : data.ssid;
    } else {
      el.textContent = "(nepripojeno)";
    }
  } catch (e) {
    console.warn("wifi current fail:", e);
    el.textContent = "(nedostupne)";
  }
};

window.handleSliderChange = function (value) {
  const label = document.getElementById("calibrationLabel");
  if (label) label.textContent = value;

  clearTimeout(_ambientSaveTimerV2);
  _ambientSaveTimerV2 = setTimeout(() => {
    const v = parseInt(value, 10);
    apiPostJSON("/set_ambient_offset", { offset: v })
      .then(() => apiPostJSON("/clock/settings", { ambient_offset: v }))
      .catch(err => console.warn("Kalibrace selhala:", err));
  }, 400);
};

window.saveAllToConfig = async function () {
  const msg = document.getElementById("save-config-msg");
  try {
    await apiPostJSON("/clock/settings/save", {});
    if (msg) { msg.textContent = "OK ulozeno"; setTimeout(() => msg.textContent = "", 1500); }
  } catch (e) {
    console.warn("config save fail:", e);
    if (msg) { msg.textContent = "chyba ulozeni"; setTimeout(() => msg.textContent = "", 2500); }
  }
};

window.onWatchAlarmVolumeInput = function (value) {
  const label = document.getElementById("watchAlarmVolumeLabel");
  const v = Math.max(0, Math.min(100, parseInt(value || "0", 10)));
  if (label) label.textContent = `${v}%`;

  clearTimeout(_watchAlarmVolumePreviewTimer);
  _watchAlarmVolumePreviewTimer = setTimeout(() => {
    apiPostJSON("/alarm/volume_preview", { volume_pct: v }).catch((e) => {
      console.warn("watch volume preview fail:", e);
    });
  }, 120);
};

function resetWatchAlarmVolumeTestButton() {
  clearTimeout(_watchAlarmVolumeTestResetTimer);
  _watchAlarmVolumeTestResetTimer = null;
  const btn = document.getElementById("watchAlarmVolumeTestBtn");
  if (btn) btn.textContent = "Test hlasitosti";
}

function resetWatchToneTestButton() {
  clearTimeout(_watchToneTestResetTimer);
  _watchToneTestResetTimer = null;
  const btn = document.getElementById("watchToneTestBtn");
  if (btn) btn.textContent = "Test tonu";
}

function estimateMelodyDurationMsV2(pattern) {
  let total = 0;
  String(pattern || "").split(",").forEach((part) => {
    const mm = String(part || "").trim().match(/^(\d+):(\d+)$/);
    if (!mm) return;
    const dur = parseInt(mm[2], 10);
    if (Number.isFinite(dur) && dur > 0) total += dur;
  });
  return total;
}

async function getDefaultMelodyForVolumeTestV2() {
  const data = await apiGetJSON("/melody/list");
  const melodies = (data && Array.isArray(data.melodies)) ? data.melodies : [];
  if (!melodies.length) return { id: 1, pattern: "" };

  const byName = melodies.find((m) => String(m && m.name ? m.name : "").trim().toLowerCase() === "default");
  if (byName && Number.isFinite(Number(byName.id))) {
    return { id: Number(byName.id), pattern: String(byName.pattern || "") };
  }

  const byId = melodies.find((m) => Number(m && m.id) === 1);
  if (byId) return { id: 1, pattern: String(byId.pattern || "") };

  return { id: Number(melodies[0].id) || 1, pattern: String(melodies[0].pattern || "") };
}

window.loadWatchAlarmVolume = async function () {
  const slider = document.getElementById("watchAlarmVolume");
  const label = document.getElementById("watchAlarmVolumeLabel");
  const idleSel = document.getElementById("watchPiezoIdleLevel");
  if (!slider || !label) return;
  try {
    const data = await apiGetJSON("/alarm/volume");
    const v = (data && Number.isFinite(data.volume_pct)) ? Math.max(0, Math.min(100, data.volume_pct)) : 10;
    const idleHigh = !!(data && data.piezo_idle_high);
    slider.value = String(v);
    label.textContent = `${v}%`;
    if (idleSel) idleSel.value = idleHigh ? "1" : "0";
  } catch (e) {
    console.warn("load alarm volume fail:", e);
  }
};

window.saveWatchAlarmVolume = async function () {
  const slider = document.getElementById("watchAlarmVolume");
  const idleSel = document.getElementById("watchPiezoIdleLevel");
  const msg = document.getElementById("watchAlarmVolumeMsg");
  const v = Math.max(0, Math.min(100, parseInt((slider && slider.value) || "10", 10)));
  const idleHigh = ((idleSel && idleSel.value) || "0") === "1";
  try {
    await apiPostJSON("/alarm/volume", { volume_pct: v, piezo_idle_high: idleHigh });
    if (msg) { msg.textContent = `OK hlasitost ${v}%, klid ${idleHigh ? "HIGH" : "LOW"}`; setTimeout(() => msg.textContent = "", 1600); }
  } catch (e) {
    console.warn("save alarm volume fail:", e);
    if (msg) { msg.textContent = "chyba ulozeni hlasitosti"; setTimeout(() => msg.textContent = "", 2500); }
  }
};

window.testWatchAlarmVolume = async function () {
  const btn = document.getElementById("watchAlarmVolumeTestBtn");
  const msg = document.getElementById("watchAlarmVolumeMsg");
  try {
    const def = await getDefaultMelodyForVolumeTestV2();
    const res = await apiPostJSON("/melody/test", { melody_id: def.id });
    if (res && res.started) {
      if (btn) btn.textContent = "Stop testu";
      if (msg) { msg.textContent = "prehravam default melodii"; }
      const estimated = estimateMelodyDurationMsV2(def.pattern);
      const wait = Math.max(700, estimated + 400);
      clearTimeout(_watchAlarmVolumeTestResetTimer);
      _watchAlarmVolumeTestResetTimer = setTimeout(() => {
        resetWatchAlarmVolumeTestButton();
        if (msg) msg.textContent = "";
      }, wait);
    } else if (res && res.stopped) {
      resetWatchAlarmVolumeTestButton();
      if (msg) { msg.textContent = "test zastaven"; setTimeout(() => msg.textContent = "", 1200); }
    } else {
      if (btn) btn.textContent = "Stop testu";
    }
  } catch (e) {
    console.warn("watch alarm volume test fail:", e);
    resetWatchAlarmVolumeTestButton();
    if (msg) { msg.textContent = "test hlasitosti selhal"; setTimeout(() => msg.textContent = "", 2500); }
  }
};

window.testWatchTone = async function () {
  const btn = document.getElementById("watchToneTestBtn");
  const msg = document.getElementById("watchToneTestMsg");
  try {
    await apiPostJSON("/clock/test_tone", {});
    if (btn) btn.textContent = "Hraje...";
    if (msg) msg.textContent = "test tonu odeslan";
    clearTimeout(_watchToneTestResetTimer);
    _watchToneTestResetTimer = setTimeout(() => {
      resetWatchToneTestButton();
      if (msg) msg.textContent = "";
    }, 500);
  } catch (e) {
    console.warn("watch tone test fail:", e);
    resetWatchToneTestButton();
    if (msg) { msg.textContent = "test tonu selhal"; setTimeout(() => msg.textContent = "", 2500); }
  }
};

window.scanWifiNetworks = async function () {
  const sel = document.getElementById("wifiSsidSelect");
  const msg = document.getElementById("wifi-save-msg");
  try {
    if (sel) sel.innerHTML = '<option value="">-- nacitam --</option>';
    const data = await apiGetJSON("/wifi/scan");
    if (!sel) return;
    sel.innerHTML = '<option value="">-- vyber sit --</option>';
    const nets = (data && Array.isArray(data.networks)) ? data.networks : [];
    nets.forEach((n) => {
      if (!n || !n.ssid) return;
      const o = document.createElement("option");
      o.value = n.ssid;
      o.textContent = `${n.ssid} (${n.rssi} dBm)`;
      sel.appendChild(o);
    });
    if (msg) { msg.textContent = `nalezeno siti: ${nets.length}`; setTimeout(() => msg.textContent = "", 2000); }
  } catch (e) {
    console.warn("wifi scan fail:", e);
    if (msg) { msg.textContent = "scan selhal"; setTimeout(() => msg.textContent = "", 2500); }
  }
};

window.onWifiSsidSelected = function (ssid) {
  const manual = document.getElementById("wifiSsidManual");
  if (manual) manual.value = ssid || "";
};

window.toggleWifiPasswordVisibility = function (visible) {
  const pass = document.getElementById("wifiPassInput");
  if (!pass) return;
  pass.type = visible ? "text" : "password";
};

window.applyWifiSettings = async function () {
  const sel = document.getElementById("wifiSsidSelect");
  const manual = document.getElementById("wifiSsidManual");
  const pass = document.getElementById("wifiPassInput");
  const msg = document.getElementById("wifi-save-msg");
  const mdnsInput = document.getElementById("wifiMdnsHostInput");

  const ssidManual = manual && manual.value ? manual.value.trim() : "";
  const ssidSelect = sel && sel.value ? sel.value.trim() : "";
  const ssid = ssidManual || ssidSelect;
  const password = pass && pass.value ? pass.value : "";
  let mdnsHost = normalizeMdnsHostInput(mdnsInput && mdnsInput.value ? mdnsInput.value : "");
  if (!mdnsHost && mdnsInput && mdnsInput.dataset && mdnsInput.dataset.current) {
    mdnsHost = normalizeMdnsHostInput(mdnsInput.dataset.current);
  }

  if (!mdnsHost) {
    if (msg) { msg.textContent = "zadej lokalni jmeno (napr. hodiny2)"; setTimeout(() => msg.textContent = "", 3000); }
    return;
  }
  if (!isValidMdnsHost(mdnsHost)) {
    if (msg) { msg.textContent = "neplatne lokalni jmeno (.local)"; setTimeout(() => msg.textContent = "", 3000); }
    return;
  }

  if (mdnsInput) mdnsInput.value = mdnsHost;
  if (mdnsInput && mdnsInput.dataset) mdnsInput.dataset.current = mdnsHost;
  setCurrentMdnsHostLabel(mdnsHost);

  try {
    const body = { mdns_host: mdnsHost };
    if (ssid) {
      body.ssid = ssid;
      body.password = password;
    }
    await apiPostJSON("/wifi/settings", body);
    if (msg) msg.textContent = ssid ? "ulozeno WiFi + jmeno, restart..." : "ulozeno jmeno, restart...";
  } catch (e) {
    console.warn("wifi save fail:", e);
    if (msg) { msg.textContent = "ulozeni selhalo"; setTimeout(() => msg.textContent = "", 2500); }
  }
};
