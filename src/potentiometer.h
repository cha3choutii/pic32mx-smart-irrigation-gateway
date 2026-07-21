#ifndef POTENTIOMETER_H
#define POTENTIOMETER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Sim32-iot4 potentiometer sensor configuration.
 *
 * Board signal path:
 *   A1 connector input -> CD4052 with MUXA=0/MUXB=0
 *   -> ANA_TENSION -> PIC32MX795 AN7/RB7.
 */
#define POTENTIOMETER_ADC_MAX_VALUE          1023U
#define POTENTIOMETER_REFERENCE_MV           3300U
#define POTENTIOMETER_PUBLISH_PERIOD_MS      15000U
#define POTENTIOMETER_PUBLISH_PERIOD_SECONDS 15U
#define POTENTIOMETER_SAMPLE_TIME_MS         1U
#define POTENTIOMETER_TELEMETRY_SIZE         224U

typedef enum
{
    POTENTIOMETER_STATE_WAIT_INTERVAL = 0,
    POTENTIOMETER_STATE_SAMPLING,
    POTENTIOMETER_STATE_WAIT_RESULT,
    POTENTIOMETER_STATE_QUEUE_TELEMETRY
} POTENTIOMETER_STATES;

typedef enum
{
    POTENTIOMETER_COMMAND_NOT_HANDLED = 0,
    POTENTIOMETER_COMMAND_ACCEPTED,
    POTENTIOMETER_COMMAND_REJECTED
} POTENTIOMETER_COMMAND_RESULT;

typedef struct
{
    POTENTIOMETER_STATES state;
    uint32_t stateStartTicks;
    uint32_t lastPublishTicks;
    uint16_t rawValue;
    uint16_t voltageMv;
    uint8_t percent;
    bool publishingEnabled;
    bool immediatePublishRequested;
    char telemetry[POTENTIOMETER_TELEMETRY_SIZE];
} POTENTIOMETER_DATA;

void POTENTIOMETER_Initialize(void);
void POTENTIOMETER_Tasks(void);

/*
 * Commands accepted on MQTT_COMMAND_TOPIC:
 *   ON or POT=ON       Start publishing and send a new reading immediately.
 *   OFF or POT=OFF     Stop future potentiometer telemetry.
 *   POT=STATUS         Return current state and last measured value.
 */
POTENTIOMETER_COMMAND_RESULT POTENTIOMETER_CommandExecute(
    const char *command,
    char *acknowledgement,
    size_t acknowledgementSize);

bool POTENTIOMETER_PublishingIsEnabled(void);
uint16_t POTENTIOMETER_RawValueGet(void);
uint16_t POTENTIOMETER_VoltageMvGet(void);
uint8_t POTENTIOMETER_PercentGet(void);

#ifdef __cplusplus
}
#endif

#endif /* POTENTIOMETER_H */
