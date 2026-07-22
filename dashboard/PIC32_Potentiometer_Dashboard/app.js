"use strict";

const ADC_MAX = 1023;
const ADC_REFERENCE_VOLTAGE = 3.3;
const MAX_HISTORY_POINTS = 60;

const elements = {
  connectionForm: document.getElementById("connectionForm"),
  hostInput: document.getElementById("hostInput"),
  portInput: document.getElementById("portInput"),
  usernameInput: document.getElementById("usernameInput"),
  passwordInput: document.getElementById("passwordInput"),
  telemetryTopicInput: document.getElementById("telemetryTopicInput"),
  commandTopicInput: document.getElementById("commandTopicInput"),
  ackTopicInput: document.getElementById("ackTopicInput"),
  connectButton: document.getElementById("connectButton"),
  disconnectButton: document.getElementById("disconnectButton"),
  connectionBadge: document.getElementById("connectionBadge"),
  connectionText: document.getElementById("connectionText"),
  gauge: document.getElementById("gauge"),
  rawValue: document.getElementById("rawValue"),
  percentValue: document.getElementById("percentValue"),
  voltageValue: document.getElementById("voltageValue"),
  lastUpdateValue: document.getElementById("lastUpdateValue"),
  freshnessBadge: document.getElementById("freshnessBadge"),
  publishingState: document.getElementById("publishingState"),
  onButton: document.getElementById("onButton"),
  offButton: document.getElementById("offButton"),
  ackValue: document.getElementById("ackValue"),
  historyChart: document.getElementById("historyChart"),
  clearChartButton: document.getElementById("clearChartButton"),
  messageLog: document.getElementById("messageLog"),
  clearLogButton: document.getElementById("clearLogButton")
};

let mqttClient = null;
let activeTopics = null;
let history = [];
let lastTelemetryAt = 0;
let freshnessTimer = null;

function nowTime() {
  return new Date().toLocaleTimeString([], { hour12: false });
}

function addLog(message, level = "info") {
  const entry = document.createElement("div");
  entry.className = `log-entry log-${level}`;

  const time = document.createElement("time");
  time.textContent = nowTime();

  const text = document.createElement("span");
  text.textContent = message;

  entry.append(time, text);
  elements.messageLog.prepend(entry);

  while (elements.messageLog.children.length > 80) {
    elements.messageLog.removeChild(elements.messageLog.lastChild);
  }
}

function setConnectionState(state, text) {
  elements.connectionBadge.className = `badge badge-${state}`;
  elements.connectionText.textContent = text;

  const connected = state === "online";
  elements.onButton.disabled = !connected;
  elements.offButton.disabled = !connected;
  elements.disconnectButton.disabled = !mqttClient;
  elements.connectButton.disabled = state === "connecting" || connected;
  elements.hostInput.disabled = connected || state === "connecting";
  elements.portInput.disabled = connected || state === "connecting";
  elements.usernameInput.disabled = connected || state === "connecting";
  elements.passwordInput.disabled = connected || state === "connecting";
  elements.telemetryTopicInput.disabled = connected || state === "connecting";
  elements.commandTopicInput.disabled = connected || state === "connecting";
  elements.ackTopicInput.disabled = connected || state === "connecting";
}

function normalizeBrokerUrl(hostInput, port) {
  let host = hostInput.trim();
  if (!host) {
    throw new Error("Broker hostname is empty.");
  }

  if (/^wss?:\/\//i.test(host)) {
    const parsed = new URL(host);
    if (!parsed.port) parsed.port = String(port);
    if (!parsed.pathname || parsed.pathname === "/") parsed.pathname = "/mqtt";
    return parsed.toString();
  }

  host = host.replace(/^mqtts?:\/\//i, "").replace(/\/$/, "");
  return `wss://${host}:${port}/mqtt`;
}

function connectDashboard(event) {
  event.preventDefault();

  if (mqttClient) {
    mqttClient.end(true);
    mqttClient = null;
  }

  const username = elements.usernameInput.value.trim();
  const password = elements.passwordInput.value;
  const port = Number.parseInt(elements.portInput.value, 10);

  if (!username || !password) {
    addLog("Enter the HiveMQ username and password.", "error");
    return;
  }
  if (!Number.isInteger(port) || port < 1 || port > 65535) {
    addLog("Invalid WebSocket port.", "error");
    return;!
  }

  activeTopics = {
    telemetry: elements.telemetryTopicInput.value.trim(),
    command: elements.commandTopicInput.value.trim(),
    acknowledgement: elements.ackTopicInput.value.trim()
  };

  if (!activeTopics.telemetry || !activeTopics.command || !activeTopics.acknowledgement) {
    addLog("All MQTT topics must be defined.", "error");
    return;
  }

  let brokerUrl;
  try {
    brokerUrl = normalizeBrokerUrl(elements.hostInput.value, port);
  } catch (error) {
    addLog(error.message, "error");
    return;
  }

  setConnectionState("connecting", "Connecting…");
  addLog(`Connecting to ${brokerUrl}`, "info");

  const clientId = `pic32-dashboard-${crypto.randomUUID?.() ?? Math.random().toString(16).slice(2)}`;

  try {
    mqttClient = mqtt.connect(brokerUrl, {
      clientId,
      username,
      password,
      protocolVersion: 4,
      clean: true,
      keepalive: 30,
      connectTimeout: 12000,
      reconnectPeriod: 3000
    });
  } catch (error) {
    mqttClient = null;
    setConnectionState("offline", "Disconnected");
    addLog(`Connection setup failed: ${error.message}`, "error");
    return;
  }

  mqttClient.on("connect", () => {
    setConnectionState("online", "Connected");
    addLog("Connected to HiveMQ Cloud.", "success");

    mqttClient.subscribe(
      [
        { topic: activeTopics.telemetry, qos: 0 },
        { topic: activeTopics.acknowledgement, qos: 0 }
      ],
      (error, granted) => {
        if (error) {
          addLog(`Subscribe failed: ${error.message}`, "error");
          return;
        }
        const summary = granted.map((item) => `${item.topic} (QoS ${item.qos})`).join(", ");
        addLog(`Subscribed: ${summary}`, "success");
      }
    );
  });

  mqttClient.on("message", handleMessage);

  mqttClient.on("reconnect", () => {
    setConnectionState("connecting", "Reconnecting…");
    addLog("MQTT reconnect attempt.", "warning");
  });

  mqttClient.on("offline", () => {
    setConnectionState("connecting", "Offline · retrying");
    addLog("Broker connection is offline.", "warning");
  });

  mqttClient.on("close", () => {
    if (mqttClient) {
      setConnectionState("connecting", "Connection closed");
    }
  });

  mqttClient.on("error", (error) => {
    addLog(`MQTT error: ${error.message}`, "error");
  });
}

function disconnectDashboard() {
  if (!mqttClient) return;
  const clientToClose = mqttClient;
  mqttClient = null;
  clientToClose.end(true, {}, () => {
    setConnectionState("offline", "Disconnected");
    addLog("Dashboard disconnected.", "info");
  });
  setConnectionState("offline", "Disconnected");
}

function parsePotentiometerPayload(payload) {
  const trimmed = payload.trim();
  const match = /^POT\+(\d{1,4})$/i.exec(trimmed);
  if (match) {
    return Number.parseInt(match[1], 10);
  }

  try {
    const parsed = JSON.parse(trimmed);
    if (Number.isFinite(parsed.adc_raw)) return Number(parsed.adc_raw);
    if (Number.isFinite(parsed.value)) return Number(parsed.value);
  } catch (_) {
    // Non-JSON payloads are expected in this project.
  }

  return null;
}

function handleMessage(topic, payloadBuffer) {
  const payload = payloadBuffer.toString();
  addLog(`${topic} → ${payload}`, "info");

  if (topic === activeTopics.telemetry) {
    const value = parsePotentiometerPayload(payload);
    if (value === null || !Number.isFinite(value)) {
      addLog(`Ignored telemetry payload: ${payload}`, "warning");
      return;
    }

    updatePotentiometer(Math.round(value));
    return;
  }

  if (topic === activeTopics.acknowledgement) {
    elements.ackValue.textContent = payload;
    const upper = payload.toUpperCase();
    if (upper.includes("ON")) elements.publishingState.textContent = "ON";
    if (upper.includes("OFF")) elements.publishingState.textContent = "OFF";
  }
}

function updatePotentiometer(rawValue) {
  const raw = Math.max(0, Math.min(ADC_MAX, rawValue));
  const percent = (raw / ADC_MAX) * 100;
  const voltage = (raw / ADC_MAX) * ADC_REFERENCE_VOLTAGE;
  const timestamp = new Date();

  elements.rawValue.textContent = String(raw);
  elements.percentValue.textContent = `${percent.toFixed(1)}%`;
  elements.voltageValue.textContent = `${voltage.toFixed(3)} V`;
  elements.lastUpdateValue.textContent = timestamp.toLocaleTimeString([], { hour12: false });
  elements.gauge.style.setProperty("--gauge-percent", percent.toFixed(2));
  elements.freshnessBadge.textContent = "Live";

  lastTelemetryAt = timestamp.getTime();
  history.push({ value: raw, time: timestamp });
  if (history.length > MAX_HISTORY_POINTS) history.shift();
  drawHistoryChart();
}

function publishCommand(command) {
  if (!mqttClient || !mqttClient.connected || !activeTopics) {
    addLog("Dashboard is not connected.", "error");
    return;
  }

  mqttClient.publish(activeTopics.command, command, { qos: 0, retain: false }, (error) => {
    if (error) {
      addLog(`Failed to send ${command}: ${error.message}`, "error");
      return;
    }
    elements.publishingState.textContent = command;
    addLog(`Command sent: ${activeTopics.command} → ${command}`, "success");
  });
}

function resizeCanvas(canvas) {
  const ratio = window.devicePixelRatio || 1;
  const rect = canvas.getBoundingClientRect();
  const width = Math.max(1, Math.floor(rect.width * ratio));
  const height = Math.max(1, Math.floor(rect.height * ratio));
  if (canvas.width !== width || canvas.height !== height) {
    canvas.width = width;
    canvas.height = height;
  }
  return { width, height, ratio };
}

function drawHistoryChart() {
  const canvas = elements.historyChart;
  const context = canvas.getContext("2d");
  const { width, height, ratio } = resizeCanvas(canvas);
  const padding = 26 * ratio;

  context.clearRect(0, 0, width, height);

  context.strokeStyle = "rgba(139, 163, 179, 0.18)";
  context.lineWidth = 1 * ratio;
  [0, 0.5, 1].forEach((fraction) => {
    const y = padding + (height - padding * 2) * fraction;
    context.beginPath();
    context.moveTo(padding, y);
    context.lineTo(width - padding, y);
    context.stroke();
  });

  if (history.length === 0) {
    context.fillStyle = "#8ba3b3";
    context.font = `${13 * ratio}px system-ui`;
    context.textAlign = "center";
    context.fillText("Waiting for POT+value telemetry", width / 2, height / 2);
    return;
  }

  const plotWidth = width - padding * 2;
  const plotHeight = height - padding * 2;

  const points = history.map((item, index) => {
    const x = history.length === 1
      ? width / 2
      : padding + (index / (history.length - 1)) * plotWidth;
    const y = padding + (1 - item.value / ADC_MAX) * plotHeight;
    return { x, y };
  });

  const gradient = context.createLinearGradient(0, padding, 0, height - padding);
  gradient.addColorStop(0, "rgba(57, 217, 138, 0.34)");
  gradient.addColorStop(1, "rgba(57, 217, 138, 0.01)");

  context.beginPath();
  context.moveTo(points[0].x, height - padding);
  points.forEach((point) => context.lineTo(point.x, point.y));
  context.lineTo(points[points.length - 1].x, height - padding);
  context.closePath();
  context.fillStyle = gradient;
  context.fill();

  context.beginPath();
  points.forEach((point, index) => {
    if (index === 0) context.moveTo(point.x, point.y);
    else context.lineTo(point.x, point.y);
  });
  context.strokeStyle = "#39d98a";
  context.lineWidth = 2.5 * ratio;
  context.lineJoin = "round";
  context.lineCap = "round";
  context.stroke();

  const last = points[points.length - 1];
  context.beginPath();
  context.arc(last.x, last.y, 4 * ratio, 0, Math.PI * 2);
  context.fillStyle = "#edf7fb";
  context.fill();
}

function updateFreshness() {
  if (!lastTelemetryAt) return;
  const ageSeconds = Math.floor((Date.now() - lastTelemetryAt) / 1000);
  if (ageSeconds <= 20) {
    elements.freshnessBadge.textContent = `Live · ${ageSeconds}s`;
  } else if (ageSeconds <= 45) {
    elements.freshnessBadge.textContent = `Delayed · ${ageSeconds}s`;
  } else {
    elements.freshnessBadge.textContent = `Stale · ${ageSeconds}s`;
  }
}

elements.connectionForm.addEventListener("submit", connectDashboard);
elements.disconnectButton.addEventListener("click", disconnectDashboard);
elements.onButton.addEventListener("click", () => publishCommand("ON"));
elements.offButton.addEventListener("click", () => publishCommand("OFF"));
elements.clearChartButton.addEventListener("click", () => {
  history = [];
  drawHistoryChart();
});
elements.clearLogButton.addEventListener("click", () => {
  elements.messageLog.replaceChildren();
  addLog("Message log cleared.", "info");
});
window.addEventListener("resize", drawHistoryChart);
window.addEventListener("beforeunload", () => {
  if (mqttClient) mqttClient.end(true);
});

freshnessTimer = window.setInterval(updateFreshness, 1000);
setConnectionState("offline", "Disconnected");
drawHistoryChart();
