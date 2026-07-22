# PIC32 Potentiometer MQTT Dashboard

A ready-to-use browser dashboard for the PIC32MX795 irrigation project.

## Current MQTT contract

- Telemetry topic: `pic32/irrigation/telemetry`
- Command topic: `pic32/irrigation/command`
- Acknowledgement topic: `pic32/irrigation/ack`
- Telemetry payload: `POT+0` to `POT+1023`
- Commands: `ON` and `OFF`
- Expected period while ON: 15 seconds

## Security first

Create a **separate HiveMQ credential for the dashboard**. Do not publish the PIC32 username or password in GitHub.

The dashboard asks for the username and password at runtime. They stay in the current browser tab and are not stored in these files.

Recommended dashboard permission scope:

- Subscribe: `pic32/irrigation/telemetry`
- Subscribe: `pic32/irrigation/ack`
- Publish: `pic32/irrigation/command`

## Test locally on Windows

Open PowerShell in this folder and run:

```powershell
py -m http.server 8080
```

Then open:

```text
http://localhost:8080
```

Enter the HiveMQ dashboard credential and click **Connect dashboard**.

The broker WebSocket connection is:

```text
wss://671fd204cecd4669bc79f3058a207556.s1.eu.hivemq.cloud:8884/mqtt
```

## Put it online with GitHub Pages

1. Create a new GitHub repository, for example `pic32-irrigation-dashboard`.
2. Upload every file and folder from this dashboard package.
3. Open the repository **Settings**.
4. Open **Pages**.
5. Under **Build and deployment**, choose **Deploy from a branch**.
6. Select the `main` branch and `/(root)` folder.
7. Save and wait for the deployment URL.

Do not add usernames or passwords to `index.html`, `app.js`, commits, screenshots, or repository secrets. This static dashboard does not need credentials during deployment; users enter them in the browser.

## Troubleshooting

### Connection fails

- Confirm HiveMQ Cloud is running.
- Confirm WebSocket port `8884`, not MQTT TLS port `8883`.
- Confirm the URL uses `wss://` and ends in `/mqtt`.
- Confirm the dashboard credential has appropriate permissions.
- Ensure another client is not using the same fixed client ID. This dashboard generates a random client ID automatically.

### Connected but no values

- Subscribe with HiveMQ Web Client to `pic32/irrigation/telemetry` and confirm the PIC32 sends `POT+value`.
- Confirm the topic fields in the dashboard exactly match the firmware.
- Send `ON` from the dashboard and wait up to 15 seconds.

### Buttons do not affect the PIC32

- Confirm the dashboard credential can publish to `pic32/irrigation/command`.
- Confirm the PIC32 is subscribed to the exact same command topic.
- Watch the UART log for the incoming MQTT command.
