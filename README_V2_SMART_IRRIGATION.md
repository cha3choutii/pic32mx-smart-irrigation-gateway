# PIC32MX795 Smart Irrigation Firmware v2

This version turns the existing MQTT potentiometer demonstration into a complete three-zone irrigation prototype.

## Hardware used now

- SIM32-IoT4 with PIC32MX795F512L
- A7682E LTE modem
- Potentiometer on analog input `A1` as soil-moisture sensor 1
- Four onboard relays:
  - `K1 / S1_PIC / RD2`: water pump
  - `K2 / S2_PIC / RD3`: valve 1
  - `K3 / S3_PIC / RD4`: valve 2
  - `K4 / S4_PIC / RD5`: valve 3

The relay mapping above comes from the SIM32-IoT4 schematic. The older `RD1–RD4` comment was wrong; the implementation's `RD2–RD5` mapping was correct.

## Dynamic sensor simulation

The PIC32 reads the real potentiometer every 250 ms. Once per second it updates the missing prototype sensors:

- Soil 2 and soil 3 slowly dry when idle.
- A simulated soil value rises only when its own valve and the pump are on.
- Temperature moves smoothly between 23.5 °C and 31.5 °C.
- Tank level falls while the pump runs and refills slowly while stopped.
- Flow is around 2.25 L/min only when the pump and exactly one valve are on.
- Rain appears during a repeating simulated weather cycle.

A complete JSON snapshot is published every 5 seconds.

## Automatic mode

1. Wait until a zone is below the start threshold.
2. Open only that zone's valve.
3. Wait 1 second.
4. Start the pump.
5. Stop at the target moisture or maximum runtime.
6. Stop the pump.
7. Wait 1 second and close the valve.
8. Cool down before selecting another zone.

Default parameters:

- Start below: 40%
- Stop at: 65%
- Maximum watering time: 45 seconds

## Safety behavior

- Pump cannot start with zero or multiple valves open.
- Only one zone can be active.
- Low tank stops all outputs.
- No flow for 3 seconds stops all outputs.
- Manual outputs have a PIC32-enforced automatic OFF timeout.
- `ALL=OFF` stops everything and changes the mode to MANUAL.
- A latched alarm must be cleared with `RESET_ALARM` after the unsafe condition is removed.

## Important files

- `src/main.c`: application entry point.
- `src/potentiometer.c`: real soil-1 ADC acquisition.
- `src/irrigation_controller.c`: dynamic simulation, AUTO/MANUAL logic, safety and telemetry.
- `src/relay_control.c`: physical K1–K4 output driver and timers.
- `src/mqtt_client.c`: HiveMQ connection, subscription, command routing and publication.
- `src/config/default/tasks.c`: non-blocking task order.

## Before building

Copy:

```text
src/mqtt_credentials.example.h
```

to:

```text
src/mqtt_credentials.h
```

Set:

```c
#define MQTT_BROKER_HOST "your-cluster.s1.eu.hivemq.cloud"
#define MQTT_USERNAME    "your-device-username"
#define MQTT_PASSWORD    "your-device-password"
```

`mqtt_credentials.h` is intentionally excluded from the distributable project.

Open `picMX795_smart_irrigation.X` in MPLAB X, choose XC32 v5.10 and clean-build before programming the PIC32.

## Safe actuator testing

Test with the relay LEDs or low-power demonstration loads first. Do not connect a pump until:

- K1–K4 have been physically matched to dashboard outputs.
- The pump and valves use an external fused supply.
- DC inductive loads have suitable flyback protection.
- `ALL=OFF`, relay timeouts and MANUAL mode work reliably.
