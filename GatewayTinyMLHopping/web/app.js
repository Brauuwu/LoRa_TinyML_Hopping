/* ── LoRa 433 MHz RF Mission Control — Evaluation Dashboard (1000 Pkts) ─── */

const MAX_PACKETS_TARGET = 1000;
const SCOPE_MAX_POINTS = 60;

let g_currentSessionName = "";
let g_isSessionInputFocused = false;
let g_logFilter = "ALL";
let g_lastEvents = [];

// Real-time Canvas Oscilloscope History
const g_scopePoints = []; // { time, node, chIdx (0..2), rssi, snr, pktId }
const g_seenEventKeys = new Set();

const NODE_COLORS = {
  A: "#00e5ff",
  B: "#10f0a0",
  C: "#ffb020"
};

function formatUptime(seconds) {
  const h = Math.floor(seconds / 3600);
  const m = Math.floor((seconds % 3600) / 60);
  const s = seconds % 60;
  return [h, m, s].map(v => v < 10 ? "0" + v : v).join(":");
}

function getSignalBarsClass(rssi) {
  if (rssi >= -75) return "level-4";
  if (rssi >= -95) return "level-3";
  if (rssi >= -110) return "level-2";
  return "level-1";
}

function freqToChannelIndex(freq) {
  const f = Number(freq);
  if (Math.abs(f - 433.175) < 0.05) return 0;
  if (Math.abs(f - 433.375) < 0.05) return 1;
  if (Math.abs(f - 433.575) < 0.05) return 2;
  return 0;
}

function showToast(message, type = "info") {
  const container = document.getElementById("toast-container");
  if (!container) return;

  const toast = document.createElement("div");
  toast.className = `toast ${type}`;
  toast.textContent = message;
  container.appendChild(toast);

  setTimeout(() => {
    toast.style.opacity = "0";
    toast.style.transform = "translateX(100%)";
    setTimeout(() => toast.remove(), 260);
  }, 3400);
}

// ── Polling /api/status ───────────────────────────────────────────────────
async function fetchGatewayStatus() {
  try {
    const res = await fetch("/api/status", { cache: "no-store" });
    if (!res.ok) throw new Error(`HTTP ${res.status}`);
    const data = await res.json();
    renderDashboard(data);
  } catch (err) {
    const txt = document.getElementById("gw-status-text");
    const pill = document.getElementById("gw-status-pill");
    if (txt) txt.textContent = "DISCONNECTED";
    if (pill) pill.className = "status-pill status-offline";
  }
}

// ── Render Dashboard ──────────────────────────────────────────────────────
function renderDashboard(data) {
  const txt = document.getElementById("gw-status-text");
  const pill = document.getElementById("gw-status-pill");
  if (txt) txt.textContent = "GATEWAY ONLINE";
  if (pill) pill.className = "status-pill status-online";

  document.getElementById("gw-uptime").textContent = formatUptime(data.gateway.uptime_sec || 0);

  if (data.gateway.session_name) {
    g_currentSessionName = data.gateway.session_name;
    const sessionInput = document.getElementById("session-name-input");
    if (!g_isSessionInputFocused && sessionInput) {
      sessionInput.value = g_currentSessionName;
    }
    document.getElementById("path-csv").textContent = `csv/${g_currentSessionName}.csv`;
    document.getElementById("path-txt").textContent = `logs/${g_currentSessionName}.txt`;
  }

  const elTotal = document.getElementById("stat-total-packets");
  if (elTotal) elTotal.textContent = data.gateway.total_packets || 0;

  // PDR Trung Bình: tính toán chuẩn xác từ danh sách các node
  let totalRx = 0;
  let totalExp = 0;
  if (data.nodes && Array.isArray(data.nodes)) {
    data.nodes.forEach(n => {
      const rx = n.packets || 0;
      let exp = (n.expected && n.expected <= MAX_PACKETS_TARGET && n.expected >= rx)
        ? n.expected
        : (rx >= 100 || n.state === "FINISHED" ? MAX_PACKETS_TARGET : Math.max(rx, 1));
      totalRx += rx;
      totalExp += exp;
    });
  }
  const calcAvgPdr = (totalExp > 0) ? Math.min(100.0, (totalRx / totalExp) * 100.0) : Number(data.gateway.avg_pdr || 0);
  const elAvgPdr = document.getElementById("stat-avg-pdr");
  if (elAvgPdr) elAvgPdr.textContent = `${calcAvgPdr.toFixed(1)}%`;
  const elCtrl = document.getElementById("stat-control-packets");
  if (elCtrl) elCtrl.textContent = data.gateway.control_packets || 0;
  const elCrc = document.getElementById("stat-crc-errors");
  if (elCrc) elCrc.textContent = data.gateway.total_crc_errors || 0;

  // Channel Spectrum Distribution Bars
  if (data.gateway.channels && data.gateway.channels.length >= 3) {
    const counts = [
      data.gateway.channels[0].packets || 0,
      data.gateway.channels[1].packets || 0,
      data.gateway.channels[2].packets || 0
    ];
    const total = counts[0] + counts[1] + counts[2];
    for (let i = 0; i < 3; i++) {
      const pct = total > 0 ? (counts[i] * 100) / total : 0;
      const elCount = document.getElementById(`ch${i + 1}-pkts`);
      const elBar = document.getElementById(`bar-ch${i + 1}`);
      if (elCount) elCount.textContent = `${counts[i]} gói (${pct.toFixed(1)}%)`;
      if (elBar) elBar.style.width = `${pct.toFixed(1)}%`;
    }
  }

  // Active channels in header spectrum pills
  const activeChannels = new Set();
  if (data.nodes) {
    data.nodes.forEach(node => {
      const id = node.id;
      if (node.online && node.state === "TX") {
        activeChannels.add(node.channel_id || 1);
      }

      const statusBadge = document.getElementById(`badge-status-${id}`);
      if (statusBadge) {
        statusBadge.className = node.online ? "node-status-badge online" : "node-status-badge offline";
        statusBadge.querySelector(".status-text").textContent = node.online ? "ONLINE" : "OFFLINE";
      }

      const statePill = document.getElementById(`state-pill-${id}`);
      if (statePill) {
        let text = "CHỜ LỆNH";
        let cls = "node-state-pill";
        if (node.state === "TX") {
          text = "ĐANG PHÁT";
          cls = "node-state-pill tx";
        } else if (node.state === "FINISHED" || node.state === "DONE") {
          text = "HOÀN THÀNH";
          cls = "node-state-pill done";
        }
        statePill.textContent = text;
        statePill.className = cls;
      }

      const freqElem = document.getElementById(`freq-${id}`);
      if (freqElem) {
        freqElem.textContent = `${Number(node.frequency).toFixed(3)} MHz (CH${node.channel_id || 1})`;
      }

      const selectElem = document.getElementById(`select-freq-${id}`);
      if (selectElem && document.activeElement !== selectElem && node.frequency) {
        const currentFreqVal = Number(node.frequency).toFixed(3);
        for (let i = 0; i < selectElem.options.length; i++) {
          if (Math.abs(parseFloat(selectElem.options[i].value) - parseFloat(currentFreqVal)) < 0.05) {
            selectElem.selectedIndex = i;
            break;
          }
        }
      }

      const rssiElem = document.getElementById(`rssi-${id}`);
      const barsElem = document.getElementById(`sig-bars-${id}`);
      if (rssiElem) {
        if (node.online && node.rssi > -150) {
          rssiElem.textContent = `${node.rssi} dBm`;
          if (barsElem) barsElem.className = `signal-bars ${getSignalBarsClass(node.rssi)}`;
        } else {
          rssiElem.textContent = "-- dBm";
          if (barsElem) barsElem.className = "signal-bars";
        }
      }

      const snrElem = document.getElementById(`snr-${id}`);
      if (snrElem) {
        snrElem.textContent = (node.online && node.rssi > -150) ? `${Number(node.snr).toFixed(1)} dB` : "-- dB";
      }

      const pkts = node.packets || 0;
      const fcntElem = document.getElementById(`fcnt-${id}`);
      if (fcntElem) fcntElem.textContent = node.fcnt !== undefined ? node.fcnt : 0;
      let pdr = Number(node.pdr || 0);
      // Lọc bỏ lỗi khi maxPacketId từ gateway bị nhảy vọt do nhiễu bit
      if (node.expected && (node.expected > MAX_PACKETS_TARGET || (pdr < 20.0 && pkts >= 100))) {
        pdr = Math.min(100.0, (pkts / MAX_PACKETS_TARGET) * 100.0);
      }
      const pktsElem = document.getElementById(`pkts-${id}`);
      if (pktsElem) {
        pktsElem.textContent = `${pkts} / ${MAX_PACKETS_TARGET} (${pdr.toFixed(1)}%)`;
      }
      const progElem = document.getElementById(`prog-${id}`);
      if (progElem) {
        const pct = Math.min(100, (pkts * 100) / MAX_PACKETS_TARGET);
        progElem.style.width = `${pct.toFixed(1)}%`;
      }

      const otaBadge = document.getElementById(`ota-badge-${id}`);
      if (otaBadge) {
        if (node.cfg_confirmed || node.state === "TX") {
          otaBadge.className = "ota-badge stable";
          otaBadge.textContent = "ỔN ĐỊNH ✓";
        } else {
          otaBadge.className = "ota-badge pending";
          otaBadge.textContent = "CHỜ XÁC NHẬN ⏳";
        }
      }

      const payloadBadge = document.getElementById(`payload-badge-${id}`);
      if (payloadBadge) {
        const sz = node.payload_size || 0;
        payloadBadge.className = "payload-badge stable";
        payloadBadge.textContent = (sz === 0) ? "Auto" : `${sz}B`;
      }
      const selectPayload = document.getElementById(`select-payload-${id}`);
      if (selectPayload && document.activeElement !== selectPayload && node.payload_size !== undefined) {
        selectPayload.value = String(node.payload_size || 0);
      }

      const modeBadge = document.getElementById(`mode-badge-${id}`);
      if (modeBadge && node.hopping_mode) {
        const m = String(node.hopping_mode).toUpperCase();
        modeBadge.className = (m === "TINYML") ? "payload-badge stable" : "payload-badge pending";
        modeBadge.textContent = (m === "TINYML") ? "TinyML" : "Random";
      }
      const selectMode = document.getElementById(`select-mode-${id}`);
      if (selectMode && document.activeElement !== selectMode && node.hopping_mode) {
        selectMode.value = String(node.hopping_mode).toUpperCase();
      }
    });
  }

  for (let ch = 1; ch <= 3; ch++) {
    const hdrPill = document.getElementById(`hdr-ch${ch}`);
    if (hdrPill) {
      hdrPill.className = activeChannels.has(ch) ? "spec-pill active" : "spec-pill";
    }
  }

  // Feed new DATA events into Oscilloscope Canvas & Terminal
  if (data.recent_events) {
    g_lastEvents = data.recent_events;
    ingestScopeEvents(data.recent_events);
    renderTerminal(data.recent_events);
  }
}

// ── Scope History & Canvas Rendering ──────────────────────────────────────
function ingestScopeEvents(events) {
  let added = false;
  events.forEach(ev => {
    if (ev.type !== "DATA") return;
    const key = `${ev.time}_${ev.node}_${ev.pkt_id}_${ev.freq}`;
    if (g_seenEventKeys.has(key)) return;
    g_seenEventKeys.add(key);
    if (g_seenEventKeys.size > 400) {
      const first = g_seenEventKeys.values().next().value;
      g_seenEventKeys.delete(first);
    }

    g_scopePoints.push({
      time: ev.time,
      node: ev.node,
      chIdx: freqToChannelIndex(ev.freq),
      rssi: Number(ev.rssi),
      snr: Number(ev.snr),
      pktId: ev.pkt_id
    });
    if (g_scopePoints.length > SCOPE_MAX_POINTS) {
      g_scopePoints.shift();
    }
    added = true;
  });

  if (added || g_scopePoints.length === 0) {
    drawScopeCanvas();
  }
}

function resetScopeHistory() {
  g_scopePoints.length = 0;
  g_seenEventKeys.clear();
  drawScopeCanvas();
  showToast("Đã làm mới biểu đồ dao động ký RF.", "info");
}

function drawScopeCanvas() {
  const canvas = document.getElementById("rf-telemetry-canvas");
  if (!canvas) return;

  const dpr = window.devicePixelRatio || 1;
  const rect = canvas.getBoundingClientRect();
  if (rect.width === 0 || rect.height === 0) return;

  canvas.width = Math.floor(rect.width * dpr);
  canvas.height = Math.floor(rect.height * dpr);
  const ctx = canvas.getContext("2d");
  ctx.scale(dpr, dpr);

  const W = rect.width;
  const H = rect.height;
  const padL = 78;
  const padR = 16;
  const plotW = W - padL - padR;

  // Split vertically: Top = Channel Hopping Lanes, Bottom = RSSI Waveform
  const hopTop = 14;
  const hopH = 82;
  const rssiTop = 114;
  const rssiH = H - rssiTop - 18;

  ctx.clearRect(0, 0, W, H);
  ctx.font = "11px 'JetBrains Mono', monospace";

  // 1. Top Panel: Channel Hopping Lanes (CH3, CH2, CH1)
  const chLabels = ["CH3 433.575", "CH2 433.375", "CH1 433.175"];
  for (let lane = 0; lane < 3; lane++) {
    const y = hopTop + (lane + 0.5) * (hopH / 3);
    ctx.strokeStyle = "rgba(39, 58, 82, 0.55)";
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(padL, y);
    ctx.lineTo(W - padR, y);
    ctx.stroke();

    ctx.fillStyle = "#8ea3ba";
    ctx.textAlign = "right";
    ctx.textBaseline = "middle";
    ctx.fillText(chLabels[lane], padL - 10, y);
  }

  // Divider
  ctx.strokeStyle = "#1b2838";
  ctx.beginPath();
  ctx.moveTo(padL, rssiTop - 10);
  ctx.lineTo(W - padR, rssiTop - 10);
  ctx.stroke();

  // 2. Bottom Panel: RSSI Grid (-30 to -130 dBm)
  const rssiLevels = [-30, -60, -90, -120];
  const rssiY = (val) => {
    const clamped = Math.max(-130, Math.min(-25, val));
    return rssiTop + (( -25 - clamped ) / 105) * rssiH;
  };

  rssiLevels.forEach(lvl => {
    const y = rssiY(lvl);
    ctx.strokeStyle = "rgba(39, 58, 82, 0.45)";
    ctx.beginPath();
    ctx.moveTo(padL, y);
    ctx.lineTo(W - padR, y);
    ctx.stroke();

    ctx.fillStyle = "#566b82";
    ctx.textAlign = "right";
    ctx.textBaseline = "middle";
    ctx.fillText(`${lvl} dBm`, padL - 10, y);
  });

  if (g_scopePoints.length === 0) {
    ctx.fillStyle = "#566b82";
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    ctx.fillText("Chờ dữ liệu gói tin LoRa (DATA) từ Gateway...", padL + plotW / 2, H / 2);
    return;
  }

  const n = g_scopePoints.length;
  const xAt = (idx) => {
    if (n <= 1) return padL + plotW * 0.5;
    return padL + (idx / (SCOPE_MAX_POINTS - 1)) * plotW;
  };

  // Draw per-node Channel Hopping step lines & RSSI traces
  ["A", "B", "C"].forEach(nodeId => {
    const color = NODE_COLORS[nodeId];
    const pts = [];
    g_scopePoints.forEach((p, idx) => {
      if (p.node === nodeId) pts.push({ ...p, idx });
    });
    if (pts.length === 0) return;

    // Hopping step line
    ctx.strokeStyle = color;
    ctx.lineWidth = 1.6;
    ctx.globalAlpha = 0.75;
    ctx.beginPath();
    pts.forEach((p, i) => {
      const x = xAt(p.idx);
      const y = hopTop + (2 - p.chIdx + 0.5) * (hopH / 3);
      if (i === 0) ctx.moveTo(x, y);
      else {
        const prevY = hopTop + (2 - pts[i - 1].chIdx + 0.5) * (hopH / 3);
        ctx.lineTo(x, prevY);
        ctx.lineTo(x, y);
      }
    });
    ctx.stroke();

    // RSSI curve
    ctx.beginPath();
    pts.forEach((p, i) => {
      const x = xAt(p.idx);
      const y = rssiY(p.rssi);
      if (i === 0) ctx.moveTo(x, y);
      else ctx.lineTo(x, y);
    });
    ctx.stroke();
    ctx.globalAlpha = 1.0;

    // Dots
    pts.forEach(p => {
      const x = xAt(p.idx);
      const yHop = hopTop + (2 - p.chIdx + 0.5) * (hopH / 3);
      const yRssi = rssiY(p.rssi);
      ctx.fillStyle = color;
      ctx.beginPath();
      ctx.arc(x, yHop, 3.2, 0, Math.PI * 2);
      ctx.fill();
      ctx.beginPath();
      ctx.arc(x, yRssi, 2.5, 0, Math.PI * 2);
      ctx.fill();
    });
  });
}

// ── Terminal Log Rendering & Filtering ────────────────────────────────────
function setLogFilter(filterType, btn) {
  g_logFilter = filterType;
  document.querySelectorAll(".filter-btn").forEach(b => b.classList.remove("active"));
  if (btn) btn.classList.add("active");
  renderTerminal(g_lastEvents);
}

function renderTerminal(events) {
  const terminal = document.getElementById("terminal-body");
  if (!terminal) return;
  const autoscroll = document.getElementById("chk-autoscroll")?.checked;

  terminal.innerHTML = "";
  events.forEach(ev => {
    if (g_logFilter !== "ALL" && ev.type !== g_logFilter) return;

    const line = document.createElement("div");
    let typeClass = "sys";
    let prefix = "[SYS]";

    if (ev.type === "DATA") {
      typeClass = "data";
      prefix = `[DATA ${ev.node} #${ev.pkt_id}]`;
    } else if (ev.type === "DOWNLINK") {
      typeClass = "downlink";
      prefix = "[DOWNLINK]";
    } else if (ev.type === "CTRL") {
      typeClass = "ctrl";
      prefix = "[CONTROL]";
    } else if (ev.type === "OTA") {
      typeClass = "ota";
      prefix = "[OTA CFG]";
    }

    line.className = `log-line ${typeClass}`;
    let text = `${ev.time} ${prefix} ${ev.msg}`;
    if (ev.type === "DATA") {
      text += ` | ${Number(ev.freq).toFixed(3)}MHz | ${ev.size}B | RSSI:${ev.rssi} SNR:${Number(ev.snr).toFixed(1)}`;
    }
    line.textContent = text;
    terminal.appendChild(line);
  });

  if (autoscroll) {
    terminal.scrollTop = terminal.scrollHeight;
  }
}

// ── REST API Actions ──────────────────────────────────────────────────────
async function applySessionName() {
  const input = document.getElementById("session-name-input");
  const newName = input.value.trim();
  if (!newName) {
    showToast("Vui lòng nhập tên phiên đo đạc!", "error");
    return;
  }

  try {
    const res = await fetch("/api/session", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ name: newName })
    });
    const data = await res.json();
    if (data.success) {
      showToast(`Đã đổi phiên đo: "${newName}"`, "success");
      g_currentSessionName = newName;
      document.getElementById("path-csv").textContent = `csv/${newName}.csv`;
      document.getElementById("path-txt").textContent = `logs/${newName}.txt`;
    } else {
      showToast(`Lỗi: ${data.message}`, "error");
    }
  } catch (err) {
    showToast("Không thể kết nối tới Gateway!", "error");
  }
}

async function triggerSelectedNodes(action) {
  const checkedBoxes = document.querySelectorAll(".node-select-chk:checked");
  if (checkedBoxes.length === 0) {
    showToast("Vui lòng tích chọn ít nhất 1 Node!", "error");
    return;
  }
  const selectedNodes = Array.from(checkedBoxes).map(cb => cb.value).join(",");
  await triggerNode(selectedNodes, action);
}

async function triggerNode(target, action) {
  try {
    const res = await fetch("/api/node/trigger", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ target: target, action: action })
    });
    const data = await res.json();
    if (data.success) {
      showToast(data.message, action === "START" ? "success" : "info");
    } else {
      showToast(`Lỗi: ${data.message}`, "error");
    }
  } catch (err) {
    showToast("Không thể gửi lệnh tới Gateway!", "error");
  }
}

async function applyOtaConfig(node) {
  const select = document.getElementById(`select-freq-${node}`);
  const freq = parseFloat(select.value);

  const badge = document.getElementById(`ota-badge-${node}`);
  if (badge) {
    badge.className = "ota-badge pending";
    badge.textContent = "ĐANG GỬI ⏳";
  }

  try {
    const res = await fetch("/api/node/config", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ node: node, freq: freq })
    });
    const data = await res.json();
    if (data.success) {
      showToast(`Đã gửi lệnh đổi tần số Node ${node} sang ${freq} MHz...`, "info");
    } else {
      showToast(`Lỗi cấu hình: ${data.message}`, "error");
    }
  } catch (err) {
    showToast("Không thể gửi yêu cầu cấu hình OTA!", "error");
  }
}

async function applyPayloadConfig(node) {
  const select = document.getElementById(`select-payload-${node}`);
  const size = parseInt(select.value, 10);
  const badge = document.getElementById(`payload-badge-${node}`);
  if (badge) {
    badge.className = "payload-badge pending";
    badge.textContent = "ĐANG GỬI ⏳";
  }

  try {
    const res = await fetch("/api/node/payload-size", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ node: node, size: size })
    });
    const data = await res.json();
    if (data.success) {
      const szName = (size === 0) ? "Tự động (30–242B)" : `${size} Bytes`;
      showToast(`Đã gửi lệnh đổi Payload Node ${node} sang ${szName}...`, "info");
    } else {
      showToast(`Lỗi cấu hình: ${data.message}`, "error");
      if (badge) {
        badge.className = "payload-badge";
        badge.textContent = "LỖI";
      }
    }
  } catch (err) {
    showToast("Không thể gửi yêu cầu cấu hình Payload Size!", "error");
    if (badge) {
      badge.className = "payload-badge";
      badge.textContent = "LỖI";
    }
  }
}

async function applyModeConfig(node) {
  const sel = document.getElementById(`select-mode-${node}`);
  if (!sel) return;
  await setHoppingMode(node, sel.value);
}

async function setHoppingMode(target, mode) {
  const targets = (target === "ALL") ? ["A", "B", "C"] : [target];
  targets.forEach((n) => {
    const badge = document.getElementById(`mode-badge-${n}`);
    if (badge) {
      badge.className = "payload-badge pending";
      badge.textContent = "ĐANG GỬI ⏳";
    }
  });

  try {
    const res = await fetch("/api/node/mode", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ target: target, mode: mode })
    });
    const data = await res.json();
    if (data.success) {
      showToast(`Đã gửi lệnh chuyển ${target} sang ${mode}...`, "info");
    } else {
      showToast(`Lỗi chuyển chế độ: ${data.message}`, "error");
    }
  } catch (err) {
    showToast("Không thể gửi yêu cầu chuyển chế độ Hopping!", "error");
  }
}

async function pingNodes(target = "ALL") {
  try {
    const res = await fetch("/api/node/ping", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ target: target })
    });
    const data = await res.json();
    if (data.success) {
      showToast(`Đã gửi Ping (${target}). Đang chờ phản hồi...`, "info");
    }
  } catch (err) {
    showToast("Không thể gửi yêu cầu Ping!", "error");
  }
}

function toggleSelectAllNodes(checked) {
  document.querySelectorAll(".node-select-chk").forEach(cb => cb.checked = checked);
}

function clearConsole() {
  document.getElementById("terminal-body").innerHTML = "";
  showToast("Đã xóa nhật ký giao diện.", "info");
}

document.addEventListener("DOMContentLoaded", () => {
  const sessionInput = document.getElementById("session-name-input");
  if (sessionInput) {
    sessionInput.addEventListener("focus", () => g_isSessionInputFocused = true);
    sessionInput.addEventListener("blur", () => g_isSessionInputFocused = false);
    sessionInput.addEventListener("keydown", (e) => {
      if (e.key === "Enter") applySessionName();
    });
  }

  window.addEventListener("resize", drawScopeCanvas);
  drawScopeCanvas();
  fetchGatewayStatus();
  setInterval(fetchGatewayStatus, 1000);
});
