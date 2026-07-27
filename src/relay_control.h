#ifndef RELAY_CONTROL_H
#define RELAY_CONTROL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RELAY_CONTROL_CHANNEL_COUNT       4U
#define RELAY_CONTROL_DEFAULT_ON_SECONDS  5U
#define RELAY_CONTROL_MAX_ON_SECONDS      3600U

void RELAY_CONTROL_Initialize(void);
void RELAY_CONTROL_Tasks(void);

/*
 * Supported commands:
 *   RELAY1=ON          (default five-second automatic shutdown)
 *   RELAY1=ON:30       (automatic shutdown after 30 seconds)
 *   RELAY1=OFF
 *   ALL=OFF
 *   STATUS
 *
 * RELAY1 may be replaced by RELAY2, RELAY3 or RELAY4.
 * An acknowledgement JSON string is written for both accepted and rejected
 * commands. The return value is true only when the command was accepted.
 */
bool RELAY_CONTROL_CommandExecute(const char *command,
                                  char *acknowledgement,
                                  size_t acknowledgementSize);

/* Reads one automatic-shutdown event, when available. */
bool RELAY_CONTROL_EventRead(char *eventPayload, size_t eventPayloadSize);

/*
 * Low-level actuator API used by the irrigation safety controller.
 * The public MQTT command path must go through IRRIGATION_CommandExecute;
 * these functions do not apply irrigation interlocks by themselves.
 */
bool RELAY_CONTROL_SetTimed(uint8_t relayNumber, uint32_t durationSeconds);
bool RELAY_CONTROL_SetOff(uint8_t relayNumber);
bool RELAY_CONTROL_IsOn(uint8_t relayNumber);
uint32_t RELAY_CONTROL_RemainingSeconds(uint8_t relayNumber);
void RELAY_CONTROL_AllOff(void);

#ifdef __cplusplus
}
#endif

#endif /* RELAY_CONTROL_H */
