// AutoWheel settings page. Talks to AutoWheel.dll through Magelight UI's
// window.magelight.send / the plugin calling window.AutoWheel.load(state, toast).
(function () {
  "use strict";
  const host = window.magelight || null;
  const send = (name, arg) => { if (host) host.send(name, arg === undefined ? "" : arg); };
  let state = null;   // { settings, layout, entries, version }
  let dirty = false;

  // DirectInput scancodes for the keys a player is likely to pick.
  const DIK = { Escape:1, Digit1:2, Digit2:3, Digit3:4, Digit4:5, Digit5:6, Digit6:7, Digit7:8, Digit8:9, Digit9:10, Digit0:11, Minus:12, Equal:13, Backspace:14, Tab:15,
    KeyQ:16, KeyW:17, KeyE:18, KeyR:19, KeyT:20, KeyY:21, KeyU:22, KeyI:23, KeyO:24, KeyP:25, BracketLeft:26, BracketRight:27, Enter:28, ControlLeft:29,
    KeyA:30, KeyS:31, KeyD:32, KeyF:33, KeyG:34, KeyH:35, KeyJ:36, KeyK:37, KeyL:38, Semicolon:39, Quote:40, Backquote:41, ShiftLeft:42, Backslash:43,
    KeyZ:44, KeyX:45, KeyC:46, KeyV:47, KeyB:48, KeyN:49, KeyM:50, Comma:51, Period:52, Slash:53, ShiftRight:54, NumpadMultiply:55, AltLeft:56, Space:57, CapsLock:58,
    F1:59, F2:60, F3:61, F4:62, F5:63, F6:64, F7:65, F8:66, F9:67, F10:68, Numpad7:71, Numpad8:72, Numpad9:73, NumpadSubtract:74, Numpad4:75, Numpad5:76, Numpad6:77,
    NumpadAdd:78, Numpad1:79, Numpad2:80, Numpad3:81, Numpad0:82, NumpadDecimal:83, F11:87, F12:88, NumpadEnter:156, ControlRight:157, NumpadDivide:181, AltRight:184,
    Home:199, ArrowUp:200, PageUp:201, ArrowLeft:203, ArrowRight:205, End:207, ArrowDown:208, PageDown:209, Insert:210, Delete:211 };
  const DIK_NAME = Object.fromEntries(Object.entries(DIK).map(([k, v]) => [v, k.replace(/^Key|^Digit/, "")]));
  // Keys vanilla Skyrim binds on PC: picking one shows a warning, not a block.
  const VANILLA = new Set([1, 15, 16, 17, 18, 19, 20, 22, 23, 25, 29, 30, 31, 32, 33, 36, 41, 42, 44, 46, 50, 56, 57, 58, 63, 64, 65, 67, 68, 87]);
  const PAD = [["Back (hold)", 0x20], ["Start (hold)", 0x10], ["Left stick click", 0x40], ["Right stick click", 0x80], ["LB", 0x100], ["RB", 0x200],
    ["D-pad up", 0x1], ["D-pad down", 0x2], ["D-pad left", 0x4], ["D-pad right", 0x8], ["A", 0x1000], ["B", 0x2000], ["X", 0x4000], ["Y", 0x8000]];

  const $ = (id) => document.getElementById(id);
  const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
  const S = () => state.settings;
  const touch = () => { dirty = true; $("status").textContent = "Unsaved changes"; };

  function row(label, help, control, out) {
    const r = el("div", "row"); const l = el("label"); l.textContent = label;
    if (help) l.appendChild(el("small", null, help));
    r.append(l, control, out || el("span"));
    return r;
  }
  function slider(key, label, help, min, max, step, fmt) {
    const input = el("input"); input.type = "range"; input.min = min; input.max = max; input.step = step; input.value = S()[key];
    const out = el("output"); const show = () => { out.textContent = fmt ? fmt(+input.value) : input.value; };
    input.addEventListener("input", () => { S()[key] = +input.value; show(); touch(); if (key === "slots" || key === "thickness" || key === "radius") drawPreview(); });
    show(); return row(label, help, input, out);
  }
  function toggle(key, label, help, after) {
    const sw = el("div", "switch" + (S()[key] ? " on" : "")); sw.setAttribute("role", "switch");
    sw.addEventListener("click", () => { S()[key] = !S()[key]; sw.classList.toggle("on", S()[key]); touch(); if (after) after(); });
    return row(label, help, sw);
  }
  function choice(key, label, help, options) {
    const s = el("select");
    for (const [text, value] of options) { const o = el("option", null, text); o.value = value; if (String(S()[key]) === String(value)) o.selected = true; s.appendChild(o); }
    s.addEventListener("change", () => { S()[key] = isNaN(+s.value) || s.value === "" ? s.value : +s.value; touch(); });
    return row(label, help, s);
  }
  const keyText = (v) => v ? (DIK_NAME[v] || ("Key " + v)) : "Unbound";
  function keyPicker(key, label, help, clearable) {
    const b = el("button", "keycap", keyText(S()[key]));
    const warn = el("span", "warn");
    const setWarn = () => { warn.textContent = VANILLA.has(S()[key]) ? "Vanilla uses this key" : ""; };
    b.addEventListener("click", () => {
      b.classList.add("listening"); b.textContent = "Press a key...";
      const onKey = (e) => {
        e.preventDefault(); e.stopPropagation();
        window.removeEventListener("keydown", onKey, true); b.classList.remove("listening");
        const code = DIK[e.code];
        const other = key === "openKey" ? S().optionsKey : S().openKey;
        if (code && code !== 1 && code !== other) { S()[key] = code; touch(); }
        else if (code && code === other) { warn.textContent = "Already used by the other AutoWheel key"; b.textContent = keyText(S()[key]); return; }
        b.textContent = keyText(S()[key]); setWarn();
      };
      window.addEventListener("keydown", onKey, true);
    });
    setWarn();
    if (clearable) {
      const wrap = el("span"); const c = el("button", "keycap", "Clear"); c.style.minWidth = "0"; c.style.marginLeft = "8px";
      c.addEventListener("click", () => { S()[key] = 0; b.textContent = keyText(0); setWarn(); touch(); });
      wrap.append(b, c); return row(label, help, wrap, warn);
    }
    return row(label, help, b, warn);
  }
  const group = (t) => el("div", "group", t);

  function buildControls() {
    const w = $("wheel-controls"); w.replaceChildren(
      group("Ring"),
      slider("slots", "Slots per ring", "Extra entries go on further pages", 1, 20, 1),
      slider("radius", "Size", "Outer radius at 1440p", 120, 420, 5, (v) => v + " px"),
      slider("thickness", "Ring thickness", null, 40, 200, 5, (v) => v + " px"),
      slider("openAnimMs", "Open animation", "0 turns it off", 0, 400, 10, (v) => v + " ms"),
      toggle("colorByMod", "Colour by source mod", "Each plugin keeps the same colour", drawPreview),
      group("Detected types"),
      toggle("includeShouts", "Shouts", null), toggle("includeGreaterPowers", "Greater powers", null),
      toggle("includeLesserPowers", "Lesser powers", null), toggle("includeSpells", "Spells", "Off by default: spell lists are long"),
      group("Favorites menu"),
      toggle("includeFavorites", "Add favorited items and magic", "Everything you favorite in the vanilla Favorites menu, in its own gold group"),
      toggle("favoritesMagic", "Favorited spells, powers and shouts", null),
      toggle("favoritesItems", "Favorited items", "Weapons, armour, potions, food, poisons, scrolls, ammo, torches, misc items (Campfire kits are used, not dropped)"),
      toggle("favoritesDedupe", "Skip favorites already on the wheel", null),
      toggle("favoritesFirst", "Favorites group first", "Off: after the mod groups"),
      group("Hide in game menus"),
      toggle("hideInFavorites", "Hide wheel entries from the Favorites menu", "Display only; nothing is unfavorited. Back on the next open when turned off"),
      toggle("hideInMagic", "Hide wheel spells, powers and shouts from the Magic menu", "Display only (SkyUI menus)"),
      choice("favoritesHand", "Hand for weapons, scrolls and favorited spells", "Both applies to spells only", [["Right", 0], ["Left", 1], ["Both", 2]]));
    $("hud-controls").replaceChildren(
      toggle("hudEnabled", "Show HUD widget", "Current shout or power with its cooldown"),
      slider("hudX", "Horizontal position", null, 0, 1, 0.01, (v) => Math.round(v * 100) + "%"),
      slider("hudY", "Vertical position", null, 0, 1, 0.01, (v) => Math.round(v * 100) + "%"),
      slider("hudScale", "Scale", null, 0.5, 2, 0.05, (v) => Math.round(v * 100) + "%"),
      slider("hudOpacity", "Opacity", null, 0.1, 1, 0.05, (v) => Math.round(v * 100) + "%"),
      slider("hudFadeSec", "Fade after", "0 keeps it on screen", 0, 30, 1, (v) => v ? v + " s" : "never"),
      toggle("hudShowCooldown", "Cooldown sweep", null));
    $("casting-controls").replaceChildren(
      toggle("equipOnlyVoice", "Equip shouts and powers only (don't auto-cast)", "Selecting a shout or power equips it to the shout key instead of casting it immediately"),
      toggle("autoCastGreaterPowers", "Auto-cast greater powers", "Uses the game's own once-a-day list. Off: the wheel equips them to the shout key"),
      toggle("animatedShouts", "Shout through the shout animation", "The game performs the shout (animation, cooldown). Off: direct cast, as in 0.2.0"),
      toggle("restoreVoiceSlot", "Restore previous power after a shout", null),
      group("Safety"),
      slider("castDebounceMs", "Minimum time between casts", "One AutoWheel cast at a time; one more can wait in line", 0, 1500, 50, (v) => v + " ms"),
      toggle("blockMidair", "Block while jumping or falling", null),
      toggle("blockMounted", "Block while mounted", null),
      toggle("blockSitting", "Block while sitting or using furniture", null),
      toggle("blockAttacking", "Block during attack, cast or shout animations", null),
      toggle("blockSwimming", "Block while swimming", null),
      el("p", "hint", "Shouts cast the highest unlocked word and start the normal shout cooldown. Lesser powers and fire-and-forget spells cast at once; concentration spells are equipped."));
    $("input-controls").replaceChildren(
      group("Wheel"),
      keyPicker("openKey", "Open wheel (keyboard)", "Hold and release to cast, or tap to keep open"),
      choice("gamepadKey", "Open wheel (gamepad)", "Hold to open; a short press keeps its normal action", PAD),
      slider("gamepadHoldMs", "Gamepad hold time", null, 100, 1000, 25, (v) => v + " ms"),
      slider("tapMs", "Keyboard tap threshold", "Shorter presses keep the wheel open", 80, 500, 10, (v) => v + " ms"),
      slider("mouseSensitivity", "Mouse selection sensitivity", null, 0.2, 3, 0.1, (v) => v.toFixed(1) + "x"),
      toggle("invertMouseY", "Invert mouse Y while picking", null),
      group("Open options menu"),
      keyPicker("optionsKey", "Open options menu (keyboard)", "Unbound by default", true),
      choice("optionsGamepadKey", "Open options menu (gamepad)", "Unbound by default", [["Unbound", 0]].concat(PAD.filter(([, v]) => v !== 0x20).map(([t, v]) => [t.replace(" (hold)", ""), v]))));
    $("data-controls").replaceChildren(
      choice("layoutScope", "Layout storage", "Pins and hidden entries: one layout for every save, or one per save", [["Global (all saves)", "global"], ["Per save", "perSave"]]),
      el("p", "hint", "Settings on the other tabs are always global. Switching storage takes effect after Save; the per-save layout is written with your next game save."));
  }

  function refKey(e) { return e.plugin + "|" + e.id; }
  function buildEntries() {
    const q = $("search").value.trim().toLowerCase();
    const list = $("entries"); list.replaceChildren();
    const pinned = state.layout.pinned.map((r) => r.plugin + "|" + r.id);
    const excluded = new Set(state.layout.excluded.map((r) => r.plugin + "|" + r.id));
    $("count").textContent = state.entries.length;
    for (const e of state.entries) {
      if (q && !(e.name + " " + e.plugin).toLowerCase().includes(q)) continue;
      const k = refKey(e); const pinIdx = pinned.indexOf(k); const off = excluded.has(k);
      const r = el("div", "entry" + (off ? " off" : ""));
      const dot = el("span", "dot"); dot.style.background = e.color;
      const acts = el("div", "acts");
      const pin = el("button", pinIdx >= 0 ? "on" : "", pinIdx >= 0 ? "Pinned " + (pinIdx + 1) : "Pin");
      pin.onclick = () => { const L = state.layout.pinned; const i = L.findIndex((x) => x.plugin + "|" + x.id === k); if (i >= 0) L.splice(i, 1); else L.push({ plugin: e.plugin, id: e.id }); touch(); buildEntries(); drawPreview(); };
      const up = el("button", "", "\u25B2"); up.title = "Move up";
      up.onclick = () => { const L = state.layout.pinned; const i = L.findIndex((x) => x.plugin + "|" + x.id === k); if (i > 0) { [L[i - 1], L[i]] = [L[i], L[i - 1]]; touch(); buildEntries(); drawPreview(); } };
      const hide = el("button", off ? "on" : "", off ? "Hidden" : "Hide");
      hide.onclick = () => { const L = state.layout.excluded; const i = L.findIndex((x) => x.plugin + "|" + x.id === k); if (i >= 0) L.splice(i, 1); else L.push({ plugin: e.plugin, id: e.id }); touch(); buildEntries(); drawPreview(); };
      if (!e.id) { pin.disabled = hide.disabled = up.disabled = true; }
      acts.append(pin); if (pinIdx > 0) acts.append(up); acts.append(hide);
      r.append(dot, el("span", null, e.name), el("span", "kind", e.kind), el("span", "mod", e.plugin), acts);
      list.appendChild(r);
    }
  }

  function wheelOrder() {
    const excluded = new Set(state.layout.excluded.map((r) => r.plugin + "|" + r.id));
    const rest = state.entries.filter((e) => !excluded.has(refKey(e)));
    const front = [];
    for (const p of state.layout.pinned) { const i = rest.findIndex((e) => refKey(e) === p.plugin + "|" + p.id); if (i >= 0) front.push(rest.splice(i, 1)[0]); }
    return front.concat(rest);
  }
  function drawPreview() {
    const svg = $("preview"); if (!svg || !state) return;
    const items = wheelOrder().slice(0, S().slots); const n = Math.max(items.length, 1);
    const rOut = 240 * Math.min(1, S().radius / 300), rIn = Math.max(rOut - S().thickness * (rOut / S().radius), 20);
    const seg = (Math.PI * 2) / n, gap = n > 1 ? 0.012 : 0; let html = "";
    const P = (r, a) => (r * Math.cos(a)).toFixed(1) + " " + (r * Math.sin(a)).toFixed(1);
    items.forEach((e, i) => {
      const a0 = -Math.PI / 2 + i * seg + gap, a1 = -Math.PI / 2 + (i + 1) * seg - gap, lg = a1 - a0 > Math.PI ? 1 : 0;
      const col = S().colorByMod ? e.color : "#b0b0b0";
      const d = n === 1 ? `M ${-rOut} 0 A ${rOut} ${rOut} 0 1 1 ${rOut} 0 A ${rOut} ${rOut} 0 1 1 ${-rOut} 0 M ${-rIn} 0 A ${rIn} ${rIn} 0 1 0 ${rIn} 0 A ${rIn} ${rIn} 0 1 0 ${-rIn} 0`
        : `M ${P(rOut, a0)} A ${rOut} ${rOut} 0 ${lg} 1 ${P(rOut, a1)} L ${P(rIn, a1)} A ${rIn} ${rIn} 0 ${lg} 0 ${P(rIn, a0)} Z`;
      html += `<path d="${d}" fill="${col}" fill-opacity=".6" stroke="#000" stroke-opacity=".6" fill-rule="evenodd"><title></title></path>`;
      if (n <= 14) { const m = (a0 + a1) / 2, rm = (rOut + rIn) / 2; const t = e.name.length > 14 ? e.name.slice(0, 13) + "." : e.name;
        html += `<text x="${(rm * Math.cos(m)).toFixed(1)}" y="${(rm * Math.sin(m)).toFixed(1)}" fill="#fff" font-size="12" text-anchor="middle" dominant-baseline="middle"></text>`; }
    });
    html += `<circle r="${Math.max(rIn - 6, 10)}" fill="#181818" fill-opacity=".85"/>`;
    svg.innerHTML = html;
    // Fill names via textContent (never as HTML).
    const texts = svg.querySelectorAll("text"); const titles = svg.querySelectorAll("title");
    items.forEach((e, i) => { if (titles[i]) titles[i].textContent = e.name + " (" + e.plugin + ")"; if (texts[i]) texts[i].textContent = e.name.length > 14 ? e.name.slice(0, 13) + "." : e.name; });
  }

  function showTab(name) {
    for (const b of $("tabs").querySelectorAll("button")) b.setAttribute("aria-selected", String(b.dataset.tab === name));
    for (const v of document.querySelectorAll(".view")) v.hidden = v.id !== "view-" + name;
  }
  function toast(text) { if (!text) return; const t = $("toast"); t.textContent = text; t.hidden = false; clearTimeout(toast.t); toast.t = setTimeout(() => { t.hidden = true; }, 2600); }

  window.AutoWheel = {
    load(next, message) {
      state = next; dirty = false;
      $("ver").textContent = "v" + (state.version || "");
      $("status").textContent = state.entries.length + " entries detected";
      buildControls(); buildEntries(); drawPreview(); toast(message);
    }
  };

  $("tabs").addEventListener("click", (e) => { const b = e.target.closest("button"); if (b) showTab(b.dataset.tab); });
  $("search").addEventListener("input", buildEntries);
  $("save").addEventListener("click", () => { if (state) send("aw_save", JSON.stringify({ settings: state.settings, layout: state.layout })); });
  $("defaults").addEventListener("click", () => send("aw_defaults"));
  $("close").addEventListener("click", () => send("aw_close"));
  window.addEventListener("keydown", (e) => {
    if (document.querySelector(".keycap.listening")) return;
    if (e.key === "Escape" || (state && S().optionsKey && DIK[e.code] === S().optionsKey)) send("aw_close");
  });

  if (host) {
    send("aw_ready");
  } else {
    // Browser preview without the game.
    window.AutoWheel.load({ version: "dev", settings: { slots: 12, radius: 230, thickness: 95, openAnimMs: 120, colorByMod: true, mouseSensitivity: 1, invertMouseY: false,
      includeShouts: true, includeGreaterPowers: true, includeLesserPowers: true, includeSpells: false, equipOnlyVoice: false, autoCastGreaterPowers: false, openKey: 47, gamepadKey: 32,
      gamepadHoldMs: 400, tapMs: 200, optionsKey: 0, optionsGamepadKey: 0, castDebounceMs: 400, blockMidair: true, blockSwimming: false, blockMounted: true, blockSitting: true, blockAttacking: true, animatedShouts: true, restoreVoiceSlot: true, includeFavorites: false, favoritesMagic: true, favoritesItems: true, favoritesDedupe: true, favoritesFirst: true, favoritesHand: 0, hudEnabled: true, hudX: .86, hudY: .82, hudScale: 1, hudOpacity: .9, hudFadeSec: 4, hudShowCooldown: true, layoutScope: "global", hideInFavorites: true, hideInMagic: true },
      layout: { pinned: [], excluded: [] },
      entries: [["Unrelenting Force", "Shout", "Skyrim.esm", "#d98c6b"], ["Highborn", "Power", "Skyrim.esm", "#d98c6b"], ["Instinct", "Lesser Power", "Campfire.esm", "#7fc28f"],
        ["Group Summon", "Lesser Power", "Horde.esp", "#8f9be0"]].map(([name, kind, plugin, color], i) => ({ name, kind, plugin, color, id: "00080" + i, pinned: -1, excluded: false })) }, "");
  }
})();
