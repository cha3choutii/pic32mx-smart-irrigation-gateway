# PIC32MX795 Smart Irrigation Gateway

## Overview

This repository contains a working embedded prototype for remote irrigation monitoring and control.

The system is built around a PIC32MX795F512L on the Sim32-iot4 board and communicates with HiveMQ Cloud through a SIMCom A7682E LTE modem.

## Verified Baseline - v1.4

The current firmware supports:

- LTE registration and packet-data connection

- Secure MQTT connection to HiveMQ Cloud

- MQTT publishing and subscription

- Potentiometer acquisition through the PIC32 ADC

- Potentiometer telemetry publishing every 15 seconds

- Remote `ON` and `OFF` commands for enabling or stopping telemetry

- MQTT relay-control command handling

- Diagnostic output through UART6

- GSM modem communication through UART1

- Automatic MQTT reconnection handling

The potentiometer is currently used as a test sensor before integrating real irrigation sensors.

## Hardware

- MCU: PIC32MX795F512L

- Development board: Sim32-iot4

- Cellular modem: SIMCom A7682E

- Test sensor: 10 kOhm potentiometer

- Outputs: relay-control interface

- Programmer/debugger: PICkit 5

## Software

- MPLAB X IDE

- MPLAB Code Configurator / Harmony-generated drivers

- MPLAB XC32 compiler

- HiveMQ Cloud MQTT broker

## Repository Structure

- `src/` - application firmware and generated Harmony source files

- `picMX795_smart_irrigation.X/` - MPLAB X project

- `docs/` - architecture, protocols and test documentation

- `hardware/` - wiring and bill-of-materials documentation

- `dashboard/` - future dashboard integration

- `scripts/` - future test and development utilities

## MQTT Credentials

Real MQTT credentials are stored locally in:

`src/mqtt_credentials.h`

This file is intentionally excluded from Git.

The repository contains:

`src/mqtt_credentials.example.h`

Copy the example file, rename it to `mqtt_credentials.h`, and enter the required broker credentials before building.

Never commit the real credentials file.

## Current Limitations

The following features are planned but are not part of the verified v1.4 baseline:

- Real soil-moisture, pressure and water-level sensors

- Automatic irrigation decisions

- Pump and valve protection

- microSD event logging

- CAN field nodes

- Offline irrigation mode

- Multi-zone irrigation

- Weather-based control

## Next Development Stage

The next stage is to replace the potentiometer with a calibrated soil-moisture sensor and define safe automatic relay-control rules.
