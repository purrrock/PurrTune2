/* Browser player for the PurrTune 2 composer module (docs/purrtune.js).
   The music itself is not here: purr_render runs the firmware path in WASM. */
(function () {
  const DEFAULT_SEED = 0x50555252;
  const BLOCK = 2048;
  const RATE = 48000;

  function pageBase() {
    const url = new URL(document.baseURI);
    let path = url.pathname;
    if (!path.endsWith("/")) {
      const last = path.split("/").pop() || "";
      path = last.includes(".") ? path.replace(/[^/]+$/, "") : path + "/";
    }
    return url.origin + path;
  }

  function hexSeed(text) {
    const cleaned = String(text).trim().replace(/^0x/i, "");
    if (!/^[0-9a-fA-F]{1,8}$/.test(cleaned)) return null;
    return parseInt(cleaned, 16) >>> 0;
  }

  function formatTime(ms) {
    const total = Math.floor(ms / 1000);
    const m = Math.floor(total / 60);
    const s = total % 60;
    return String(m).padStart(2, "0") + ":" + String(s).padStart(2, "0");
  }

  function parseNow(line) {
    const bar = line.match(/^--- bar\s+(\d+)\s+\|\s+(.*)$/);
    if (!bar) return null;
    const rest = bar[2];
    const chord = (rest.match(/chord\s+(\S+)/) || [])[1] || "—";
    return { bar: bar[1], rest: rest, chord: chord === "-" ? "пауза" : chord };
  }

  function ensureCss(base) {
    if (document.querySelector("link[data-purr-css]")) return;
    const link = document.createElement("link");
    link.rel = "stylesheet";
    link.href = base + "player.css";
    link.dataset.purrCss = "1";
    document.head.appendChild(link);
  }

  function loadScript(src) {
    return new Promise(function (resolve, reject) {
      const existing = document.querySelector('script[data-purr-wasm="1"]');
      if (existing) {
        if (window.createPurrTune) resolve();
        else existing.addEventListener("load", function () { resolve(); });
        return;
      }
      const script = document.createElement("script");
      script.src = src;
      script.async = true;
      script.dataset.purrWasm = "1";
      script.onload = function () { resolve(); };
      script.onerror = function () { reject(new Error("Не удалось загрузить purrtune.js")); };
      document.body.appendChild(script);
    });
  }

  function markup() {
    return (
      '<div class="stage">' +
      '<header class="mast">' +
      '<div class="mark" aria-hidden="true">PT</div>' +
      "<div><h1>PurrTune 2</h1>" +
      '<p class="lede">Автономный композитор играет без конца: мелодию в каждой пьесе ведёт электропиано или скрипка, им аккомпанируют аккорды, бас, арпеджио и ударные. ' +
      "В браузере работает тот же код, что и на плате — через WebAssembly.</p></div></header>" +
      '<section class="now" aria-live="polite">' +
      '<canvas class="wave" id="purr-wave" width="640" height="160"></canvas>' +
      "<div><p class=\"chord\" id=\"purr-chord\">—</p>" +
      '<p class="now-line" id="purr-now">нажмите «Играть» — музыка начнётся с начала пьесы</p>' +
      '<p class="time" id="purr-time">00:00</p></div></section>' +
      '<div class="transport">' +
      '<button type="button" class="play" id="purr-play">Играть</button>' +
      '<label class="vol">Громкость<input id="purr-vol" type="range" min="0" max="127" value="48" aria-label="Громкость"></label>' +
      "</div>" +
      '<p class="status" id="purr-status">Загружаем композитор…</p>' +
      '<div class="controls">' +
      '<label class="field"><span>Seed</span><input id="purr-seed" type="text" spellcheck="false" value="50555252" aria-label="Seed"></label>' +
      '<button type="button" class="ghost" id="purr-apply">Этот seed</button>' +
      '<button type="button" class="ghost" id="purr-new">Другой</button>' +
      '<label class="check"><input id="purr-harm" type="checkbox" checked>Гармония</label>' +
      '<label class="check"><input id="purr-bass" type="checkbox" checked>Бас</label>' +
      '<label class="check"><input id="purr-violin" type="checkbox" checked>Скрипка</label>' +
      '<label class="check"><input id="purr-drums" type="checkbox" checked>Ударные</label>' +
      '<label class="arp"><span>Арпеджио</span><select id="purr-arp" aria-label="Арпеджио">' +
      '<option value="0">нет</option><option value="1">редко</option><option value="2" selected>обычно</option>' +
      "</select></label></div>" +
      '<div class="log-wrap"><div class="log-cap"><span>USART1 · 115200</span><span id="purr-voices"></span></div>' +
      '<pre class="log" id="purr-log"></pre></div>' +
      '<p class="foot">Один и тот же seed даёт одну и ту же музыку. По умолчанию <span id="purr-default"></span> — как константа прошивки. ' +
      'Исходники модуля: <code>Web/purr_export.cpp</code>, собирается из <code>Composer/</code>, <code>Music/</code> и <code>Synth/</code>.</p>' +
      "</div>"
    );
  }

  function startUI(root) {
    if (root.dataset.ready === "1") return;
    root.dataset.ready = "1";
    const base = pageBase();
    ensureCss(base);
    root.innerHTML = markup();
    root.querySelector("#purr-default").textContent = "0x" + DEFAULT_SEED.toString(16).toUpperCase();

    const playBtn = root.querySelector("#purr-play");
    const status = root.querySelector("#purr-status");
    const seedInput = root.querySelector("#purr-seed");
    const logEl = root.querySelector("#purr-log");
    const chordEl = root.querySelector("#purr-chord");
    const nowEl = root.querySelector("#purr-now");
    const timeEl = root.querySelector("#purr-time");
    const voicesEl = root.querySelector("#purr-voices");
    const canvas = root.querySelector("#purr-wave");
    const ctx2d = canvas.getContext("2d");
    (function drawRest() {
      const width = canvas.width;
      const height = canvas.height;
      ctx2d.clearRect(0, 0, width, height);
      ctx2d.strokeStyle = "#3a322b";
      ctx2d.lineWidth = 1.5;
      ctx2d.beginPath();
      ctx2d.moveTo(0, height / 2);
      ctx2d.lineTo(width, height / 2);
      ctx2d.stroke();
    })();
    const vol = root.querySelector("#purr-vol");
    const harm = root.querySelector("#purr-harm");
    const bass = root.querySelector("#purr-bass");
    const arp = root.querySelector("#purr-arp");
    const violin = root.querySelector("#purr-violin");
    const drums = root.querySelector("#purr-drums");

    const state = {
      mod: null,
      audio: null,
      node: null,
      analyser: null,
      playing: false,
      pumping: false,
      scriptNode: null,
      reduce: window.matchMedia("(prefers-reduced-motion: reduce)").matches,
      booted: false,
    };

    function options() {
      return {
        seed: hexSeed(seedInput.value),
        harmony: harm.checked ? 1 : 0,
        bass: bass.checked ? 1 : 0,
        arp: Number(arp.value),
        volume: Number(vol.value),
      };
    }

    function setStatus(text, bad) {
      status.textContent = text;
      status.classList.toggle("warn", !!bad);
    }

    function appendLog(text) {
      if (!text) return;
      const stick = logEl.scrollHeight - logEl.scrollTop - logEl.clientHeight < 32;
      logEl.textContent += text.endsWith("\n") ? text : text + "\n";
      const lines = logEl.textContent.split("\n");
      if (lines.length > 240) {
        logEl.textContent = lines.slice(lines.length - 200).join("\n");
      }
      const all = logEl.textContent.trim().split("\n");
      for (let i = all.length - 1; i >= 0; i--) {
        const now = parseNow(all[i]);
        if (now) {
          chordEl.textContent = now.chord;
          nowEl.textContent = "такт " + now.bar + " · " + now.rest;
          break;
        }
      }
      if (stick) logEl.scrollTop = logEl.scrollHeight;
    }

    function pullLog() {
      if (!state.mod) return;
      const ptr = state.mod._purr_log_take();
      const text = state.mod.UTF8ToString(ptr);
      appendLog(text);
      timeEl.textContent = formatTime(state.mod._purr_time_ms());
      const voices = state.mod._purr_voices();
      const underruns = state.mod._purr_underruns();
      voicesEl.textContent =
        "голоса " + voices + (underruns ? " · провалы " + underruns : "");
    }

    function renderBlock(mod, frames) {
      mod._purr_render(frames);
      const start = mod._purr_samples() >> 2;
      const heap = mod.HEAPF32;
      const left = new Float32Array(frames);
      const right = new Float32Array(frames);
      for (let i = 0; i < frames; i++) {
        left[i] = heap[start + i * 2];
        right[i] = heap[start + i * 2 + 1];
      }
      return { left: left, right: right };
    }

    function resample(pair, outFrames) {
      if (outFrames === pair.left.length) return pair;
      const left = new Float32Array(outFrames);
      const right = new Float32Array(outFrames);
      const scale = (pair.left.length - 1) / Math.max(1, outFrames - 1);
      for (let i = 0; i < outFrames; i++) {
        const x = i * scale;
        const i0 = Math.floor(x);
        const i1 = Math.min(i0 + 1, pair.left.length - 1);
        const f = x - i0;
        left[i] = pair.left[i0] * (1 - f) + pair.left[i1] * f;
        right[i] = pair.right[i0] * (1 - f) + pair.right[i1] * f;
      }
      return { left: left, right: right };
    }

    function pushAudio() {
      if (!state.playing || !state.mod) return;
      const rate = state.audio.sampleRate;
      const outFrames = Math.max(128, Math.round((BLOCK * rate) / RATE));
      const pair = resample(renderBlock(state.mod, BLOCK), outFrames);
      if (state.node) {
        state.node.port.postMessage({ type: "audio", left: pair.left, right: pair.right }, [
          pair.left.buffer,
          pair.right.buffer,
        ]);
      }
      pullLog();
    }

    function pump() {
      if (!state.playing || state.pumping || !state.mod) return;
      state.pumping = true;
      const fill = state.node ? 2 : 1;
      for (let i = 0; i < fill; i++) pushAudio();
      state.pumping = false;
    }

    function restart() {
      if (state.node) state.node.port.postMessage({ type: "flush" });
      if (!applyInit()) return false;
      state.booted = true;
      return true;
    }

    async function ensureModule() {
      if (state.mod) return state.mod;
      await loadScript(base + "purrtune.js");
      if (typeof window.createPurrTune !== "function") {
        throw new Error("Модуль композитора не экспортировал createPurrTune");
      }
      state.mod = await window.createPurrTune({
        locateFile: function (path) {
          return base + path;
        },
      });
      return state.mod;
    }

    function applyInit() {
      const opt = options();
      if (opt.seed == null) {
        setStatus("Seed — это шестнадцатеричное число до 8 знаков", true);
        return false;
      }
      state.mod._purr_set_violin(violin.checked ? 1 : 0);
      state.mod._purr_set_drums(drums.checked ? 1 : 0);
      state.mod._purr_init(opt.seed, opt.harmony, opt.bass, opt.arp, opt.volume);
      logEl.textContent = "";
      chordEl.textContent = "—";
      pullLog();
      return true;
    }

    function draw() {
      if (!state.analyser || state.reduce) return;
      const width = canvas.width;
      const height = canvas.height;
      const data = state.wave || (state.wave = new Uint8Array(state.analyser.fftSize));
      state.analyser.getByteTimeDomainData(data);
      ctx2d.clearRect(0, 0, width, height);
      ctx2d.strokeStyle = "#e08a3c";
      ctx2d.lineWidth = 1.5;
      ctx2d.beginPath();
      const step = Math.max(1, Math.floor(data.length / width));
      for (let x = 0; x < width; x++) {
        const v = data[x * step] / 128 - 1;
        const y = height / 2 + v * (height * 0.42);
        if (x === 0) ctx2d.moveTo(x, y);
        else ctx2d.lineTo(x, y);
      }
      ctx2d.stroke();
      if (state.playing) requestAnimationFrame(draw);
    }

    function wireWorklet() {
      state.node.port.onmessage = function (event) {
        if (event.data && event.data.type === "need" && state.playing) pump();
      };
    }

    function startScriptFallback() {
      const rate = state.audio.sampleRate;
      const size = 2048;
      const proc = state.audio.createScriptProcessor(size, 0, 2);
      proc.onaudioprocess = function (event) {
        if (!state.playing) {
          event.outputBuffer.getChannelData(0).fill(0);
          event.outputBuffer.getChannelData(1).fill(0);
          return;
        }
        const outN = event.outputBuffer.length;
        const srcN = Math.max(128, Math.round((outN * RATE) / rate));
        const pair = resample(renderBlock(state.mod, Math.min(srcN, 4096)), outN);
        event.outputBuffer.getChannelData(0).set(pair.left);
        event.outputBuffer.getChannelData(1).set(pair.right);
        pullLog();
      };
      state.scriptNode = proc;
      proc.connect(state.analyser);
    }

    async function play() {
      playBtn.disabled = true;
      try {
        await ensureModule();
        if (!state.audio) {
          const AudioCtx = window.AudioContext || window.webkitAudioContext;
          state.audio = new AudioCtx({ sampleRate: RATE });
          state.analyser = state.audio.createAnalyser();
          state.analyser.fftSize = 1024;
          try {
            await state.audio.audioWorklet.addModule(base + "worklet.js");
            state.node = new AudioWorkletNode(state.audio, "purr-worklet", {
              numberOfOutputs: 1,
              outputChannelCount: [2],
            });
            wireWorklet();
            state.node.connect(state.analyser);
          } catch (err) {
            startScriptFallback();
          }
          state.analyser.connect(state.audio.destination);
        }
        if (state.audio.state === "suspended") await state.audio.resume();
        if (!state.booted && !restart()) return;
        state.playing = true;
        playBtn.textContent = "Пауза";
        playBtn.classList.add("playing");
        setStatus(
          state.audio.sampleRate === RATE
            ? "Играет · 48 кГц, как на плате"
            : "Играет · выход " + state.audio.sampleRate + " Гц, композитор считает в 48 кГц"
        );
        pump();
        if (!state.reduce) requestAnimationFrame(draw);
      } catch (err) {
        setStatus(err && err.message ? err.message : "Не удалось запустить звук", true);
      } finally {
        playBtn.disabled = false;
      }
    }

    function pause() {
      state.playing = false;
      playBtn.textContent = "Играть";
      playBtn.classList.remove("playing");
      setStatus("Пауза. Время музыки стоит: оно идёт только вместе со звуком.");
    }

    playBtn.addEventListener("click", function () {
      if (state.playing) pause();
      else play();
    });

    vol.addEventListener("input", function () {
      if (state.mod) state.mod._purr_set_volume(Number(vol.value));
    });
    harm.addEventListener("change", function () {
      if (state.mod) state.mod._purr_set_harmony(harm.checked ? 1 : 0);
    });
    bass.addEventListener("change", function () {
      if (state.mod) state.mod._purr_set_bass(bass.checked ? 1 : 0);
    });
    arp.addEventListener("change", function () {
      if (state.mod) state.mod._purr_set_arpeggio(Number(arp.value));
    });

    violin.addEventListener("change", function () {
      if (state.mod) state.mod._purr_set_violin(violin.checked ? 1 : 0);
    });
    drums.addEventListener("change", function () {
      if (state.mod) state.mod._purr_set_drums(drums.checked ? 1 : 0);
    });

    root.querySelector("#purr-apply").addEventListener("click", function () {
      if (!state.mod || !state.audio) {
        play();
        return;
      }
      state.playing = true;
      playBtn.textContent = "Пауза";
      playBtn.classList.add("playing");
      if (restart()) pump();
    });

    root.querySelector("#purr-new").addEventListener("click", function () {
      const buf = new Uint32Array(1);
      crypto.getRandomValues(buf);
      const seed = buf[0] || 1;
      seedInput.value = seed.toString(16).toUpperCase().padStart(8, "0");
      if (!state.mod || !state.audio) {
        play();
        return;
      }
      state.playing = true;
      playBtn.textContent = "Пауза";
      playBtn.classList.add("playing");
      if (state.audio.state === "suspended") state.audio.resume();
      if (restart()) {
        pump();
        setStatus("Новый seed 0x" + seed.toString(16).toUpperCase());
      }
    });

    window.__purrKey = function (event) {
      if (event.code !== "Space") return;
      const tag = document.activeElement && document.activeElement.tagName;
      if (tag === "INPUT" || tag === "SELECT" || tag === "TEXTAREA") return;
      event.preventDefault();
      if (state.playing) pause();
      else play();
    };
    if (!window.__purrKeyBound) {
      window.__purrKeyBound = true;
      document.addEventListener("keydown", function (event) {
        if (window.__purrKey) window.__purrKey(event);
      });
    }

    ensureModule()
      .then(function () {
        setStatus("Композитор загружен. Seed по умолчанию — тот же, что в прошивке.");
      })
      .catch(function (err) {
        setStatus(err.message || "Модуль не загрузился", true);
      });
  }

  function boot() {
    const root = document.getElementById("purr");
    if (root) startUI(root);
  }

  window.PurrTuneBoot = boot;
  if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", boot);
  else boot();
})();
