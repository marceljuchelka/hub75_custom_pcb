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

let composerSteps = [];
let pianoKeyListenerAttached = false;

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

  if (list) list.textContent = JSON.stringify(data, null, 2);
  if (sel) {
    sel.innerHTML = "";
    const arr = Array.isArray(data.melodies) ? data.melodies : [];
    arr.forEach((m) => {
      const o = document.createElement("option");
      o.value = String(m.id);
      o.textContent = `${m.id}: ${m.name}`;
      sel.appendChild(o);
    });
  }
}

async function refreshAlarms() {
  const data = await apiGetJSON("/alarm/list");
  const list = document.getElementById("alarmList");
  if (list) list.textContent = JSON.stringify(data, null, 2);
}

async function refreshAlarmVolume() {
  const data = await apiGetJSON("/alarm/volume");
  const slider = document.getElementById("alarmVolume");
  const label = document.getElementById("alarmVolumeLabel");
  const v = (data && Number.isFinite(data.volume_pct)) ? Math.max(0, Math.min(100, data.volume_pct)) : 10;
  if (slider) slider.value = String(v);
  if (label) label.textContent = `${v}%`;
}

window.initAlarmPage = async function () {
  try {
    setWorkdays();
    bindPiano();
    composerSyncFromInput();
    const patternInput = document.getElementById("melodyPattern");
    if (patternInput) {
      patternInput.addEventListener("change", composerSyncFromInput);
      patternInput.addEventListener("input", composerSyncFromInput);
    }
    await refreshAlarmVolume();
    await refreshMelodies();
    await refreshAlarms();
  } catch (e) {
    console.warn("alarm init failed:", e);
    showMsg("alarmMsg", "chyba nacteni");
  }
};

window.saveAlarm = async function () {
  const idVal = document.getElementById("alarmId").value.trim();
  const label = (document.getElementById("alarmLabel").value || "").trim();
  const enabled = !!document.getElementById("alarmEnabled").checked;
  const timeVal = document.getElementById("alarmTime").value || "07:00";
  const melodyId = parseInt(document.getElementById("alarmMelodyId").value || "1", 10);
  const repeatMask = getRepeatMaskFromUi();

  const parts = timeVal.split(":");
  const hh = parseInt(parts[0] || "0", 10);
  const mm = parseInt(parts[1] || "0", 10);

  const body = { enabled, hh, mm, repeat_mask: repeatMask, melody_id: melodyId, label };
  if (idVal) body.id = parseInt(idVal, 10);

  try {
    await apiPostJSON("/alarm/upsert", body);
    showMsg("alarmMsg", "ulozeno");
    await refreshAlarms();
  } catch (e) {
    console.warn("save alarm fail:", e);
    showMsg("alarmMsg", "chyba ulozeni", 2500);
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
  try {
    await apiPostJSON("/melody/test", { melody_id: melodyId });
    showMsg("melodyMsg", "test OK");
  } catch (e) {
    console.warn("test melody fail:", e);
    showMsg("melodyMsg", "test selhal", 2500);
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
  if (label) label.textContent = `${parseInt(value || "0", 10)}%`;
};

window.saveAlarmVolume = async function () {
  const slider = document.getElementById("alarmVolume");
  const v = Math.max(0, Math.min(100, parseInt((slider && slider.value) || "10", 10)));
  try {
    await apiPostJSON("/alarm/volume", { volume_pct: v });
    showMsg("melodyMsg", `hlasitost ${v}% ulozena`, 2000);
  } catch (e) {
    console.warn("save volume fail:", e);
    showMsg("melodyMsg", "chyba ulozeni hlasitosti", 2500);
  }
};
