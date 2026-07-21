PIC32MX795 + A7682E + HiveMQ Cloud MQTT/TLS v1.3
=================================================

PURPOSE OF THIS VERSION
-----------------------
Version 1.3 keeps the working v1.2 bidirectional MQTT connection and adds
fail-safe control of all four Sim32-iot4 relays.

RELAY MAPPING
-------------
MQTT name   Board relay   PIC32MX795 output   Contact pair
RELAY1      K1            RD1 / S1_PIC        SA1 - SB1
RELAY2      K2            RD2 / S2_PIC        SA2 - SB2
RELAY3      K3            RD3 / S3_PIC        SA3 - SB3
RELAY4      K4            RD4 / S4_PIC        SA4 - SB4

The RD1-RD4 outputs are active HIGH. All four output latches are forced LOW
before their pins are enabled, so every relay starts OFF.

IMPORTANT ELECTRICAL FACT
-------------------------
SAx/SBx are relay contacts. They do not generate power for a valve. They only
open or close an external valve/pump circuit. Test relay clicking and contact
continuity with the real load disconnected first.

MQTT TOPICS
-----------
PC -> PIC: pic32/irrigation/command
PIC -> PC: pic32/irrigation/ack
PIC -> PC: pic32/irrigation/telemetry

The PC may subscribe to pic32/irrigation/# to see every message.

SUPPORTED COMMANDS
------------------
Commands are uppercase and contain no spaces.

RELAY1=ON
  Turn K1 ON for five seconds, then automatically turn it OFF.

RELAY1=ON:30
  Turn K1 ON for 30 seconds, then automatically turn it OFF.
  Allowed duration: 1 to 3600 seconds.

RELAY1=OFF
  Turn K1 OFF immediately.

Use RELAY2, RELAY3 or RELAY4 for the other channels.

ALL=OFF
  Emergency command that immediately turns every relay OFF.

STATUS
  Return the current ON/OFF state of all four relays.

PING
  Keep the v1.2 communication test. The response is PONG.

There is deliberately no ALL=ON command.

EXAMPLE ACKNOWLEDGEMENTS
------------------------
Command: RELAY2=ON:30
Ack:     {"ok":true,"relay":2,"state":"ON","duration_s":30}

Automatic shutdown event:
{"event":"timeout","relay":2,"state":"OFF"}

Command: RELAY2=OFF
Ack:     {"ok":true,"relay":2,"state":"OFF"}

Command: STATUS
Ack:     {"ok":true,"r1":0,"r2":0,"r3":0,"r4":0}

Invalid commands return an error acknowledgement instead of changing GPIO.

HIVEMQ CLOUD PERMISSIONS
------------------------
The PIC credential requires:

- SUBSCRIBE: pic32/irrigation/command
- PUBLISH:   pic32/irrigation/ack
- PUBLISH:   pic32/irrigation/telemetry

BUILD AND PROGRAM
-----------------
1. Open picMX795_smart_irrigation.X in MPLAB X.
2. Run Clean and Build Project.
3. Program the newly generated production HEX using PICkit 5.
4. Open UART6 diagnostics with the same serial settings as v1.2.

FIRST SAFE HARDWARE TEST
------------------------
Do not connect a valve, pump or mains voltage yet.

1. Connect the PIC and modem normally.
2. Subscribe the PC client to pic32/irrigation/#.
3. Publish STATUS to pic32/irrigation/command.
4. Confirm that r1-r4 are all 0.
5. Publish RELAY1=ON.
6. K1 should click ON and the ON acknowledgement should arrive.
7. Five seconds later K1 must click OFF and a timeout event must arrive.
8. Check SA1-SB1 with a multimeter continuity test.
9. Repeat one relay at a time for K2, K3 and K4.

EXPECTED UART6 EXAMPLE
----------------------
[MQTT RX] Topic: pic32/irrigation/command
[MQTT RX] Payload: RELAY1=ON
[COMMAND] Relay command accepted. Acknowledgement queued.
[MQTT] Publish OK: pic32/irrigation/ack
[RELAY] Automatic shutdown completed. Event queued for MQTT.
[MQTT] Publish OK: pic32/irrigation/ack

MQTT-CLI EXAMPLES
-----------------
Replace the placeholders.

Subscriber:
mqtt sub -h YOUR_CLUSTER.s1.eu.hivemq.cloud -p 8883 -s -u YOUR_USER -pw YOUR_PASSWORD -t "pic32/irrigation/#"

Five-second K1 test:
mqtt pub -h YOUR_CLUSTER.s1.eu.hivemq.cloud -p 8883 -s -u YOUR_USER -pw YOUR_PASSWORD -t "pic32/irrigation/command" -m "RELAY1=ON"

Thirty-second K2 command:
mqtt pub -h YOUR_CLUSTER.s1.eu.hivemq.cloud -p 8883 -s -u YOUR_USER -pw YOUR_PASSWORD -t "pic32/irrigation/command" -m "RELAY2=ON:30"

Emergency shutdown:
mqtt pub -h YOUR_CLUSTER.s1.eu.hivemq.cloud -p 8883 -s -u YOUR_USER -pw YOUR_PASSWORD -t "pic32/irrigation/command" -m "ALL=OFF"

SAFETY AND SECURITY
-------------------
- The local automatic-shutdown timer continues even when MQTT disconnects.
- Maximum allowed ON time is one hour.
- Every reboot starts with all relays OFF.
- MQTT_TLS_AUTH_MODE is still 0 for development; the broker certificate is not
  yet verified.
- Do not commit the real MQTT password to a public Git repository.
