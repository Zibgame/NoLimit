"use strict";
(() => {
 const canvas = document.querySelector("#matrix");
 const control = document.querySelector("#effects-mode");
 const ctx = canvas.getContext("2d", { alpha: true });
 const reducedMotion = matchMedia("(prefers-reduced-motion: reduce)");
 const glyphs = Array.from("01010123456789ABCDEF数据系统网络核心连接信号アイウエオカキクケコサシスセソ");
 const modes = new Set(["full", "reduced", "off"]);
 let preference, streams = [], width, height, frame = 0, last = 0;
 try { preference = localStorage.getItem("nolimit.visualEffects"); } catch {}
 control.value = modes.has(preference) ? preference : reducedMotion.matches ? "off" : "reduced";

 function resize() {
  const scale = Math.min(devicePixelRatio, 1.25, 1920 / innerWidth);
  width = innerWidth;
  height = innerHeight;
  canvas.width = Math.round(width * scale);
  canvas.height = Math.round(height * scale);
  ctx.setTransform(scale, 0, 0, scale, 0, 0);
  ctx.font = "13px Consolas, monospace";
  const spacing = control.value === "full" ? 22 : 42;
  streams = Array.from({ length: Math.min(95, Math.ceil(width / spacing)) }, (_, i) => ({
   x: i * spacing + Math.random() * 12,
   y: Math.random() * height,
   speed: 28 + Math.random() * 108,
   length: 5 + Math.floor(Math.random() * (control.value === "full" ? 16 : 8)),
   offset: Math.floor(Math.random() * glyphs.length),
  }));
 }

 function draw(now) {
  frame = requestAnimationFrame(draw);
  const interval = control.value === "full" ? 1000 / 28 : 1000 / 22;
  if (now - last < interval) return;
  const seconds = Math.min((now - last) / 1000, .1);
  last = now;
  ctx.clearRect(0, 0, width, height);
  for (const stream of streams) {
   stream.y += stream.speed * seconds;
   if (stream.y > height + stream.length * 15) stream.y = -Math.random() * 240;
   const cell = Math.floor(stream.y / 15);
   for (let i = 0; i < stream.length; i++) {
    const y = (cell - i) * 15;
    if (y < 0 || y > height + 15) continue;
    const glyph = ((stream.offset + cell - i * 7) % glyphs.length + glyphs.length) % glyphs.length;
    ctx.globalAlpha = i === 0 ? .33 : .16 * (1 - i / stream.length);
    ctx.fillStyle = i === 0 ? "#a0dfff" : "#478edc";
    ctx.fillText(glyphs[glyph], stream.x, y);
   }
  }
  ctx.globalAlpha = 1;
 }

 function sync() {
  cancelAnimationFrame(frame);
  frame = 0;
  const mode = reducedMotion.matches ? "off" : control.value;
  document.documentElement.dataset.effects = mode;
  canvas.hidden = mode === "off";
  if (!ctx || document.hidden || mode === "off") return;
  resize();
  last = performance.now();
  frame = requestAnimationFrame(draw);
 }

 control.addEventListener("change", () => {
  try { localStorage.setItem("nolimit.visualEffects", control.value); } catch {}
  sync();
 });
 reducedMotion.addEventListener("change", sync);
 document.addEventListener("visibilitychange", sync);
 window.addEventListener("resize", () => { if (frame) resize(); });
 window.addEventListener("pagehide", () => { cancelAnimationFrame(frame); frame = 0; });
 window.addEventListener("pageshow", sync);
 sync();
})();
