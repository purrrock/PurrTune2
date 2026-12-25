// Проверка собранного docs/purrtune.js в Node: модуль загружается, играет и не молчит.
"use strict";

const path = require("path");
const createPurrTune = require(path.join(__dirname, "..", "docs", "purrtune.js"));

createPurrTune().then((mod) => {
  mod._purr_init(0x50555252, 1, 1, 2, 48);
  let peak = 0;
  for (let block = 0; block < 200; block++) {
    mod._purr_render(2048);
    const start = mod._purr_samples() >> 2;
    for (let i = 0; i < 4096; i++) {
      peak = Math.max(peak, Math.abs(mod.HEAPF32[start + i]));
    }
  }
  const log = mod.UTF8ToString(mod._purr_log_take());
  const underruns = mod._purr_underruns();
  console.log("peak", peak.toFixed(4), "time", mod._purr_time_ms(), "ms", "underruns", underruns);
  if (peak < 0.01 || underruns !== 0 || !log.includes("--- bar")) {
    console.error("smoke test failed");
    process.exit(1);
  }
});
