# PIC32MX Smart Irrigation Gateway

## Overview

This project implements a PIC32MX-based smart irrigation gateway for remote agricultural monitoring and control.

The system reads field sensors, controls irrigation actuators, communicates with a remote MQTT server through a GSM/4G module, detects faults locally, logs events, and supports future expansion through CAN field nodes.

## Main Features

- GSM/4G remote communication using MQTT
- ADC sensor acquisition: soil moisture, pressure, water level, battery voltage
- I2C sensors: temperature, humidity, RTC, configuration EEPROM
- SPI microSD data logging
- CAN bus expansion for pump/valve/sensor nodes
- Manual, automatic, fault, and offline operating modes
- Fault protection: low water, pressure anomaly, communication loss, emergency stop
- Designed for future multi-zone irrigation and weather-based decision-making

## Current Status

Project setup phase.

## Hardware Target

- MCU: PIC32MZ1024EFM100
- Toolchain: MPLAB XC32
- Editor: VS Code with MPLAB Extensions
