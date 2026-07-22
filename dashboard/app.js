"use strict";

const MQTT = Object.freeze({
  telemetryTopic: "pic32/irrigation/telemetry",
  commandTopic: "pic32/irrigation/command",
  acknowledgementTopic: "pic32/irrigation/ack",
  telemetryPeriodSeconds: 15,
  acknowledgementTimeoutMs: 8000,
});

const ADC_MAX_DEFAULT = 1023;
const ADC_REFERENCE_VOLTAGE = 3.3;
const MAX_TREND_POINTS = 60;

const state = {
  client: null,
  connected: false,
  publishing: "unknown",
  telemetryReceivedAt: null,
  commandTimer: null,
  trend: [],
  relays: Array.from({ length: 4 }, () => ({ on: null, lastChanged: "—" })),
};

const byId = (id) => document.getElementById(id);

const elements = {
  settingsDialog: byId("settings-dialog"),
  allOffDialog: byId("all-off-dialog"),
  connectionForm: byId("connection-form"),
  connectionPill: byId("open-settings"),
  connectionTitle: byId("connection-title"),
  connectionDetail: byId("connection-detail"),
  formFeedback: byId("form-feedback"),
  connectButton: byId("connect-button"),
  disconnectButton: byId("disconnect-button"),
  hostInput: byId("host-input"),
  portInput: byId("port-input"),
  usernameInput: byId("username-input"),
  passwordInput: byId("password-input"),
  showPasswordButton: byId("show-password"),
  telemetryDot: byId("telemetry-dot"),
  telemetryStatus: byId("telemetry-status"),
  liveBadge: byId("live-badge"),
  publishingBadge: byId("publishing-badge"),
  adcValue: byId("adc-value"),
  adcMax: byId("adc-max"),
  voltageValue: byId("voltage-value"),
  percentValue: byId("percent-value"),
  progressBar: byId("progress-bar"),
  lastPacket: byId("last-packet"),
  deviceId: byId("device-id"),
  chart: byId("trend-chart"),
  chartEmpty: byId("chart-empty"),
  chartCount: byId("chart-count"),
  eventList: byId("event-list"),
  relayGrid: byId("relay-grid"),
};

function clamp(value, minimum, maximum) {
  return Math.min(maximum, Math.max(minimum, value));
}

function timeNow() {
  return new Date().toLocaleTimeString([], {
    hour: "2-digit",
    minute: "2-digit",
    second: "2-digit",
  });
}

function addEvent(source, message, level = "info") {
  if (elements.eventList.querySelector(".event-empty")) {
    elements.eventList.replaceChildren();
  }

  const row = document.createElement("div");
  row.className = `event-row ${level}`;

  const time = document.createElement("span");
  time.textContent = timeNow();
  const eventSource = document.createElement("strong");
  eventSource.textContent = source;
  const eventMessage = document.createElement("span");
  eventMessage.textContent = message;

  row.append(time, eventSource, eventMessage);
  elements.eventList.prepend(row);

  while (elements.eventList.children.length > 25) {
    elements.eventList.lastElementChild.remove();
  }
}

function setConnectionUi(mode, detail) {
  elements.connectionPill.className = `connection-pill ${mode}`;
  elements.connectionTitle.textContent =
    mode === "connected"
      ? "MQTT connected"
      : mode === "connecting"
        ? "Connecting"
        : mode === "error"
          ? "Connection error"
          : "MQTT disconnected";
  elements.connectionDetail.textContent = detail;
  elements.formFeedback.textContent = detail;

  const connected = mode === "connected";
  elements.connectButton.hidden = connected;
  elements.disconnectButton.hidden = !connected;
  setCommandButtonsEnabled(connected && !state.commandTimer);
}

function setCommandButtonsEnabled(enabled) {
  document
    .querySelectorAll("#ping-button, #start-button, #stop-button, #pot-status-button, #relay-status-button, #all-off-button, .relay-command")
    .forEach((button) => {
      button.disabled = !enabled;
    });
}

function setPublishingUi(value) {
  state.publishing = value;
  elements.publishingBadge.className = `state-badge ${value === "on" ? "on" : value === "off" ? "off" : "unknown"}`;
  elements.publishingBadge.textContent = value === "on" ? "RUNNING" : value === "off" ? "STOPPED" : "UNKNOWN";
}

function parseFiniteNumber(value) {
  if (value === null || value === undefined || value === "") return null;
  const number = Number(value);
  return Number.isFinite(number) ? number : null;
}

function parseTelemetry(payload) {
  const text = payload.trim();
  if (!text) return null;

  let data = null;
  try {
    const parsed = JSON.parse(text);
    if (parsed && typeof parsed === "object" && !Array.isArray(parsed)) data = parsed;
  } catch {
    // Compact firmware payloads are parsed below.
  }

  if (data) {
    const raw = parseFiniteNumber(data.adc_raw ?? data.raw ?? data.pot ?? data.value);
    const maximum = parseFiniteNumber(data.adc_max) ?? ADC_MAX_DEFAULT;
    if (raw === null || maximum <= 0 || raw < 0 || raw > maximum) return null;

    const millivolts = parseFiniteNumber(data.voltage_mV ?? data.voltage_mv);
    const suppliedVoltage = parseFiniteNumber(data.voltage_V ?? data.voltage);
    const voltage = suppliedVoltage ?? (millivolts === null ? (raw / maximum) * ADC_REFERENCE_VOLTAGE : millivolts / 1000);
    const percent = parseFiniteNumber(data.percent) ?? (raw / maximum) * 100;

    return {
      raw: Math.round(raw),
      maximum: Math.round(maximum),
      voltage,
      percent: clamp(percent, 0, 100),
      device: String(data.device ?? "pic32-irrigation-001"),
    };
  }

  const match = text.match(/^(?:POT\s*[+=:]\s*)?(\d{1,5})$/i);
  if (!match) return null;

  const raw = Number(match[1]);
  if (raw < 0 || raw > ADC_MAX_DEFAULT) return null;
  return {
    raw,
    maximum: ADC_MAX_DEFAULT,
    voltage: (raw / ADC_MAX_DEFAULT) * ADC_REFERENCE_VOLTAGE,
    percent: (raw / ADC_MAX_DEFAULT) * 100,
    device: "pic32-irrigation-001",
  };
}

function updateTelemetry(reading) {
  state.telemetryReceivedAt = Date.now();
  setPublishingUi("on");

  elements.adcValue.textContent = reading.raw;
  elements.adcMax.textContent = reading.maximum;
  elements.voltageValue.textContent = reading.voltage.toFixed(3);
  elements.percentValue.textContent = Math.round(reading.percent);
  elements.progressBar.style.width = `${clamp(reading.percent, 0, 100)}%`;
  elements.lastPacket.textContent = `Last packet ${timeNow()}`;
  elements.deviceId.textContent = reading.device;
  elements.telemetryDot.className = "mini-dot good";
  elements.telemetryStatus.textContent = "Telemetry live";
  elements.liveBadge.className = "state-badge on";
  elements.liveBadge.textContent = "LIVE";

  state.trend.push({ value: reading.percent, time: timeNow() });
  state.trend = state.trend.slice(-MAX_TREND_POINTS);
  elements.chartCount.textContent = `${state.trend.length} reading${state.trend.length === 1 ? "" : "s"}`;
  elements.chartEmpty.hidden = true;
  drawChart();

  addEvent("Potentiometer", `${reading.raw}/${reading.maximum} · ${reading.voltage.toFixed(3)} V · ${Math.round(reading.percent)}%`, "good");
}

function drawChart() {
  const canvas = elements.chart;
  const context = canvas.getContext("2d");
  const ratio = window.devicePixelRatio || 1;
  const width = Math.max(300, canvas.clientWidth);
  const height = Math.max(180, canvas.clientHeight);

  canvas.width = Math.floor(width * ratio);
  canvas.height = Math.floor(height * ratio);
  context.setTransform(ratio, 0, 0, ratio, 0, 0);
  context.clearRect(0, 0, width, height);

  context.strokeStyle = "#2b3e53";
  context.lineWidth = 1;
  context.setLineDash([4, 5]);
  for (let index = 0; index <= 4; index += 1) {
    const x = (index / 4) * width;
    const y = (index / 4) * height;
    context.beginPath(); context.moveTo(x, 0); context.lineTo(x, height); context.stroke();
    context.beginPath(); context.moveTo(0, y); context.lineTo(width, y); context.stroke();
  }

  if (state.trend.length === 0) return;

  const coordinates = state.trend.map((point, index) => ({
    x: state.trend.length === 1 ? width / 2 : (index / (state.trend.length - 1)) * width,
    y: height - (clamp(point.value, 0, 100) / 100) * height,
  }));

  const gradient = context.createLinearGradient(0, 0, 0, height);
  gradient.addColorStop(0, "rgba(46, 211, 154, 0.32)");
  gradient.addColorStop(1, "rgba(46, 211, 154, 0.02)");
  context.setLineDash([]);
  context.beginPath();
  context.moveTo(coordinates[0].x, height);
  coordinates.forEach((point) => context.lineTo(point.x, point.y));
  context.lineTo(coordinates.at(-1).x, height);
  context.closePath();
  context.fillStyle = gradient;
  context.fill();

  context.beginPath();
  coordinates.forEach((point, index) => index === 0 ? context.moveTo(point.x, point.y) : context.lineTo(point.x, point.y));
  context.strokeStyle = "#2ed39a";
  context.lineWidth = 2.5;
  context.lineJoin = "round";
  context.lineCap = "round";
  context.stroke();
}

function finishCommand() {
  if (state.commandTimer) clearTimeout(state.commandTimer);
  state.commandTimer = null;
  setCommandButtonsEnabled(state.connected);
}

function publishCommand(command, label) {
  if (!state.client || !state.connected) {
    addEvent("Command", "Not sent: dashboard is disconnected", "danger");
    elements.settingsDialog.showModal();
    return;
  }
  if (state.commandTimer) return;

  setCommandButtonsEnabled(false);
  state.client.publish(MQTT.commandTopic, command, { qos: 1, retain: false }, (error) => {
    if (error) {
      finishCommand();
      addEvent("Command", `Publish failed: ${error.message}`, "danger");
      return;
    }
    addEvent("Command", `${label} sent · awaiting acknowledgement`, "info");
  });

  state.commandTimer = setTimeout(() => {
    finishCommand();
    addEvent("Command", `${label}: no acknowledgement within 8 seconds`, "warning");
  }, MQTT.acknowledgementTimeoutMs);
}

function updateRelay(number, on) {
  if (number < 1 || number > 4) return;
  state.relays[number - 1] = { on, lastChanged: timeNow() };
  renderRelays();
}

function handleAcknowledgement(payload) {
  finishCommand();
  const text = payload.trim();

  if (text === "PONG") {
    addEvent("Gateway", "PING acknowledged with PONG", "good");
    return;
  }

  const potReading = parseTelemetry(text);
  if (/^POT/i.test(text) && potReading) {
    updateTelemetry(potReading);
    addEvent("Gateway", "Potentiometer status acknowledged", "good");
    return;
  }

  let data;
  try {
    data = JSON.parse(text);
  } catch {
    addEvent("Acknowledgement", text || "Empty acknowledgement", "info");
    return;
  }

  if (data.ok === false) {
    addEvent("Command", `Rejected: ${String(data.error ?? "unknown error")}`, "danger");
    return;
  }

  if (data.publishing === "ON" || data.publishing === "OFF") {
    setPublishingUi(data.publishing === "ON" ? "on" : "off");
    addEvent("Telemetry", `Publishing ${data.publishing}`, "good");
  }

  if (Number.isInteger(data.relay) && (data.state === "ON" || data.state === "OFF")) {
    updateRelay(data.relay, data.state === "ON");
    addEvent(`Relay ${data.relay}`, `${data.event === "timeout" ? "Automatic timeout" : "Acknowledged"}: ${data.state}`, data.state === "ON" ? "good" : "info");
  }

  if (data.all === "OFF") {
    state.relays = state.relays.map(() => ({ on: false, lastChanged: timeNow() }));
    renderRelays();
    addEvent("Safety", "All relays confirmed OFF", "good");
  }

  const relayStates = [data.r1, data.r2, data.r3, data.r4];
  if (relayStates.every((value) => value === 0 || value === 1)) {
    state.relays = relayStates.map((value) => ({ on: value === 1, lastChanged: timeNow() }));
    renderRelays();
    addEvent("Relays", "Status synchronized with gateway", "good");
  }
}

function handleMessage(topic, payloadBuffer) {
  const payload = payloadBuffer.toString();
  if (topic === MQTT.telemetryTopic) {
    const reading = parseTelemetry(payload);
    if (!reading) {
      addEvent("Telemetry", `Ignored unsupported payload: ${payload.slice(0, 80)}`, "warning");
      return;
    }
    updateTelemetry(reading);
  } else if (topic === MQTT.acknowledgementTopic) {
    handleAcknowledgement(payload);
  }
}

function disconnect(reason = "Disconnected by operator") {
  finishCommand();
  if (state.client) state.client.end(true);
  state.client = null;
  state.connected = false;
  setConnectionUi("disconnected", reason);
  addEvent("MQTT", reason, "info");
}

function connect(event) {
  event.preventDefault();

  const host = elements.hostInput.value.trim();
  const port = Number(elements.portInput.value);
  const username = elements.usernameInput.value.trim();
  const password = elements.passwordInput.value;

  if (!host || !username || !password || !Number.isInteger(port) || port < 1 || port > 65535) {
    setConnectionUi("error", "Enter a valid host, port, username and password");
    return;
  }

  if (!window.mqtt) {
    setConnectionUi("error", "MQTT.js did not load. Check this computer's internet connection.");
    return;
  }

  if (state.client) state.client.end(true);
  setConnectionUi("connecting", "Opening secure WebSocket…");

  const clientId = `irrigation-dashboard-${crypto.randomUUID().slice(0, 8)}`;
  const client = window.mqtt.connect(`wss://${host}:${port}/mqtt`, {
    username,
    password,
    clientId,
    protocolVersion: 4,
    clean: true,
    keepalive: 60,
    connectTimeout: 30000,
    reconnectPeriod: 3000,
    resubscribe: true,
  });
  state.client = client;

  client.on("connect", () => {
    state.connected = true;
    setConnectionUi("connected", "Secure WebSocket · MQTT 3.1.1");
    client.subscribe([MQTT.telemetryTopic, MQTT.acknowledgementTopic], { qos: 1 }, (error) => {
      if (error) {
        setConnectionUi("error", `Subscription failed: ${error.message}`);
        addEvent("MQTT", "Subscription failed", "danger");
        return;
      }
      elements.settingsDialog.close();
      addEvent("MQTT", "Connected and subscribed to telemetry + acknowledgements", "good");
    });
  });

  client.on("message", handleMessage);
  client.on("reconnect", () => setConnectionUi("connecting", "Connection lost · retrying…"));
  client.on("offline", () => setConnectionUi("connecting", "Broker offline · retrying…"));
  client.on("close", () => {
    state.connected = false;
    setConnectionUi("disconnected", "Connection closed");
  });
  client.on("error", (error) => {
    state.connected = false;
    setConnectionUi("error", error.message || "MQTT connection failed");
    addEvent("MQTT", `Connection error: ${error.message}`, "danger");
  });
}

function renderRelays() {
  elements.relayGrid.replaceChildren();

  state.relays.forEach((relay, index) => {
    const number = index + 1;
    const card = document.createElement("article");
    card.className = `relay-card ${relay.on === true ? "active" : ""}`;
    card.innerHTML = `
      <div class="relay-heading">
        <div><span class="relay-icon">R${number}</span><h3>Relay ${number}</h3></div>
        <span class="state-badge ${relay.on === true ? "on" : relay.on === false ? "off" : "unknown"}">${relay.on === true ? "ON" : relay.on === false ? "OFF" : "UNKNOWN"}</span>
      </div>
      <div class="relay-state-line"><span>OUTPUT STATE</span><strong>${relay.on === true ? "ENERGIZED" : relay.on === false ? "DE-ENERGIZED" : "NOT SYNCHRONIZED"}</strong></div>
      <label class="duration-label" for="relay-duration-${number}">ON duration</label>
      <div class="duration-input"><input id="relay-duration-${number}" type="number" min="1" max="3600" value="5" /><span>seconds</span></div>
      <div class="relay-actions">
        <button class="relay-on relay-command" type="button">Turn ON</button>
        <button class="relay-off relay-command" type="button">Turn OFF</button>
      </div>
      <div class="relay-footer">Auto-off is enforced by the PIC32 · Last change ${relay.lastChanged}</div>
    `;

    const durationInput = card.querySelector("input");
    const [onButton, offButton] = card.querySelectorAll(".relay-command");
    onButton.addEventListener("click", () => {
      const duration = clamp(Number(durationInput.value) || 1, 1, 3600);
      durationInput.value = String(duration);
      publishCommand(`RELAY${number}=ON:${duration}`, `Relay ${number} ON for ${duration} s`);
    });
    offButton.addEventListener("click", () => publishCommand(`RELAY${number}=OFF`, `Relay ${number} OFF`));
    elements.relayGrid.append(card);
  });

  setCommandButtonsEnabled(state.connected && !state.commandTimer);
}

function checkTelemetryFreshness() {
  if (!state.telemetryReceivedAt) return;
  const staleAfterMs = MQTT.telemetryPeriodSeconds * 2.5 * 1000;
  if (Date.now() - state.telemetryReceivedAt <= staleAfterMs) return;

  elements.telemetryDot.className = "mini-dot warning";
  elements.telemetryStatus.textContent = "Telemetry stale";
  elements.liveBadge.className = "state-badge unknown";
  elements.liveBadge.textContent = "STALE";
}

elements.connectionPill.addEventListener("click", () => elements.settingsDialog.showModal());
byId("close-settings").addEventListener("click", () => elements.settingsDialog.close());
elements.connectionForm.addEventListener("submit", connect);
elements.disconnectButton.addEventListener("click", () => {
  disconnect();
  elements.settingsDialog.close();
});
elements.showPasswordButton.addEventListener("click", () => {
  const visible = elements.passwordInput.type === "text";
  elements.passwordInput.type = visible ? "password" : "text";
  elements.showPasswordButton.textContent = visible ? "Show" : "Hide";
});

byId("ping-button").addEventListener("click", () => publishCommand("PING", "Gateway ping"));
byId("start-button").addEventListener("click", () => publishCommand("ON", "Start telemetry"));
byId("stop-button").addEventListener("click", () => publishCommand("OFF", "Stop telemetry"));
byId("pot-status-button").addEventListener("click", () => publishCommand("POT=STATUS", "Potentiometer status"));
byId("relay-status-button").addEventListener("click", () => publishCommand("STATUS", "Relay status"));
byId("clear-log-button").addEventListener("click", () => {
  elements.eventList.innerHTML = '<p class="event-empty">Connection and gateway events will appear here.</p>';
});
byId("all-off-button").addEventListener("click", () => elements.allOffDialog.showModal());
byId("cancel-all-off").addEventListener("click", () => elements.allOffDialog.close());
byId("confirm-all-off").addEventListener("click", () => {
  elements.allOffDialog.close();
  publishCommand("ALL=OFF", "Emergency all off");
});

window.addEventListener("resize", drawChart);
window.addEventListener("beforeunload", () => {
  if (state.client) state.client.end(true);
});

renderRelays();
drawChart();
setConnectionUi("disconnected", "Open settings to connect");
setInterval(checkTelemetryFreshness, 1000);
