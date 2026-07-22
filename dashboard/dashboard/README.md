# PIC32 Irrigation Dashboard

Static browser dashboard for the PIC32MX795 smart irrigation MQTT gateway.

## MQTT protocol

| Direction | Topic | Payload examples |
|---|---|---|
| PIC32 to dashboard | `pic32/irrigation/telemetry` | JSON telemetry, `POT=512`, `POT+512`, or `512` |
| Dashboard to PIC32 | `pic32/irrigation/command` | `ON`, `OFF`, `POT=STATUS`, `PING`, `STATUS`, `RELAY1=ON:5`, `RELAY1=OFF`, `ALL=OFF` |
| PIC32 to dashboard | `pic32/irrigation/ack` | Command acknowledgement or relay-state JSON |

The dashboard accepts the compact raw ADC format and the richer JSON format:

```json
{
  "device": "pic32-irrigation-001",
  "adc_raw": 512,
  "adc_max": 1023,
  "voltage_V": 1.652,
  "percent": 50
}
```

When only the raw ADC value is received, the browser calculates voltage and percentage using a 10-bit ADC range (`0..1023`) and a `3.3 V` reference.

## Run locally on Windows

Open PowerShell in the repository root and run:

```powershell
py -m http.server 8080
```

Open:

```text
http://localhost:8080/dashboard/
```

Stop the server with `Ctrl+C`.

## Connect to HiveMQ Cloud

1. Create a separate dashboard username and password in HiveMQ Cloud.
2. Give it publish and subscribe permission for `pic32/irrigation/#`.
3. Open the dashboard and select **MQTT disconnected**.
4. Enter the HiveMQ hostname, WebSocket port `8884`, username, and password.
5. Select **Connect securely**.

The PIC32 uses MQTT over TLS on port `8883`. The browser must use MQTT over secure WebSocket on port `8884`.

Credentials are entered at runtime. They are not included in the source code and are not saved to `localStorage`.

## Main files

- `index.html` defines the page structure.
- `styles.css` controls the responsive design.
- `app.js` connects to MQTT, parses telemetry, sends commands, draws the chart, and updates the relays.
