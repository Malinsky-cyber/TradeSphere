/* TradeSphere Terminal — FULL working app.js (stable)
   ✅ Binance candles (real OHLC)
   ✅ Chart: Candles / Line
   ✅ SMA / EMA
   ✅ Zoom / Pan (wheel + drag)
   ✅ Cursor HUD
   ✅ Price / Equity / Cash / Pos — працює навіть без backend (fallback local)
   ✅ Якщо backend є ( /api/state, /api/account, /api/buy, /api/sell, /api/close, /api/sim, /api/history ) — буде використовувати його
*/

"use strict";

const $ = (id) => document.getElementById(id);

// =====================
// ELEMENTS (must match HTML ids)
// =====================
const el = {
  statPrice: $("statPrice"),
  statEquity: $("statEquity"),
  statCash: $("statCash"),
  statPos: $("statPos"),

  btnBuy: $("btnBuy"),
  btnSell: $("btnSell"),
  btnClose: $("btnClose"),
  btnSim: $("btnSim"),
  btnConnect: $("btnConnect"),
  btnSettings: $("btnSettings"),

  inpQty: $("inpQty"),
  inpInterval: $("inpInterval"),
  inpWindow: $("inpWindow"),

  chkCandles: $("chkCandles"),
  chkSMA: $("chkSMA"),
  chkEMA: $("chkEMA"),
  chkTrades: $("chkTrades"),

  preAccount: $("preAccount"),
  preHistory: $("preHistory"),

  cv: $("cvChart"),
  hudCursor: $("hudCursor"),
  hudRange: $("hudRange"),
  hudLast: $("hudLast"),

  chipMode: $("chipMode"),
  chipTF: $("chipTF"),

  log: $("log"),

  modal: $("modal"),
  modalBackdrop: $("modalBackdrop"),
  btnCloseModal: $("btnCloseModal"),
  btnSaveSettings: $("btnSaveSettings"),
  selTheme: $("selTheme"),
  rngGrid: $("rngGrid"),
  selAA: $("selAA"),
  btnCopyState: $("btnCopyState"),
  btnClearLog: $("btnClearLog"),
};

// =====================
// API (optional backend)
// =====================
const api = {
  state: "/api/state",
  account: "/api/account",
  history: "/api/history",
  buy: "/api/buy",
  sell: "/api/sell",
  close: "/api/close",
  sim: "/api/sim",
};

// =====================
// TIMEFRAMES (Binance intervals)
// =====================
const TF_TO_BINANCE = {
  "1m": "1m",
  "5m": "5m",
  "15m": "15m",
  "1h": "1h",
};

// =====================
// STATE
// =====================
const state = {
  // market
  timeframe: "1m",
  candles: [], // {t,o,h,l,c,v}
  lastKlinesAt: 0,

  // UI data
  lastHistory: [],
  backendOk: false,

  // local account fallback (if backend absent)
  local: {
    cash: 100000,
    equity: 100000,
    position: 0,
    avg_price: 0,
  },

  // chart config
  windowPoints: 240,
  zoom: 1.0,
  pan: 0.0,
  dragging: false,
  dragX: 0,
  dragPan0: 0,

  // settings
  grid: 55,
  aa: true,
  theme: "dark",

  // polling
  timer: null,
  intervalMs: 500,

  // render throttle
  raf: 0,
  needRender: false,
};

// =====================
// UTILS
// =====================
function nowTime() {
  const d = new Date();
  return d.toLocaleTimeString();
}

function logLine(type, msg) {
  if (!el.log) return;
  const div = document.createElement("div");
  div.className = "line";
  const t = document.createElement("span");
  t.className = "t";
  t.textContent = `[${nowTime()}]`;
  const m = document.createElement("span");
  m.className = type;
  m.textContent = msg;
  div.appendChild(t);
  div.appendChild(m);
  el.log.prepend(div);
}

function fmt2(x) {
  if (typeof x !== "number" || !isFinite(x)) return "--";
  return x.toFixed(2);
}

function clamp(x, a, b) {
  return Math.max(a, Math.min(b, x));
}

function toJSON(obj) {
  return JSON.stringify(obj, null, 2);
}

async function fetchJSON(url) {
  const r = await fetch(url, { cache: "no-store" });
  if (!r.ok) throw new Error(`${url} ${r.status}`);
  return await r.json();
}

async function post(url, body = null) {
  const opts = { method: "POST" };
  if (body != null) {
    opts.headers = { "Content-Type": "application/json" };
    opts.body = JSON.stringify(body);
  }
  const r = await fetch(url, opts);
  if (!r.ok) throw new Error(`${url} ${r.status}`);
  return true;
}

function calcSMA(arr, period) {
  const out = new Array(arr.length).fill(null);
  let sum = 0;
  for (let i = 0; i < arr.length; i++) {
    sum += arr[i];
    if (i >= period) sum -= arr[i - period];
    if (i >= period - 1) out[i] = sum / period;
  }
  return out;
}

function calcEMA(arr, period) {
  const out = new Array(arr.length).fill(null);
  const k = 2 / (period + 1);
  let ema = arr.length ? arr[0] : 0;
  if (arr.length) out[0] = ema;
  for (let i = 1; i < arr.length; i++) {
    ema = arr[i] * k + ema * (1 - k);
    out[i] = ema;
  }
  return out;
}

// =====================
// THEME / MODAL
// =====================
function setTheme(t) {
  document.body.classList.remove("theme-light", "theme-darker");
  if (t === "light") document.body.classList.add("theme-light");
  if (t === "darker") document.body.classList.add("theme-darker");
  state.theme = t;
}

function openModal() {
  if (!el.modal) return;
  el.modal.classList.remove("hidden");
}
function closeModal() {
  if (!el.modal) return;
  el.modal.classList.add("hidden");
}

function applySettingsUI() {
  if (el.selTheme) el.selTheme.value = state.theme;
  if (el.rngGrid) el.rngGrid.value = String(state.grid);
  if (el.selAA) el.selAA.value = state.aa ? "on" : "off";
}

function saveSettingsFromUI() {
  if (el.selTheme) setTheme(el.selTheme.value);
  if (el.rngGrid) state.grid = parseInt(el.rngGrid.value, 10) || 55;
  if (el.selAA) state.aa = el.selAA.value === "on";
  logLine("ok", "Settings saved");
  requestRender();
}

// =====================
// CANVAS
// =====================
function resizeCanvas() {
  if (!el.cv) return;
  const dpr = window.devicePixelRatio || 1;
  const rect = el.cv.getBoundingClientRect();
  el.cv.width = Math.floor(rect.width * dpr);
  el.cv.height = Math.floor(rect.height * dpr);
  const ctx = el.cv.getContext("2d");
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
}

function drawGrid(ctx, w, h, intensity) {
  const alpha = clamp(intensity / 100, 0, 1) * 0.35;
  ctx.strokeStyle = `rgba(148,163,184,${alpha})`;
  ctx.lineWidth = 1;

  const v = 10, g = 7;
  for (let i = 1; i < v; i++) {
    const x = (w * i) / v;
    ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, h); ctx.stroke();
  }
  for (let i = 1; i < g; i++) {
    const y = (h * i) / g;
    ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(w, y); ctx.stroke();
  }
}

function drawLineSeries(ctx, xs, ys, color, width = 2) {
  ctx.strokeStyle = color;
  ctx.lineWidth = width;
  ctx.beginPath();
  let started = false;
  for (let i = 0; i < xs.length; i++) {
    const y = ys[i];
    if (y == null || !isFinite(y)) continue;
    const x = xs[i];
    if (!started) { ctx.moveTo(x, y); started = true; }
    else ctx.lineTo(x, y);
  }
  ctx.stroke();
}

function drawCandles(ctx, candles, xOfIndex, yOfPrice, startIndex = 0) {
  for (let i = 0; i < candles.length; i++) {
    const c = candles[i];
    const idx = startIndex + i;

    const x = xOfIndex(idx);
    const bodyW = 6;

    const yo = yOfPrice(c.o);
    const yc = yOfPrice(c.c);
    const yh = yOfPrice(c.h);
    const yl = yOfPrice(c.l);

    const up = c.c >= c.o;
    ctx.strokeStyle = up ? "rgba(34,197,94,.9)" : "rgba(239,68,68,.9)";
    ctx.fillStyle   = up ? "rgba(34,197,94,.25)" : "rgba(239,68,68,.25)";
    ctx.lineWidth = 1.5;

    // wick
    ctx.beginPath();
    ctx.moveTo(x, yh);
    ctx.lineTo(x, yl);
    ctx.stroke();

    // body
    const top = Math.min(yo, yc);
    const bot = Math.max(yo, yc);
    const hh = Math.max(2, bot - top);
    ctx.fillRect(x - bodyW / 2, top, bodyW, hh);
    ctx.strokeRect(x - bodyW / 2, top, bodyW, hh);
  }
}

function drawTradeMarkers(ctx, history, dom, xOfIndex, yOfPrice, lastPrice) {
  // history: [{side, price, qty}]
  const recent = (history || []).slice(-30);
  if (!recent.length) return;

  // pin markers close to the right side
  const base = dom.end;
  for (let i = 0; i < recent.length; i++) {
    const t = recent[i];
    const x = xOfIndex(base - (recent.length - 1 - i) * 2);
    const y = yOfPrice((t && isFinite(t.price)) ? t.price : lastPrice);
    const side = String(t.side || "").toUpperCase();
    const isBuy = side.includes("BUY");

    ctx.fillStyle = isBuy ? "rgba(34,197,94,.95)" : "rgba(239,68,68,.95)";
    ctx.strokeStyle = "rgba(2,6,23,.9)";
    ctx.lineWidth = 2;

    ctx.beginPath();
    ctx.arc(x, y, 5, 0, Math.PI * 2);
    ctx.fill();
    ctx.stroke();
  }
}

function computeDomain(n) {
  const win = clamp(state.windowPoints, 50, 2000);
  const zoomed = Math.floor(win / clamp(state.zoom, 0.5, 8.0));
  const view = clamp(zoomed, 30, n);

  const end = n - 1 - Math.floor(state.pan);
  const start = clamp(end - view + 1, 0, n - 1);
  const s = Math.max(0, start);
  const e = Math.max(s, Math.min(n - 1, end));
  return { start: s, end: e, count: (e - s + 1) };
}

function requestRender() {
  state.needRender = true;
  if (state.raf) return;
  state.raf = requestAnimationFrame(() => {
    state.raf = 0;
    if (state.needRender) {
      state.needRender = false;
      renderChart();
    }
  });
}

// =====================
// RENDER
// =====================
function renderChart() {
  if (!el.cv) return;
  const rect = el.cv.getBoundingClientRect();
  const w = rect.width;
  const h = rect.height;
  if (!w || !h) return;

  const ctx = el.cv.getContext("2d", { alpha: true, desynchronized: true });
  ctx.imageSmoothingEnabled = !!state.aa;

  ctx.clearRect(0, 0, w, h);

  const allCandles = state.candles;
  const n = allCandles.length;
  if (n < 2) {
    if (el.hudRange) el.hudRange.textContent = `-- / --`;
    if (el.hudLast) el.hudLast.textContent = `--`;
    return;
  }

  const dom = computeDomain(n);
  const visible = allCandles.slice(dom.start, dom.end + 1);
  if (!visible.length) return;

  // min/max for scale
  let mn = Infinity, mx = -Infinity;
  for (const c of visible) {
    if (c.l < mn) mn = c.l;
    if (c.h > mx) mx = c.h;
  }
  if (!isFinite(mn) || !isFinite(mx) || mx <= 0) return;

  const pad = Math.max(0.5, (mx - mn) * 0.12);
  const minP = mn - pad;
  const maxP = mx + pad;

  // xOf працює ТІЛЬКИ з candle-індексами (dom.start..dom.end)
  const xOf = (i) => {
    if (i < dom.start) i = dom.start;
    if (i > dom.end) i = dom.end;
    const span = Math.max(1, dom.end - dom.start);
    const t = (i - dom.start) / span;
    return t * w;
  };

  const yOf = (p) => {
    const t = (p - minP) / Math.max(1e-9, (maxP - minP));
    return h - t * h;
  };

  drawGrid(ctx, w, h, state.grid);

  // draw candles or line
  if (el.chkCandles && el.chkCandles.checked) {
    drawCandles(ctx, visible, xOf, yOf, dom.start);
  } else {
    const xs = [], ys = [];
    for (let i = dom.start; i <= dom.end; i++) {
      const c = allCandles[i];
      if (!c) continue;
      xs.push(xOf(i));
      ys.push(yOf(c.c));
    }
    drawLineSeries(ctx, xs, ys, "rgba(56,189,248,.95)", 2.2);
  }

  // indicators on CLOSE
  const closes = allCandles.map(c => c.c);

  if (el.chkSMA && el.chkSMA.checked && closes.length > 20) {
    const sma = calcSMA(closes, 14);
    const xs = [], ys = [];
    for (let i = dom.start; i <= dom.end; i++) {
      const v = sma[i];
      xs.push(xOf(i));
      ys.push(v == null ? null : yOf(v));
    }
    drawLineSeries(ctx, xs, ys, "rgba(245,158,11,.9)", 1.8);
  }

  if (el.chkEMA && el.chkEMA.checked && closes.length > 20) {
    const ema = calcEMA(closes, 21);
    const xs = [], ys = [];
    for (let i = dom.start; i <= dom.end; i++) {
      const v = ema[i];
      xs.push(xOf(i));
      ys.push(v == null ? null : yOf(v));
    }
    drawLineSeries(ctx, xs, ys, "rgba(34,197,94,.85)", 1.6);
  }

  // trade markers
  const last = allCandles[n - 1].c;
  if (el.chkTrades && el.chkTrades.checked) {
    drawTradeMarkers(ctx, state.lastHistory, dom, xOf, yOf, last);
  }

  // HUD
  if (el.hudLast) el.hudLast.textContent = fmt2(last);
  if (el.hudRange) el.hudRange.textContent = `${fmt2(mn)} / ${fmt2(mx)}`;
}

// =====================
// BINANCE (REAL OHLC)
// =====================
const MARKET = {
  symbol: "BTCUSDT",
  limit: 240,
};

async function fetchKlines() {
  const interval = TF_TO_BINANCE[state.timeframe] || "1m";
  const url =
    `https://api.binance.com/api/v3/klines` +
    `?symbol=${encodeURIComponent(MARKET.symbol)}` +
    `&interval=${encodeURIComponent(interval)}` +
    `&limit=${MARKET.limit}`;

  const r = await fetch(url, { cache: "no-store" });
  if (!r.ok) throw new Error("Binance klines error");
  const raw = await r.json();

  return raw.map(k => ({
    t: Number(k[0]),
    o: Number(k[1]),
    h: Number(k[2]),
    l: Number(k[3]),
    c: Number(k[4]),
    v: Number(k[5]),
  }));
}

async function refreshCandlesIfNeeded() {
  const now = Date.now();
  // не частіше ніж раз на 1000мс (щоб не грузити браузер)
  if (now - state.lastKlinesAt < 1000) return;

  const cs = await fetchKlines();
  state.candles = cs;
  state.lastKlinesAt = now;

  // онови Price одразу по Binance (щоб не було "--")
  const last = cs.length ? cs[cs.length - 1].c : NaN;
  if (el.statPrice) el.statPrice.textContent = fmt2(last);
}

// =====================
// BACKEND (OPTIONAL)
// =====================
async function tryBackend() {
  // якщо backend відсутній — просто не падаємо
  try {
    const s = await fetchJSON(api.state);
    state.backendOk = true;
    return s;
  } catch {
    state.backendOk = false;
    return null;
  }
}

function updateAccountUI(acc) {
  if (!acc) return;

  if (el.statEquity) el.statEquity.textContent = fmt2(acc.equity);
  if (el.statCash) el.statCash.textContent = fmt2(acc.cash);
  if (el.statPos) {
    const pos = acc.position ?? 0;
    const ap = acc.avg_price ?? 0;
    el.statPos.textContent = `${pos} @ ${fmt2(ap)}`;
  }
  if (el.preAccount) {
    el.preAccount.innerHTML =
      `Cash: <b>${fmt2(acc.cash)}</b><br>` +
      `Equity: <b>${fmt2(acc.equity)}</b><br>` +
      `Position: <b>${acc.position ?? 0}</b><br>` +
      `Avg price: <b>${fmt2(acc.avg_price ?? 0)}</b>`;
  }
}

function recomputeLocalEquity(lastPrice) {
  const L = state.local;
  const pos = L.position;
  const cash = L.cash;
  const equity = cash + pos * lastPrice;
  L.equity = equity;
}

function localBuy(qty, price) {
  const L = state.local;
  qty = Math.max(1, qty | 0);

  // average price update
  const oldPos = L.position;
  const newPos = oldPos + qty;

  // spending
  L.cash -= qty * price;

  if (newPos === 0) {
    L.avg_price = 0;
  } else {
    const oldCost = oldPos * (L.avg_price || 0);
    const newCost = oldCost + qty * price;
    L.avg_price = newCost / newPos;
  }

  L.position = newPos;
  recomputeLocalEquity(price);
}

function localSell(qty, price) {
  const L = state.local;
  qty = Math.max(1, qty | 0);

  const sellQty = Math.min(qty, L.position);
  L.cash += sellQty * price;
  L.position -= sellQty;

  if (L.position <= 0) {
    L.position = 0;
    L.avg_price = 0;
  }
  recomputeLocalEquity(price);
}

function localClose(price) {
  const L = state.local;
  if (L.position > 0) {
    L.cash += L.position * price;
  }
  L.position = 0;
  L.avg_price = 0;
  recomputeLocalEquity(price);
}

// =====================
// MAIN LOOP
// =====================
async function refreshAll() {
  try {
    // 1) market
    await refreshCandlesIfNeeded();

    const last = state.candles.length ? state.candles[state.candles.length - 1].c : NaN;

    // 2) backend (optional)
    const s = await tryBackend();

    if (s && isFinite(s.equity)) {
      // backend has state
      if (el.statEquity) el.statEquity.textContent = fmt2(s.equity);
      if (el.statCash) el.statCash.textContent = fmt2(s.cash);
    } else {
      // fallback local
      if (isFinite(last)) recomputeLocalEquity(last);
      updateAccountUI(state.local);
    }

    // account endpoint (optional)
    if (state.backendOk) {
      try {
        const a = await fetchJSON(api.account);
        updateAccountUI(a);
      } catch {
        // ignore
      }

      // history endpoint (optional)
      try {
        const h = await fetchJSON(api.history);
        state.lastHistory = Array.isArray(h) ? h : [];
        if (el.preHistory) {
          el.preHistory.innerHTML = state.lastHistory.slice(-20).map(t =>
            `${String(t.side || "").padEnd(4)} x${t.qty ?? ""} @ ${fmt2(Number(t.price))}`
          ).join("<br>");
        }
      } catch {
        state.lastHistory = [];
        if (el.preHistory) el.preHistory.textContent = "history endpoint missing";
      }
    } else {
      // local history just show last 10
      if (el.preHistory) {
        el.preHistory.innerHTML = state.lastHistory.slice(-20).map(t =>
          `${String(t.side || "").padEnd(4)} x${t.qty ?? ""} @ ${fmt2(Number(t.price))}`
        ).join("<br>") || "—";
      }
    }

    // 3) render
    requestRender();

  } catch (err) {
    console.error(err);
    logLine("bad", `Fetch error: ${err.message || err}`);
  }
}

function startPolling() {
  stopPolling();
  if (el.chipMode) el.chipMode.textContent = "polling";
  state.intervalMs = clamp(parseInt(el.inpInterval?.value, 10) || 500, 200, 5000);
  if (el.chipTF) el.chipTF.textContent = `~${state.intervalMs}ms`;
  state.timer = setInterval(refreshAll, state.intervalMs);
  refreshAll();
}

function stopPolling() {
  if (state.timer) {
    clearInterval(state.timer);
    state.timer = null;
  }
}

// =====================
// UI BINDINGS
// =====================
function setWindowPoints() {
  state.windowPoints = clamp(parseInt(el.inpWindow?.value, 10) || 240, 50, 2000);
  requestRender();
}

function bindUI() {
  // buttons (BUY/SELL/CLOSE/SIM)
  if (el.btnBuy) {
    el.btnBuy.addEventListener("click", async () => {
      const q = clamp(parseInt(el.inpQty?.value, 10) || 1, 1, 1_000_000);
      const last = state.candles.length ? state.candles[state.candles.length - 1].c : NaN;

      if (state.backendOk) {
        try {
          await post(api.buy, { qty: q });
          logLine("ok", `BUY x${q}`);
        } catch (e) {
          logLine("bad", e.message);
        }
      } else {
        if (isFinite(last)) {
          localBuy(q, last);
          state.lastHistory.push({ side: "BUY", qty: q, price: last });
          logLine("ok", `BUY(local) x${q} @ ${fmt2(last)}`);
        }
      }
      refreshAll();
    });
  }

  if (el.btnSell) {
    el.btnSell.addEventListener("click", async () => {
      const q = clamp(parseInt(el.inpQty?.value, 10) || 1, 1, 1_000_000);
      const last = state.candles.length ? state.candles[state.candles.length - 1].c : NaN;

      if (state.backendOk) {
        try {
          await post(api.sell, { qty: q });
          logLine("warn", `SELL x${q}`);
        } catch (e) {
          logLine("bad", e.message);
        }
      } else {
        if (isFinite(last)) {
          localSell(q, last);
          state.lastHistory.push({ side: "SELL", qty: q, price: last });
          logLine("warn", `SELL(local) x${q} @ ${fmt2(last)}`);
        }
      }
      refreshAll();
    });
  }

  if (el.btnClose) {
    el.btnClose.addEventListener("click", async () => {
      const last = state.candles.length ? state.candles[state.candles.length - 1].c : NaN;

      if (state.backendOk) {
        try {
          await post(api.close);
          logLine("ok", "CLOSE");
        } catch (e) {
          logLine("bad", e.message);
        }
      } else {
        if (isFinite(last)) {
          localClose(last);
          state.lastHistory.push({ side: "CLOSE", qty: 0, price: last });
          logLine("ok", `CLOSE(local) @ ${fmt2(last)}`);
        }
      }
      refreshAll();
    });
  }

  if (el.btnSim) {
    el.btnSim.addEventListener("click", async () => {
      if (state.backendOk) {
        try {
          await post(api.sim);
          logLine("ok", "Sim +10");
        } catch (e) {
          logLine("bad", e.message);
        }
      } else {
        logLine("ok", "Sim(local) (backend OFF)");
      }
      refreshAll();
    });
  }

  // connect/settings
  if (el.btnSettings) el.btnSettings.addEventListener("click", () => { applySettingsUI(); openModal(); });
  if (el.modalBackdrop) el.modalBackdrop.addEventListener("click", closeModal);
  if (el.btnCloseModal) el.btnCloseModal.addEventListener("click", closeModal);
  if (el.btnSaveSettings) el.btnSaveSettings.addEventListener("click", () => { saveSettingsFromUI(); closeModal(); });

  if (el.btnCopyState) {
    el.btnCopyState.addEventListener("click", async () => {
      try {
        const payload = state.backendOk ? (await fetchJSON(api.state)) : state.local;
        await navigator.clipboard.writeText(toJSON(payload));
        logLine("ok", "State JSON copied");
      } catch {
        logLine("bad", "Clipboard blocked");
      }
    });
  }

  if (el.btnClearLog) {
    el.btnClearLog.addEventListener("click", () => {
      if (el.log) el.log.innerHTML = "";
    });
  }

  // inputs
  if (el.inpInterval) el.inpInterval.addEventListener("change", startPolling);
  if (el.inpWindow) el.inpWindow.addEventListener("change", setWindowPoints);

  // hotkeys
  window.addEventListener("keydown", (ev) => {
    if (ev.target && ["INPUT", "SELECT", "TEXTAREA"].includes(ev.target.tagName)) return;
    if (ev.key === "b" || ev.key === "B") el.btnBuy && el.btnBuy.click();
    if (ev.key === "n" || ev.key === "N") el.btnSell && el.btnSell.click();
    if (ev.key === "s" || ev.key === "S") el.btnSettings && el.btnSettings.click();
  });

  // toggles
  if (el.chkCandles) el.chkCandles.addEventListener("change", requestRender);
  if (el.chkSMA) el.chkSMA.addEventListener("change", requestRender);
  if (el.chkEMA) el.chkEMA.addEventListener("change", requestRender);
  if (el.chkTrades) el.chkTrades.addEventListener("change", requestRender);

  // chart interactions
  if (el.cv) {
    el.cv.addEventListener("wheel", (ev) => {
      ev.preventDefault();
      const dir = Math.sign(ev.deltaY);
      const factor = dir > 0 ? 0.92 : 1.08;
      state.zoom = clamp(state.zoom * factor, 0.5, 8.0);
      requestRender();
    }, { passive: false });

    el.cv.addEventListener("mousedown", (ev) => {
      state.dragging = true;
      state.dragX = ev.clientX;
      state.dragPan0 = state.pan;
    });

    window.addEventListener("mouseup", () => {
      state.dragging = false;
    });

    // mousemove: cursor + drag pan (throttled via requestRender)
    window.addEventListener("mousemove", (ev) => {
      const rect = el.cv.getBoundingClientRect();
      if (!rect.width) return;

      const x = clamp(ev.clientX - rect.left, 0, rect.width);

      // cursor on candles domain
      const n = state.candles.length;
      if (n > 0) {
        const dom = computeDomain(n);
        const span = Math.max(1, dom.end - dom.start);
        const idx = dom.start + Math.round((x / rect.width) * span);
        const c = state.candles[clamp(idx, 0, n - 1)];
        if (c && el.hudCursor) el.hudCursor.textContent = `${idx} → ${fmt2(c.c)}`;
      }

      if (!state.dragging) return;

      const dx = ev.clientX - state.dragX;
      const pts = Math.round(dx / 6);
      const n2 = state.candles.length;
      state.pan = clamp(state.dragPan0 - pts, 0, Math.max(0, n2 - 30));
      requestRender();
    });
  }

  // timeframe buttons: data-tf="1m|5m|15m|1h"
  document.querySelectorAll("[data-tf]").forEach(btn => {
    btn.addEventListener("click", () => {
      const tf = btn.dataset.tf;
      if (!TF_TO_BINANCE[tf]) return;
      state.timeframe = tf;

      // highlight
      document.querySelectorAll("[data-tf]").forEach(b => b.classList.remove("active"));
      btn.classList.add("active");

      // reset pan/zoom for clean view
      state.pan = 0;
      state.zoom = 1.0;

      // force reload candles
      state.lastKlinesAt = 0;
      refreshAll();
    });
  });
}

// =====================
// INIT
// =====================
function init() {
  resizeCanvas();
  window.addEventListener("resize", () => {
    resizeCanvas();
    requestRender();
  });

  // default theme
  setTheme("dark");

  // defaults
  if (el.inpWindow && !el.inpWindow.value) el.inpWindow.value = String(state.windowPoints);
  if (el.inpInterval && !el.inpInterval.value) el.inpInterval.value = String(state.intervalMs);

  bindUI();

  // start
  if (el.chipMode) el.chipMode.textContent = "polling";
  if (el.chipTF) el.chipTF.textContent = `~${state.intervalMs}ms`;

  logLine("ok", "Terminal started");
  startPolling();
}

init();
