let composerSteps = [];
let composerLength = "4";
let composerPlaying = false;
let composerToggleBusy = false;
let composerAutoStopTimer = null;
let composerVisualTimers = [];
let composerSelectedStepIndex = null;
let composerPlayingStepIndex = -1;
let composerStepPressTimer = null;
let composerLongPressTriggered = false;
let composerStepMenuEl = null;
let composerDragSourceIndex = null;
let composerDragOverIndex = null;
let composerKeyListenerAttached = false;
let composerCurrentEditId = null;
let composerLoadedSourceId = null;
let composerLoadedSourceName = "";
let composerMelodiesCache = [];
let composerReplaceArmed = false;

const COMPOSER_LENGTH_FACTOR = {
  "8": 0.5,
  "4": 1,
  "2": 2,
  "1": 4,
};

const COMPOSER_NOTES = [
  { note: "C4", freq: 262, key: "A", black: false },
  { note: "C#4", freq: 277, key: "W", black: true },
  { note: "D4", freq: 294, key: "S", black: false },
  { note: "D#4", freq: 311, key: "E", black: true },
  { note: "E4", freq: 330, key: "D", black: false },
  { note: "F4", freq: 349, key: "F", black: false },
  { note: "F#4", freq: 370, key: "T", black: true },
  { note: "G4", freq: 392, key: "G", black: false },
  { note: "G#4", freq: 415, key: "Y", black: true },
  { note: "A4", freq: 440, key: "H", black: false },
  { note: "A#4", freq: 466, key: "U", black: true },
  { note: "B4", freq: 494, key: "J", black: false },
  { note: "C5", freq: 523, key: "K", black: false },
  { note: "C#5", freq: 554, key: "2", black: true },
  { note: "D5", freq: 587, key: "Z", black: false },
  { note: "D#5", freq: 622, key: "3", black: true },
  { note: "E5", freq: 659, key: "X", black: false },
  { note: "F5", freq: 698, key: "C", black: false },
  { note: "F#5", freq: 740, key: "5", black: true },
  { note: "G5", freq: 784, key: "V", black: false },
  { note: "G#5", freq: 831, key: "6", black: true },
  { note: "A5", freq: 880, key: "B", black: false },
  { note: "A#5", freq: 932, key: "7", black: true },
  { note: "B5", freq: 988, key: "N", black: false },
  { note: "C6", freq: 1047, key: "M", black: false },
  { note: "D6", freq: 1175, key: ",", black: false },
];

const COMPOSER_KEY_MAP = COMPOSER_NOTES.reduce((acc, n) => {
  acc[String(n.key).toLowerCase()] = n;
  return acc;
}, {});
const COMPOSER_MAX_FREQ = 5000;
const COMPOSER_PATTERN_MAX = 1024;
const COMPOSER_NOTE_COLORS = {
  "C": "#58f7a5",
  "C#": "#33d38e",
  "D": "#52e7ff",
  "D#": "#39bdd6",
  "E": "#6ea8ff",
  "F": "#8d90ff",
  "F#": "#aa78ff",
  "G": "#d06bff",
  "G#": "#ff72cc",
  "A": "#ff7f9d",
  "A#": "#ff9a66",
  "B": "#ffc35d",
};

function composerShowMsg(text, timeoutMs = 1800) {
  const el = document.getElementById("composerMsg");
  if (!el) return;
  el.textContent = text;
  if (timeoutMs > 0) setTimeout(() => { el.textContent = ""; }, timeoutMs);
}

function composerIsTypingFieldActive() {
  const el = document.activeElement;
  if (!el) return false;
  const tag = (el.tagName || "").toLowerCase();
  return tag === "input" || tag === "textarea" || el.isContentEditable;
}

function composerGetBpm() {
  const slider = document.getElementById("composerBpm");
  const bpm = parseInt((slider && slider.value) || "180", 10);
  return Math.max(60, Math.min(600, Number.isFinite(bpm) ? bpm : 180));
}

function composerGetDurationMs(lenKey, bpm) {
  const q = 60000 / bpm;
  const f = COMPOSER_LENGTH_FACTOR[lenKey] || 1;
  const d = Math.round(q * f);
  return Math.max(10, d);
}

function composerNoteNameByFreq(freq) {
  const n = COMPOSER_NOTES.find((x) => x.freq === freq);
  return n ? n.note : `${freq}Hz`;
}

function composerDisplayNoteName(noteName) {
  const m = String(noteName || "").match(/^([A-G])(#?)(\d)$/);
  if (!m) return String(noteName || "");
  const base = m[1];
  const sharp = m[2] === "#";
  const oct = m[3];

  // CZ notace: B natural = H, Bb = B.
  if (base === "B" && !sharp) return `H${oct}`;
  if (base === "A" && sharp) return `B${oct}`;
  return `${base}${sharp ? "#" : ""}${oct}`;
}

function composerNoteToken(noteName) {
  const m = String(noteName || "").match(/^([A-G])(#?)(\d)$/);
  if (!m) return null;
  return `${m[1]}${m[2] || ""}`;
}

function composerColorForNoteName(noteName) {
  const t = composerNoteToken(noteName);
  if (!t) return "#00ff88";
  return COMPOSER_NOTE_COLORS[t] || "#00ff88";
}

function composerBestLenByDur(dur, bpm) {
  const target = Math.max(1, Number(dur) || 0);
  const q = 60000 / bpm;
  let best = "4";
  let bestDiff = Infinity;
  for (const k of Object.keys(COMPOSER_LENGTH_FACTOR)) {
    const v = Math.round(q * COMPOSER_LENGTH_FACTOR[k]);
    const diff = Math.abs(v - target);
    if (diff < bestDiff) {
      bestDiff = diff;
      best = k;
    }
  }
  return best;
}

function composerTransposeFreqUpOctave(freq) {
  if (!Number.isFinite(freq) || freq <= 0) return 0;
  const idx = COMPOSER_NOTES.findIndex((n) => n.freq === freq);
  if (idx >= 0) {
    const target = idx + 12;
    if (target < COMPOSER_NOTES.length) return COMPOSER_NOTES[target].freq;
  }
  const doubled = Math.round(freq * 2);
  return Math.min(COMPOSER_MAX_FREQ, doubled);
}

function composerRenderLengthButtons() {
  ["8", "4", "2", "1"].forEach((k) => {
    const btn = document.getElementById(`btnLen${k}`);
    if (!btn) return;
    btn.classList.toggle("active", composerLength === k);
  });
}

function composerRenderPreview() {
  const preview = document.getElementById("composerPreview");
  if (!preview) return;
  if (!composerSteps.length) {
    preview.textContent = "(zadna nota)";
    return;
  }

  preview.ondragover = (e) => {
    e.preventDefault();
    try { e.dataTransfer.dropEffect = "move"; } catch (_) {}
  };
  preview.ondrop = (e) => {
    e.preventDefault();
    if (composerDragSourceIndex == null) return;
    composerDropAtIndex(composerSteps.length - 1);
  };

  if (composerSelectedStepIndex != null && composerSelectedStepIndex >= composerSteps.length) {
    composerSelectedStepIndex = null;
  }

  preview.innerHTML = "";
  composerSteps.forEach((s, idx) => {
    const len = `1/${s.len}`;
    const noteName = composerNoteNameByFreq(s.freq);
    const text = (s.freq === 0) ? `REST(${len})` : `${composerDisplayNoteName(noteName)}(${len})`;
    const span = document.createElement("span");
    span.className = "composer-step";
    if (s.freq === 0) {
      span.classList.add("rest");
    } else {
      span.classList.add("note-colored-step");
      span.style.setProperty("--note-color", composerColorForNoteName(noteName));
    }
    span.setAttribute("data-step-idx", String(idx));
    span.setAttribute("draggable", "true");
    if (composerSelectedStepIndex === idx) span.classList.add("selected");
    if (composerPlayingStepIndex === idx) span.classList.add("playing");
    span.textContent = text;
    span.title = "Klikni pro edit, dvojklik pro smazani";
    span.addEventListener("click", async () => {
      if (composerLongPressTriggered) {
        composerLongPressTriggered = false;
        return;
      }
      composerSelectedStepIndex = idx;
      composerReplaceArmed = false;
      composerRenderPreview();
      composerShowMsg(`edituji krok ${idx + 1}`, 1200);
      await composerPreviewStep(s);
    });
    span.addEventListener("dblclick", () => {
      composerSteps.splice(idx, 1);
      composerSelectedStepIndex = null;
      composerRenderPreview();
    });
    span.addEventListener("contextmenu", (e) => {
      e.preventDefault();
      composerOpenStepMenu(idx, e.clientX, e.clientY);
    });
    span.addEventListener("mousedown", (e) => {
      if (e.button !== 0) return;
      composerStartStepLongPress(idx, e.clientX, e.clientY);
    });
    span.addEventListener("touchstart", (e) => {
      const t = e.touches && e.touches[0];
      if (!t) return;
      composerStartStepLongPress(idx, t.clientX, t.clientY);
    }, { passive: true });
    span.addEventListener("mouseup", composerCancelStepLongPress);
    span.addEventListener("mouseleave", composerCancelStepLongPress);
    span.addEventListener("touchend", composerCancelStepLongPress);
    span.addEventListener("touchcancel", composerCancelStepLongPress);
    span.addEventListener("dragstart", (e) => {
      composerCancelStepLongPress();
      composerDragSourceIndex = idx;
      composerDragOverIndex = idx;
      span.classList.add("dragging");
      try {
        e.dataTransfer.effectAllowed = "move";
        e.dataTransfer.setData("text/plain", String(idx));
      } catch (_) {}
    });
    span.addEventListener("dragover", (e) => {
      e.preventDefault();
      if (composerDragSourceIndex == null) return;
      composerDragOverIndex = idx;
      document.querySelectorAll(".composer-step.drop-target").forEach((el) => el.classList.remove("drop-target"));
      span.classList.add("drop-target");
      try { e.dataTransfer.dropEffect = "move"; } catch (_) {}
    });
    span.addEventListener("dragleave", () => {
      span.classList.remove("drop-target");
    });
    span.addEventListener("drop", (e) => {
      e.preventDefault();
      composerDropAtIndex(idx);
    });
    span.addEventListener("dragend", () => {
      composerDragSourceIndex = null;
      composerDragOverIndex = null;
      document.querySelectorAll(".composer-step.dragging").forEach((el) => el.classList.remove("dragging"));
      document.querySelectorAll(".composer-step.drop-target").forEach((el) => el.classList.remove("drop-target"));
      composerRenderPreview();
    });
    preview.appendChild(span);
  });
}

function composerDropAtIndex(targetIdx) {
  if (composerDragSourceIndex == null) return;
  const from = composerDragSourceIndex;
  const to = targetIdx;
  if (from < 0 || from >= composerSteps.length || to < 0 || to >= composerSteps.length) {
    composerDragSourceIndex = null;
    composerDragOverIndex = null;
    composerRenderPreview();
    return;
  }
  if (from !== to) {
    const item = composerSteps[from];
    composerSteps.splice(from, 1);
    const insertAt = (from < to) ? (to - 1) : to;
    composerSteps.splice(insertAt, 0, item);
    composerSelectedStepIndex = insertAt;
  } else {
    composerSelectedStepIndex = from;
  }
  composerDragSourceIndex = null;
  composerDragOverIndex = null;
  document.querySelectorAll(".composer-step.dragging").forEach((el) => el.classList.remove("dragging"));
  document.querySelectorAll(".composer-step.drop-target").forEach((el) => el.classList.remove("drop-target"));
  composerRenderPreview();
}

function composerBuildPattern() {
  const bpm = composerGetBpm();
  return composerSteps.map((s) => `${s.freq}:${composerGetDurationMs(s.len, bpm)}`).join(",");
}

function composerGetPlayStartIndex() {
  if (composerSelectedStepIndex != null &&
      composerSelectedStepIndex >= 0 &&
      composerSelectedStepIndex < composerSteps.length) {
    return composerSelectedStepIndex;
  }
  return 0;
}

function composerBuildPatternFrom(startIdx) {
  const bpm = composerGetBpm();
  return composerSteps.slice(startIdx).map((s) => `${s.freq}:${composerGetDurationMs(s.len, bpm)}`).join(",");
}

function composerPatternDurationMs(startIdx = 0) {
  const bpm = composerGetBpm();
  let total = 0;
  composerSteps.slice(startIdx).forEach((s) => {
    total += composerGetDurationMs(s.len, bpm);
  });
  return total;
}

function composerScheduleAutoStop(startIdx = 0) {
  clearTimeout(composerAutoStopTimer);
  const total = composerPatternDurationMs(startIdx);
  if (total <= 0) return;
  // Mala rezerva na zpracovani requestu a prepnuti tonu.
  const wait = total + 250;
  composerAutoStopTimer = setTimeout(() => {
    composerPlaying = false;
    composerClearPlaybackVisuals();
    composerUpdatePlayButton();
  }, wait);
}

function composerClearPlaybackVisuals() {
  composerVisualTimers.forEach((t) => clearTimeout(t));
  composerVisualTimers = [];
  composerPlayingStepIndex = -1;
  document.querySelectorAll(".piano-key.playing").forEach((el) => el.classList.remove("playing"));
  composerRenderPreview();
}

function composerSetPlayingStepIndex(idx) {
  composerPlayingStepIndex = idx;
  document.querySelectorAll(".piano-key.playing").forEach((el) => el.classList.remove("playing"));
  if (idx >= 0 && idx < composerSteps.length) {
    const s = composerSteps[idx];
    if (s.freq > 0) {
      const key = document.querySelector(`.piano-key[data-freq="${s.freq}"]`);
      if (key) key.classList.add("playing");
    }
  }
  composerRenderPreview();
}

function composerEnsureStepMenu() {
  if (composerStepMenuEl) return composerStepMenuEl;
  const el = document.createElement("div");
  el.id = "composerStepMenu";
  el.className = "composer-step-menu";
  el.innerHTML = [
    '<button type="button" data-act="edit">Upravit ton</button>',
    '<button type="button" data-act="len-8">Delka 1/8</button>',
    '<button type="button" data-act="len-4">Delka 1/4</button>',
    '<button type="button" data-act="len-2">Delka 1/2</button>',
    '<button type="button" data-act="len-1">Delka 1/1</button>',
    '<button type="button" data-act="ins-before">Insert pred</button>',
    '<button type="button" data-act="dup">Duplikovat</button>',
    '<button type="button" data-act="del">Smazat</button>',
  ].join("");
  el.addEventListener("click", (e) => {
    const btn = e.target.closest("button[data-act]");
    if (!btn) return;
    const act = btn.getAttribute("data-act");
    const idx = parseInt(el.getAttribute("data-step-idx") || "-1", 10);
    if (idx < 0 || idx >= composerSteps.length) {
      composerCloseStepMenu();
      return;
    }
    if (act === "edit") {
      composerSelectedStepIndex = idx;
      composerReplaceArmed = true;
      composerRenderPreview();
      composerShowMsg(`uprava kroku ${idx + 1}: dalsi nota prepise vybrany krok`, 2200);
    } else if (act === "len-8" || act === "len-4" || act === "len-2" || act === "len-1") {
      const len = act.replace("len-", "");
      composerSteps[idx].len = len;
      composerSelectedStepIndex = idx;
      composerRenderPreview();
      composerShowMsg(`delka nastavena na 1/${len}`, 1000);
    } else if (act === "ins-before") {
      composerSteps.splice(idx, 0, { freq: 0, len: composerLength });
      composerSelectedStepIndex = idx;
      composerRenderPreview();
      composerShowMsg("vlozen krok pred", 1200);
    } else if (act === "dup") {
      const s = composerSteps[idx];
      composerSteps.splice(idx + 1, 0, { freq: s.freq, len: s.len });
      composerSelectedStepIndex = idx + 1;
      composerRenderPreview();
    } else if (act === "del") {
      composerSteps.splice(idx, 1);
      composerSelectedStepIndex = null;
      composerRenderPreview();
    }
    composerCloseStepMenu();
  });
  document.body.appendChild(el);
  composerStepMenuEl = el;
  return el;
}

function composerOpenStepMenu(stepIdx, x, y) {
  const el = composerEnsureStepMenu();
  el.setAttribute("data-step-idx", String(stepIdx));
  el.style.display = "flex";
  el.style.left = "8px";
  el.style.top = "8px";
  const vw = window.innerWidth || 0;
  const vh = window.innerHeight || 0;
  const menuW = el.offsetWidth || 190;
  const menuH = el.offsetHeight || 300;
  const maxX = Math.max(8, vw - menuW - 8);
  const maxY = Math.max(8, vh - menuH - 8);
  el.style.left = `${Math.min(maxX, Math.max(8, x))}px`;
  el.style.top = `${Math.min(maxY, Math.max(8, y))}px`;
}

function composerCloseStepMenu() {
  if (!composerStepMenuEl) return;
  composerStepMenuEl.style.display = "none";
  composerStepMenuEl.removeAttribute("data-step-idx");
}

function composerStartStepLongPress(stepIdx, x, y) {
  composerCancelStepLongPress();
  composerLongPressTriggered = false;
  composerStepPressTimer = setTimeout(() => {
    composerLongPressTriggered = true;
    composerOpenStepMenu(stepIdx, x, y);
  }, 450);
}

function composerCancelStepLongPress() {
  if (composerStepPressTimer) {
    clearTimeout(composerStepPressTimer);
    composerStepPressTimer = null;
  }
}

function composerScheduleVisualPlayback(startIdx = 0) {
  composerClearPlaybackVisuals();
  const bpm = composerGetBpm();
  let offset = 0;
  composerSteps.slice(startIdx).forEach((s, localIdx) => {
    const idx = startIdx + localIdx;
    const delay = offset;
    const dur = composerGetDurationMs(s.len, bpm);
    composerVisualTimers.push(setTimeout(() => composerSetPlayingStepIndex(idx), delay));
    offset += dur;
  });
  composerVisualTimers.push(setTimeout(() => composerSetPlayingStepIndex(-1), offset + 40));
}

async function composerPostJson(path, obj) {
  const res = await fetch(api(path), {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(obj),
  });
  if (!res.ok) {
    const t = await res.text();
    throw new Error(`HTTP ${res.status}${t ? " - " + t : ""}`);
  }
  const t = await res.text();
  try { return JSON.parse(t); } catch { return {}; }
}

function composerUpdatePlayButton() {
  const btn = document.getElementById("btnPlayComposer");
  if (!btn) return;
  btn.textContent = composerPlaying ? "Stop prehravani" : "Prehrat cele";
}

function composerFlashPianoButton(noteName) {
  const el = document.querySelector(`.piano-key[data-note="${noteName}"]`);
  if (!el) return;
  el.classList.add("active");
  setTimeout(() => el.classList.remove("active"), 120);
}

function composerPulsePianoByFreq(freq) {
  if (!freq || freq <= 0) return;
  const el = document.querySelector(`.piano-key[data-freq="${freq}"]`);
  if (!el) return;
  el.classList.remove("attention");
  void el.offsetWidth;
  el.classList.add("attention");
  setTimeout(() => el.classList.remove("attention"), 420);
}

function composerPulseStepByIndex(idx) {
  const el = document.querySelector(`.composer-step[data-step-idx="${idx}"]`);
  if (!el) return;
  el.classList.remove("attention");
  void el.offsetWidth;
  el.classList.add("attention");
  setTimeout(() => el.classList.remove("attention"), 420);
}

function composerUpsertStep(step) {
  if (composerReplaceArmed &&
      composerSelectedStepIndex != null &&
      composerSelectedStepIndex >= 0 &&
      composerSelectedStepIndex < composerSteps.length) {
    composerSteps[composerSelectedStepIndex] = step;
    composerReplaceArmed = false;
    return;
  } else {
    composerSteps.push(step);
    composerSelectedStepIndex = composerSteps.length - 1;
    composerReplaceArmed = false;
  }
}

async function composerPreviewStep(step) {
  const bpm = composerGetBpm();
  const pattern = `${step.freq}:${composerGetDurationMs(step.len, bpm)}`;
  try {
    await composerPostJson("/melody/test_pattern", { pattern });
  } catch (e) {
    console.warn("composer preview failed:", e);
  }
}

function composerRenderPiano() {
  const board = document.getElementById("composerPiano");
  if (!board) return;
  board.innerHTML = "";

  const makeKeyButton = (n) => {
    const btn = document.createElement("button");
    btn.type = "button";
    btn.className = `piano-key ${n.black ? "black" : "white"}`;
    btn.setAttribute("data-note", n.note);
    btn.setAttribute("data-freq", String(n.freq));
    btn.classList.add("note-colored-key");
    btn.style.setProperty("--note-color", composerColorForNoteName(n.note));
    btn.innerHTML = `${composerDisplayNoteName(n.note)}<br><small>${n.key}</small>`;
    btn.addEventListener("click", async () => {
      const step = { freq: n.freq, len: composerLength };
      composerUpsertStep(step);
      composerRenderPreview();
      composerFlashPianoButton(n.note);
      await composerPreviewStep(step);
    });
    return btn;
  };

  const addRow = (label, notes) => {
    const wrap = document.createElement("div");
    wrap.className = "piano-row-wrap";
    const lbl = document.createElement("div");
    lbl.className = "piano-row-label";
    lbl.textContent = label;
    const row = document.createElement("div");
    row.className = "piano-row";
    notes.forEach((n) => row.appendChild(makeKeyButton(n)));
    wrap.appendChild(lbl);
    wrap.appendChild(row);
    board.appendChild(wrap);
  };

  addRow("Oktava 4", COMPOSER_NOTES.slice(0, 12));
  addRow("Oktava 5", COMPOSER_NOTES.slice(12, 24));
  addRow("Vyssi", COMPOSER_NOTES.slice(24));
}

function composerBindKeyboard() {
  if (composerKeyListenerAttached) return;
  document.addEventListener("keydown", async (e) => {
    if (e.repeat) return;
    if (composerIsTypingFieldActive()) return;
    const key = String(e.key || "").toLowerCase();
    if (e.key === "ArrowLeft" || e.key === "ArrowRight") {
      if (!composerSteps.length) return;
      e.preventDefault();
      composerReplaceArmed = false;
      if (composerSelectedStepIndex == null) {
        composerSelectedStepIndex = (e.key === "ArrowRight") ? 0 : (composerSteps.length - 1);
      } else if (e.key === "ArrowLeft") {
        composerSelectedStepIndex = Math.max(0, composerSelectedStepIndex - 1);
      } else {
        composerSelectedStepIndex = Math.min(composerSteps.length - 1, composerSelectedStepIndex + 1);
      }
      composerRenderPreview();
      const step = composerSteps[composerSelectedStepIndex];
      if (step && step.freq > 0) await composerPreviewStep(step);
      return;
    }
    if (key === " " || e.code === "Space") {
      e.preventDefault();
      await composerTogglePlay();
      return;
    }
    if (key === "p" || e.code === "KeyP") {
      e.preventDefault();
      const step = { freq: 0, len: composerLength };
      composerUpsertStep(step);
      composerRenderPreview();
      return;
    }
    const n = COMPOSER_KEY_MAP[key];
    if (!n) return;
    e.preventDefault();
    const step = { freq: n.freq, len: composerLength };
    composerUpsertStep(step);
    composerRenderPreview();
    composerFlashPianoButton(n.note);
    await composerPreviewStep(step);
  });
  composerKeyListenerAttached = true;
}

function composerFillMelodySelect() {
  const sel = document.getElementById("composerMelodySelect");
  if (!sel) return;
  sel.innerHTML = "";
  composerMelodiesCache.forEach((m) => {
    const bpm = Number.isFinite(Number(m.bpm)) ? Number(m.bpm) : 180;
    const o = document.createElement("option");
    o.value = String(m.id);
    o.textContent = `${m.id}: ${m.name} (${bpm} BPM)`;
    sel.appendChild(o);
  });
}

window.composerOnBpmInput = function (value) {
  const el = document.getElementById("composerBpmLabel");
  const bpm = Math.max(60, Math.min(600, parseInt(value || "180", 10)));
  if (el) el.textContent = `${bpm} BPM`;
};

window.composerSetLength = function (len) {
  composerLength = String(len);
  composerRenderLengthButtons();
};

window.composerAddRest = async function () {
  const step = { freq: 0, len: composerLength };
  composerUpsertStep(step);
  composerRenderPreview();
};

window.composerUndo = function () {
  if (!composerSteps.length) return;
  composerSteps.pop();
  composerReplaceArmed = false;
  if (composerSelectedStepIndex != null && composerSelectedStepIndex >= composerSteps.length) {
    composerSelectedStepIndex = null;
  }
  composerRenderPreview();
};

window.composerClear = function () {
  composerClearPlaybackVisuals();
  clearTimeout(composerAutoStopTimer);
  composerSteps = [];
  composerCurrentEditId = null;
  composerSelectedStepIndex = null;
  composerReplaceArmed = false;
  const nameEl = document.getElementById("composerName");
  if (nameEl) nameEl.value = "";
  composerRenderPreview();
};

window.composerTransposeUpOctave = function () {
  if (!composerSteps.length) {
    composerShowMsg("nejdriv vloz noty", 1800);
    return;
  }
  let changed = 0;
  composerSteps = composerSteps.map((s) => {
    if (!s || s.freq <= 0) return s;
    const nf = composerTransposeFreqUpOctave(s.freq);
    if (nf !== s.freq) changed++;
    return { freq: nf, len: s.len };
  });
  composerRenderPreview();
  composerShowMsg(`transponovano +1 oktava (${changed} tonu)`, 1800);
};

window.composerTogglePlay = async function () {
  if (composerToggleBusy) return;
  const startIdx = composerGetPlayStartIndex();
  const pattern = composerBuildPatternFrom(startIdx);
  if (!pattern) {
    composerShowMsg("nejdriv vloz noty", 2200);
    return;
  }
  if (pattern.length >= COMPOSER_PATTERN_MAX) {
    composerShowMsg(`skladba je moc dlouha (max ${COMPOSER_PATTERN_MAX - 1} znaku)`, 2600);
    return;
  }
  composerToggleBusy = true;
  try {
    // Pokud uz prehravame, klik ber jako stop request a UI prepni hned.
    // Backend stopne prehravani asynchronne.
    if (composerPlaying) {
      composerPlaying = false;
      composerUpdatePlayButton();
      clearTimeout(composerAutoStopTimer);
      composerClearPlaybackVisuals();
      await composerPostJson("/melody/test_pattern", { pattern });
      return;
    }

    const res = await composerPostJson("/melody/test_pattern", { pattern });
    if (res && res.stopped) {
      composerPlaying = false;
    } else if (res && res.started) {
      composerPlaying = true;
      composerScheduleAutoStop(startIdx);
      composerScheduleVisualPlayback(startIdx);
    } else {
      composerPlaying = !composerPlaying;
      if (composerPlaying) {
        composerScheduleAutoStop(startIdx);
        composerScheduleVisualPlayback(startIdx);
      } else {
        composerClearPlaybackVisuals();
      }
    }
    composerUpdatePlayButton();
  } catch (e) {
    console.warn("composer play failed:", e);
    composerShowMsg("prehrani selhalo", 2500);
    composerPlaying = false;
    composerClearPlaybackVisuals();
    composerUpdatePlayButton();
  } finally {
    composerToggleBusy = false;
  }
};

window.composerSave = async function () {
  const nameEl = document.getElementById("composerName");
  const name = String((nameEl && nameEl.value) || "").trim();
  if (!name) {
    composerShowMsg("zadej nazev melodie", 2500);
    return;
  }
  const pattern = composerBuildPattern();
  if (!pattern) {
    composerShowMsg("nejdriv vloz noty", 2500);
    return;
  }
  if (pattern.length >= COMPOSER_PATTERN_MAX) {
    composerShowMsg(`skladba je moc dlouha (max ${COMPOSER_PATTERN_MAX - 1} znaku)`, 2600);
    return;
  }
  const bpm = composerGetBpm();
  const body = { name, bpm, pattern };
  if (composerCurrentEditId) {
    body.id = composerCurrentEditId;
  } else if (
    composerLoadedSourceId != null &&
    String(name).trim().toLowerCase() === String(composerLoadedSourceName).trim().toLowerCase()
  ) {
    // Pokud zustal puvodni nazev, prepis puvodni melodii.
    body.id = composerLoadedSourceId;
  }

  try {
    await composerPostJson("/melody/upsert", body);
    composerShowMsg(body.id ? "ulozeno (prepis puvodni)" : "ulozeno (nova)");
    await composerRefreshMelodies();
  } catch (e) {
    console.warn("composer save failed:", e);
    composerShowMsg("ulozeni selhalo", 2500);
  }
};

window.composerLoadSelected = function () {
  const sel = document.getElementById("composerMelodySelect");
  if (!sel || !sel.value) return;
  const id = Number(sel.value);
  const m = composerMelodiesCache.find((x) => Number(x.id) === id);
  if (!m) return;

  // Nacteni funguje jako sablona.
  // Pri stejnem nazvu se prepise puvodni melodie, pri zmene nazvu se vytvori nova.
  composerCurrentEditId = null;
  composerLoadedSourceId = id;
  composerLoadedSourceName = String(m.name || "");
  composerSelectedStepIndex = null;
  composerReplaceArmed = false;
  const nameEl = document.getElementById("composerName");
  const bpmEl = document.getElementById("composerBpm");
  if (nameEl) nameEl.value = m.name || "";
  if (bpmEl) {
    const bpm = Math.max(60, Math.min(600, parseInt(m.bpm || "180", 10)));
    bpmEl.value = String(bpm);
    composerOnBpmInput(String(bpm));
  }

  const bpm = composerGetBpm();
  composerSteps = [];
  String(m.pattern || "").split(",").forEach((part) => {
    const p = String(part || "").trim();
    if (!p) return;
    const ms = p.match(/^(\d+):(\d+)$/);
    if (!ms) return;
    const freq = parseInt(ms[1], 10);
    const dur = parseInt(ms[2], 10);
    const len = composerBestLenByDur(dur, bpm);
    composerSteps.push({ freq, len });
  });
  composerRenderPreview();
  composerShowMsg(`nactena sablona ${id} (stejny nazev = prepis, jiny = nova)`, 2600);
};

window.composerDeleteSelected = async function () {
  const sel = document.getElementById("composerMelodySelect");
  if (!sel || !sel.value) return;
  const id = Number(sel.value);
  if (!confirm(`Smazat melodii ${id}?`)) return;
  try {
    await apiDelete(`/melody/delete?id=${encodeURIComponent(String(id))}`);
    composerShowMsg("smazano");
    if (composerCurrentEditId === id) composerCurrentEditId = null;
    await composerRefreshMelodies();
  } catch (e) {
    console.warn("composer delete failed:", e);
    composerShowMsg("smazani selhalo", 2500);
  }
};

async function composerRefreshMelodies() {
  const data = await apiGetJSON("/melody/list");
  composerMelodiesCache = Array.isArray(data.melodies) ? data.melodies : [];
  composerFillMelodySelect();
}

window.initComposerPage = async function () {
  composerRenderPiano();
  composerBindKeyboard();
  composerSetLength("4");
  composerOnBpmInput("180");
  composerUpdatePlayButton();
  composerRenderPreview();
  document.addEventListener("keydown", (e) => {
    if (e.key === "Delete" && composerSelectedStepIndex != null) {
      if (composerSelectedStepIndex >= 0 && composerSelectedStepIndex < composerSteps.length) {
        composerSteps.splice(composerSelectedStepIndex, 1);
        composerSelectedStepIndex = null;
        composerReplaceArmed = false;
        composerRenderPreview();
      }
    }
    if (e.key === "Escape" && composerSelectedStepIndex != null) {
      composerSelectedStepIndex = null;
      composerReplaceArmed = false;
      composerRenderPreview();
    }
  });
  document.addEventListener("click", (e) => {
    const isStep = !!e.target.closest(".composer-step");
    const isStepMenu = !!e.target.closest("#composerStepMenu");
    const isPianoKey = !!e.target.closest(".piano-key");
    const isComposerAction = !!e.target.closest(".composer-row-keys") || !!e.target.closest(".composer-row-actions");
    const keepSelection = isStep || isStepMenu || isPianoKey || isComposerAction;
    if (!keepSelection && composerSelectedStepIndex != null) {
      composerSelectedStepIndex = null;
      composerReplaceArmed = false;
      composerRenderPreview();
    }
    if (!composerStepMenuEl || composerStepMenuEl.style.display !== "flex") return;
    if (isStepMenu) return;
    composerCloseStepMenu();
  });
  window.addEventListener("scroll", composerCloseStepMenu, { passive: true });
  window.addEventListener("resize", composerCloseStepMenu);
  try {
    // Nacti znovu melodie z SPIFFS do RAM bez restartu ESP.
    await composerPostJson("/melody/reload", {});
    await composerRefreshMelodies();
  } catch (e) {
    console.warn("composer init melodies failed:", e);
    composerShowMsg("nelze nacist melodie", 2500);
  }
};
