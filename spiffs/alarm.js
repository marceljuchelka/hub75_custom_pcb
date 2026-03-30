function getRepeatMaskFromUi() {
  let mask = 0;
  document.querySelectorAll(".day-cb").forEach((cb) => {
    if (cb.checked) mask |= parseInt(cb.value, 10);
  });
  return mask;
}

function setRepeatMask(mask) {
  document.querySelectorAll(".day-cb").forEach((cb) => {
    const bit = parseInt(cb.value, 10);
    cb.checked = !!(mask & bit);
  });
}

window.setWorkdays = function () { setRepeatMask(62); };  // Po..Pa
window.setWeekend = function () { setRepeatMask(65); };   // Ne + So
window.setEveryday = function () { setRepeatMask(127); }; // Ne..So

function showMsg(id, text, timeoutMs = 1800) {
  const el = document.getElementById(id);
  if (!el) return;
  el.textContent = text;
  if (timeoutMs > 0) setTimeout(() => { el.textContent = ""; }, timeoutMs);
}

const ALARM_LABEL_MAX_CHARS = 50;

function normalizeAlarmLabel(value) {
  return String(value || "").trim().slice(0, ALARM_LABEL_MAX_CHARS);
}

function updateAlarmLabelCount() {
  const input = document.getElementById("alarmLabel");
  const count = document.getElementById("alarmCharCount");
  if (!input || !count) return;
  const len = String(input.value || "").length;
  count.textContent = `${len}/${ALARM_LABEL_MAX_CHARS}`;
  if (len === 0) {
    count.className = "char-count";
  } else if (len > ALARM_LABEL_MAX_CHARS) {
    count.className = "char-count error";
  } else if (len >= (ALARM_LABEL_MAX_CHARS - 10)) {
    count.className = "char-count warning";
  } else {
    count.className = "char-count";
  }
}

let composerSteps = [];
let pianoKeyListenerAttached = false;
let volumePreviewTimer = null;
let cachedMelodies = [];
let testMelodyResetTimer = null;

function resetTestMelodyButton() {
  clearTimeout(testMelodyResetTimer);
  testMelodyResetTimer = null;
  const btn = document.getElementById("btnTestMelody");
  if (btn) btn.textContent = "Test vybrane melodie";
}

function estimateMelodyDurationMs(melodyId) {
  const m = cachedMelodies.find((x) => Number(x.id) === Number(melodyId));
  if (!m || !m.pattern) return 0;
  let total = 0;
  String(m.pattern).split(",").forEach((part) => {
    const p = String(part || "").trim();
    const mm = p.match(/^(\d+):(\d+)$/);
    if (!mm) return;
    const dur = parseInt(mm[2], 10);
    if (Number.isFinite(dur) && dur > 0) total += dur;
  });
  return total;
}

function presetAlarmTimeToNow() {
  const timeInput = document.getElementById("alarmTime");
  const idInput = document.getElementById("alarmId");
  if (!timeInput) return;
  if (idInput && idInput.value) return; // pri editaci neprepisuj existujici cas

  const now = new Date();
  const hh = String(now.getHours()).padStart(2, "0");
  const mm = String(now.getMinutes()).padStart(2, "0");
  timeInput.value = `${hh}:${mm}`;
}

const NOTE_FREQ = {
  "C4": 262,
  "C#4": 277,
  "D4": 294,
  "D#4": 311,
  "E4": 330,
  "F4": 349,
  "F#4": 370,
  "G4": 392,
  "G#4": 415,
  "A4": 440,
  "A#4": 466,
  "B4": 494,
  "C5": 523,
};

const KEY_TO_NOTE = {
  a: "C4",
  w: "C#4",
  s: "D4",
  e: "D#4",
  d: "E4",
  f: "F4",
  t: "F#4",
  g: "G4",
  y: "G#4",
  h: "A4",
  u: "A#4",
  j: "B4",
  k: "C5",
};

function renderComposer() {
  const patternInput = document.getElementById("melodyPattern");
  const preview = document.getElementById("composerPreview");
  const pattern = composerSteps.join(",");
  if (patternInput) patternInput.value = pattern;
  if (preview) preview.textContent = pattern || "(zadna nota)";
}

function composerSyncFromInput() {
  const patternInput = document.getElementById("melodyPattern");
  const raw = (patternInput && patternInput.value) ? patternInput.value.trim() : "";
  composerSteps = [];
  if (!raw) {
    renderComposer();
    return;
  }
  raw.split(",").forEach((part) => {
    const p = part.trim();
    if (!/^\d+:\d+$/.test(p)) return;
    composerSteps.push(p);
  });
  renderComposer();
}

function pianoPlayAndAppend(noteName) {
  const freq = NOTE_FREQ[noteName];
  if (!freq) return;
  const d = parseInt((document.getElementById("composerDur").value || "0"), 10);
  const dur = Math.max(20, Math.min(5000, Number.isFinite(d) ? d : 250));
  composerSteps.push(`${freq}:${dur}`);
  renderComposer();
  apiPostJSON("/melody/test_pattern", { pattern: `${freq}:${dur}` }).catch((err) => {
    console.warn("piano test fail:", err);
  });
}

function pianoFlashButtonByNote(noteName) {
  const btn = document.querySelector(`.piano-key[data-note="${noteName}"]`);
  if (!btn) return;
  btn.classList.add("active");
  setTimeout(() => btn.classList.remove("active"), 120);
}

function isTypingFieldActive() {
  const el = document.activeElement;
  if (!el) return false;
  const tag = (el.tagName || "").toLowerCase();
  return tag === "input" || tag === "textarea" || el.isContentEditable;
}

function bindPiano() {
  const board = document.getElementById("pianoBoard");
  if (board) {
    board.querySelectorAll(".piano-key").forEach((btn) => {
      btn.addEventListener("click", () => {
        const note = btn.getAttribute("data-note");
        pianoFlashButtonByNote(note);
        pianoPlayAndAppend(note);
      });
    });
  }

  if (!pianoKeyListenerAttached) {
    document.addEventListener("keydown", (e) => {
      if (e.repeat) return;
      if (isTypingFieldActive()) return;
      const note = KEY_TO_NOTE[String(e.key || "").toLowerCase()];
      if (!note) return;
      e.preventDefault();
      pianoFlashButtonByNote(note);
      pianoPlayAndAppend(note);
    });
    pianoKeyListenerAttached = true;
  }
}

async function refreshMelodies() {
  const data = await apiGetJSON("/melody/list");
  const list = document.getElementById("melodyList");
  const sel = document.getElementById("alarmMelodyId");
  cachedMelodies = Array.isArray(data.melodies) ? data.melodies : [];

  if (list) list.textContent = JSON.stringify(data, null, 2);
  if (sel) {
    sel.innerHTML = "";
    cachedMelodies.forEach((m) => {
      const o = document.createElement("option");
      o.value = String(m.id);
      const bpm = Number.isFinite(Number(m.bpm)) ? Number(m.bpm) : 120;
      o.textContent = `${m.id}: ${m.name} (${bpm} BPM)`;
      sel.appendChild(o);
    });
    resetTestMelodyButton();
  }
}

function dayMaskToText(mask) {
  const map = [
    { bit: 2, label: "Po" },
    { bit: 4, label: "Ut" },
    { bit: 8, label: "St" },
    { bit: 16, label: "Ct" },
    { bit: 32, label: "Pa" },
    { bit: 64, label: "So" },
    { bit: 1, label: "Ne" },
  ];
  const out = [];
  for (const d of map) {
    if (mask & d.bit) out.push(d.label);
  }
  return out.length ? out.join(", ") : "bez dnu";
}

function melodyNameById(id) {
  const m = cachedMelodies.find((x) => Number(x.id) === Number(id));
  return m ? `${m.id}: ${m.name}` : `id ${id}`;
}

async function refreshAlarms() {
  const data = await apiGetJSON("/alarm/list");
  const list = document.getElementById("alarmList");
  if (!list) return;

  const alarms = Array.isArray(data.alarms) ? data.alarms.slice() : [];
  alarms.sort((a, b) => ((a.hh * 60 + a.mm) - (b.hh * 60 + b.mm)));

  if (!alarms.length) {
    list.innerHTML = '<div class="alarm-item"><div class="alarm-item-title">Zatim zadny budik</div></div>';
    return;
  }

  list.innerHTML = alarms.map((a) => `
    <div class="alarm-item">
      <div class="alarm-item-title">${String(a.hh).padStart(2, "0")}:${String(a.mm).padStart(2, "0")} ${a.enabled ? "ON" : "OFF"}</div>
      <div class="alarm-item-meta">Nazev: ${a.label && a.label.trim() ? a.label : "-"}</div>
      <div class="alarm-item-meta">Dny: ${dayMaskToText(a.repeat_mask)}</div>
      <div class="alarm-item-meta">Melodie: ${melodyNameById(a.melody_id)}</div>
      <div class="alarm-item-meta">Nabeh 20s: ${a.ramp_20s ? "ANO" : "NE"}</div>
      <div class="alarm-item-actions">
        <label><input type="checkbox" ${a.enabled ? "checked" : ""} onchange="toggleAlarmEnabled(${a.id}, this.checked)"> aktivni</label>
        <label><input type="checkbox" ${a.ramp_20s ? "checked" : ""} onchange="toggleAlarmRamp20s(${a.id}, this.checked)"> nabeh 20s</label>
        <button type="button" onclick="editAlarm(${a.id})">Upravit</button>
        <button type="button" onclick="deleteAlarm(${a.id})">Smazat</button>
      </div>
    </div>
  `).join("");
}

async function refreshAlarmVolume() {
  const data = await apiGetJSON("/alarm/volume");
  const slider = document.getElementById("alarmVolume");
  const label = document.getElementById("alarmVolumeLabel");
  const v = (data && Number.isFinite(data.volume_pct)) ? Math.max(0, Math.min(100, data.volume_pct)) : 50;
  if (slider) slider.value = String(v);
  if (label) label.textContent = `${v}%`;
}

window.initAlarmPage = async function () {
  try {
    setEveryday();
    presetAlarmTimeToNow();
    const labelInput = document.getElementById("alarmLabel");
    if (labelInput && !labelInput.dataset._countBound) {
      labelInput.addEventListener("input", () => {
        const fixed = normalizeAlarmLabel(labelInput.value);
        if (fixed !== labelInput.value) labelInput.value = fixed;
        updateAlarmLabelCount();
      });
      labelInput.dataset._countBound = "1";
    }
    updateAlarmLabelCount();
    // Nacti znovu melodie z SPIFFS do RAM bez restartu ESP.
    await apiPostJSON("/melody/reload", {});
    await refreshAlarmVolume();
    await refreshMelodies();
    await refreshAlarms();
    const sel = document.getElementById("alarmMelodyId");
    if (sel && !sel.dataset._testResetBound) {
      sel.addEventListener("change", resetTestMelodyButton);
      sel.dataset._testResetBound = "1";
    }
  } catch (e) {
    console.warn("alarm init failed:", e);
    showMsg("alarmMsg", "chyba nacteni");
  }
};

window.saveAlarm = async function () {
  const idVal = document.getElementById("alarmId").value.trim();
  const enabled = !!document.getElementById("alarmEnabled").checked;
  const ramp20s = !!document.getElementById("alarmRamp20s").checked;
  const timeVal = document.getElementById("alarmTime").value || "07:00";
  const labelInput = document.getElementById("alarmLabel");
  const label = normalizeAlarmLabel(labelInput ? labelInput.value : "");
  if (labelInput) {
    labelInput.value = label;
    updateAlarmLabelCount();
  }
  const melodyId = parseInt(document.getElementById("alarmMelodyId").value || "1", 10);
  const repeatMask = getRepeatMaskFromUi();

  const parts = timeVal.split(":");
  const hh = parseInt(parts[0] || "0", 10);
  const mm = parseInt(parts[1] || "0", 10);

  const body = { enabled, hh, mm, repeat_mask: repeatMask, melody_id: melodyId, ramp_20s: ramp20s, label };
  if (idVal) body.id = parseInt(idVal, 10);

  try {
    await apiPostJSON("/alarm/upsert", body);

    // Po prvnim ulozeni noveho budiku dopln ID do formulare, aby dalsi "Ulozit budik" delalo update.
    if (!idVal) {
      const listData = await apiGetJSON("/alarm/list");
      const alarms = Array.isArray(listData.alarms) ? listData.alarms : [];
      const candidates = alarms.filter((a) =>
        !!a &&
        Number(a.hh) === hh &&
        Number(a.mm) === mm &&
        Number(a.repeat_mask) === repeatMask &&
        Number(a.melody_id) === melodyId &&
        !!a.enabled === enabled &&
        !!a.ramp_20s === ramp20s &&
        normalizeAlarmLabel(a.label) === label
      );
      if (candidates.length) {
        const picked = candidates.reduce((acc, cur) => (Number(cur.id) > Number(acc.id) ? cur : acc));
        document.getElementById("alarmId").value = String(picked.id);
      }
    }

    showMsg("alarmMsg", "ulozeno");
    await refreshAlarms();
  } catch (e) {
    console.warn("save alarm fail:", e);
    showMsg("alarmMsg", "chyba ulozeni", 2500);
  }
};

window.newAlarmForm = async function () {
  // Klon aktualniho nastaveni: ponech cas/dny/melodii/volby, jen zrus ID a hned uloz jako novy budik.
  document.getElementById("alarmId").value = "";
  await saveAlarm();
};

window.editAlarm = async function (id) {
  const data = await apiGetJSON("/alarm/list");
  const alarms = Array.isArray(data.alarms) ? data.alarms : [];
  const a = alarms.find((x) => Number(x.id) === Number(id));
  if (!a) return;

  document.getElementById("alarmId").value = String(a.id);
  document.getElementById("alarmEnabled").checked = !!a.enabled;
  document.getElementById("alarmRamp20s").checked = !!a.ramp_20s;
  document.getElementById("alarmTime").value = `${String(a.hh).padStart(2, "0")}:${String(a.mm).padStart(2, "0")}`;
  document.getElementById("alarmLabel").value = normalizeAlarmLabel(a.label);
  document.getElementById("alarmMelodyId").value = String(a.melody_id);
  setRepeatMask(Number(a.repeat_mask) || 0);
  updateAlarmLabelCount();
  showMsg("alarmMsg", `uprava budiku ${a.id}`);
};

window.deleteAlarm = async function (id) {
  if (!confirm(`Smazat budik ${id}?`)) return;
  try {
    await apiDelete(`/alarm/delete?id=${encodeURIComponent(String(id))}`);
    showMsg("alarmMsg", "smazano");
    await refreshAlarms();
  } catch (e) {
    console.warn("delete alarm fail:", e);
    showMsg("alarmMsg", "chyba mazani", 2500);
  }
};

window.toggleAlarmEnabled = async function (id, enabled) {
  try {
    const data = await apiGetJSON("/alarm/list");
    const alarms = Array.isArray(data.alarms) ? data.alarms : [];
    const a = alarms.find((x) => Number(x.id) === Number(id));
    if (!a) return;

    const body = {
      id: a.id,
      enabled: !!enabled,
      hh: Number(a.hh) || 0,
      mm: Number(a.mm) || 0,
      repeat_mask: Number(a.repeat_mask) || 0,
      melody_id: Number(a.melody_id) || 1,
      ramp_20s: !!a.ramp_20s,
      label: normalizeAlarmLabel(a.label),
    };
    await apiPostJSON("/alarm/upsert", body);
    await refreshAlarms();
  } catch (e) {
    console.warn("toggle alarm fail:", e);
    showMsg("alarmMsg", "chyba prepnuti", 2500);
  }
};

window.toggleAlarmRamp20s = async function (id, ramp20s) {
  try {
    const data = await apiGetJSON("/alarm/list");
    const alarms = Array.isArray(data.alarms) ? data.alarms : [];
    const a = alarms.find((x) => Number(x.id) === Number(id));
    if (!a) return;

    const body = {
      id: a.id,
      enabled: !!a.enabled,
      hh: Number(a.hh) || 0,
      mm: Number(a.mm) || 0,
      repeat_mask: Number(a.repeat_mask) || 0,
      melody_id: Number(a.melody_id) || 1,
      ramp_20s: !!ramp20s,
      label: normalizeAlarmLabel(a.label),
    };
    await apiPostJSON("/alarm/upsert", body);
    await refreshAlarms();
  } catch (e) {
    console.warn("toggle alarm ramp fail:", e);
    showMsg("alarmMsg", "chyba prepnuti nabehu", 2500);
  }
};

window.saveMelody = async function () {
  const idVal = document.getElementById("melodyId").value.trim();
  const name = (document.getElementById("melodyName").value || "").trim();
  const pattern = (document.getElementById("melodyPattern").value || "").trim();
  if (!name || !pattern) {
    showMsg("melodyMsg", "zadej name + pattern", 2500);
    return;
  }

  const body = { name, pattern };
  if (idVal) body.id = parseInt(idVal, 10);

  try {
    await apiPostJSON("/melody/upsert", body);
    showMsg("melodyMsg", "ulozeno");
    await refreshMelodies();
  } catch (e) {
    console.warn("save melody fail:", e);
    showMsg("melodyMsg", "chyba ulozeni", 2500);
  }
};

window.testSelectedMelody = async function () {
  const melodyId = parseInt(document.getElementById("alarmMelodyId").value || "1", 10);
  const btn = document.getElementById("btnTestMelody");
  const wasStopMode = !!(btn && btn.textContent && btn.textContent.indexOf("Stop") === 0);
  try {
    const res = await apiPostJSON("/melody/test", { melody_id: melodyId });
    if (res && res.started) {
      if (btn) btn.textContent = "Stop prehravani";
      clearTimeout(testMelodyResetTimer);
      const estimated = estimateMelodyDurationMs(melodyId);
      const wait = Math.max(500, estimated + 350);
      testMelodyResetTimer = setTimeout(() => {
        const curBtn = document.getElementById("btnTestMelody");
        if (curBtn) curBtn.textContent = "Test vybrane melodie";
        testMelodyResetTimer = null;
      }, wait);
    } else if (res && res.stopped) {
      resetTestMelodyButton();
    } else {
      // Fallback pro starsi odpovedi API bez started/stopped:
      // klik ve stop modu = vratit do test modu, jinak prepnout na stop.
      if (btn) btn.textContent = wasStopMode ? "Test vybrane melodie" : "Stop prehravani";
      if (wasStopMode) {
        resetTestMelodyButton();
      }
    }
  } catch (e) {
    console.warn("test melody fail:", e);
    resetTestMelodyButton();
    showMsg("alarmMsg", "test selhal", 2500);
  }
};

window.composerAddTone = function () {
  const f = parseInt((document.getElementById("composerFreq").value || "0"), 10);
  const d = parseInt((document.getElementById("composerDur").value || "0"), 10);
  const freq = Math.max(1, Math.min(5000, Number.isFinite(f) ? f : 1800));
  const dur = Math.max(20, Math.min(5000, Number.isFinite(d) ? d : 250));
  composerSteps.push(`${freq}:${dur}`);
  renderComposer();
};

window.composerAddPause = function () {
  const d = parseInt((document.getElementById("composerDur").value || "0"), 10);
  const dur = Math.max(20, Math.min(5000, Number.isFinite(d) ? d : 250));
  composerSteps.push(`0:${dur}`);
  renderComposer();
};

window.composerClear = function () {
  composerSteps = [];
  renderComposer();
};

window.testCurrentPattern = async function () {
  const pattern = (document.getElementById("melodyPattern").value || "").trim();
  if (!pattern) {
    showMsg("melodyMsg", "nejdriv zadej skladbu", 2500);
    return;
  }
  try {
    await apiPostJSON("/melody/test_pattern", { pattern });
    showMsg("melodyMsg", "prehrano");
  } catch (e) {
    console.warn("test pattern fail:", e);
    showMsg("melodyMsg", "test skladby selhal", 2500);
  }
};

window.onAlarmVolumeInput = function (value) {
  const label = document.getElementById("alarmVolumeLabel");
  const v = Math.max(0, Math.min(100, parseInt(value || "0", 10)));
  if (label) label.textContent = `${v}%`;

  clearTimeout(volumePreviewTimer);
  volumePreviewTimer = setTimeout(() => {
    apiPostJSON("/alarm/volume_preview", { volume_pct: v }).catch((e) => {
      console.warn("volume preview fail:", e);
    });
  }, 120);
};

window.saveAlarmVolume = async function () {
  const slider = document.getElementById("alarmVolume");
  const v = Math.max(0, Math.min(100, parseInt((slider && slider.value) || "50", 10)));
  try {
    await apiPostJSON("/alarm/volume", { volume_pct: v });
    showMsg("alarmMsg", `hlasitost ${v}% ulozena`, 2000);
  } catch (e) {
    console.warn("save volume fail:", e);
    showMsg("alarmMsg", "chyba ulozeni hlasitosti", 2500);
  }
};
