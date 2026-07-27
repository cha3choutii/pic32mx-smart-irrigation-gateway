#ifndef IRRIGATION_CONTROLLER_H
#define IRRIGATION_CONTROLLER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define IRRIGATION_ZONE_COUNT                 3U
#define IRRIGATION_TELEMETRY_PERIOD_MS        5000U
#define IRRIGATION_TELEMETRY_PERIOD_SECONDS   5U
#define IRRIGATION_DEFAULT_THRESHOLD_PCT      40U
#define IRRIGATION_DEFAULT_TARGET_PCT         65U
#define IRRIGATION_DEFAULT_MAX_RUNTIME_S      45U
#define IRRIGATION_MAX_MANUAL_RUNTIME_S       300U

typedef enum
{
    IRRIGATION_MODE_MANUAL = 0,
    IRRIGATION_MODE_AUTO
} IRRIGATION_MODE;

typedef enum
{
    IRRIGATION_COMMAND_REJECTED = 0,
    IRRIGATION_COMMAND_ACCEPTED
} IRRIGATION_COMMAND_RESULT;

void IRRIGATION_Initialize(void);
void IRRIGATION_Tasks(void);

/*
 * MQTT commands:
 *   MODE=AUTO | MODE=MANUAL
 *   TELEMETRY=ON | TELEMETRY=OFF
 *   SET=THRESHOLD:40 | SET=TARGET:65 | SET=MAX_RUNTIME:45
 *   RELAY1=ON:30 | RELAY1=OFF (relay 1 pump, relays 2..4 valves)
 *   STATUS | POT=STATUS | RESET_ALARM | ALL=OFF
 *   SIM=RAIN:ON | SIM=RAIN:OFF | SIM=RAIN:AUTO
 *   SIM=TANK:LOW | SIM=TANK:FULL | SIM=TANK:AUTO
 */
IRRIGATION_COMMAND_RESULT IRRIGATION_CommandExecute(
    const char *command,
    char *acknowledgement,
    size_t acknowledgementSize);

IRRIGATION_MODE IRRIGATION_ModeGet(void);
bool IRRIGATION_PublishingIsEnabled(void);
uint8_t IRRIGATION_SoilPercentGet(uint8_t zoneNumber);
uint8_t IRRIGATION_ActiveZoneGet(void);

#ifdef __cplusplus
}
#endif

#endif /* IRRIGATION_CONTROLLER_H */
