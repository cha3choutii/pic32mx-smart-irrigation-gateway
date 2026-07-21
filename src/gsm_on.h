#ifndef GSM_ON_H
#define GSM_ON_H

#include <stdint.h>
#include <stdbool.h>
#include "configuration.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    GSM_ON_STATE_INIT = 0,
    GSM_ON_STATE_POWER_OFF_WAIT,
    GSM_ON_STATE_SUPPLY_STABILIZE,
    GSM_ON_STATE_PWRKEY_LOW,
    GSM_ON_STATE_BOOT_WAIT,

    GSM_ON_STATE_AT_SEND,
    GSM_ON_STATE_AT_WAIT,
    GSM_ON_STATE_ECHO_OFF_SEND,
    GSM_ON_STATE_ECHO_OFF_WAIT,
    GSM_ON_STATE_CMEE_SEND,
    GSM_ON_STATE_CMEE_WAIT,
    GSM_ON_STATE_ID_SEND,
    GSM_ON_STATE_ID_WAIT,
    GSM_ON_STATE_FUNCTION_SEND,
    GSM_ON_STATE_FUNCTION_WAIT,
    GSM_ON_STATE_SIM_SEND,
    GSM_ON_STATE_SIM_WAIT,
    GSM_ON_STATE_SIM_PIN_SEND,
    GSM_ON_STATE_SIM_PIN_WAIT,
    GSM_ON_STATE_SIGNAL_SEND,
    GSM_ON_STATE_SIGNAL_WAIT,
    GSM_ON_STATE_OPERATOR_SEND,
    GSM_ON_STATE_OPERATOR_WAIT,
    GSM_ON_STATE_CEREG_URC_SEND,
    GSM_ON_STATE_CEREG_URC_WAIT,
    GSM_ON_STATE_CEREG_SEND,
    GSM_ON_STATE_CEREG_WAIT,

    GSM_ON_STATE_APN_SEND,
    GSM_ON_STATE_APN_WAIT,
    GSM_ON_STATE_ATTACH_QUERY_SEND,
    GSM_ON_STATE_ATTACH_QUERY_WAIT,
    GSM_ON_STATE_ATTACH_SEND,
    GSM_ON_STATE_ATTACH_WAIT,
    GSM_ON_STATE_PDP_QUERY_SEND,
    GSM_ON_STATE_PDP_QUERY_WAIT,
    GSM_ON_STATE_PDP_ACTIVATE_SEND,
    GSM_ON_STATE_PDP_ACTIVATE_WAIT,
    GSM_ON_STATE_IP_SEND,
    GSM_ON_STATE_IP_WAIT,

    GSM_ON_STATE_READY,
    GSM_ON_STATE_MONITOR_REG_SEND,
    GSM_ON_STATE_MONITOR_REG_WAIT,
    GSM_ON_STATE_MONITOR_IP_SEND,
    GSM_ON_STATE_MONITOR_IP_WAIT,

    GSM_ON_STATE_RETRY_WAIT,
    GSM_ON_STATE_POWER_CYCLE_WAIT,
    GSM_ON_STATE_FATAL_BACKOFF
} GSM_ON_STATES;

typedef struct
{
    GSM_ON_STATES state;
    GSM_ON_STATES retryTarget;
    uint32_t stateStartTicks;
    uint32_t retryDelayMs;
    uint8_t atRetries;
    uint8_t simRetries;
    uint8_t registrationRetries;
    uint8_t dataRetries;
    uint8_t powerCycles;
    bool stageAReady;
    bool stageBReady;
    bool restartMonitoringEnabled;
    bool externalCommandLock;
} GSM_ON_DATA;

void GSM_ON_Initialize(void);
void GSM_ON_Tasks(void);

bool GSM_ON_StageAReady(void);
bool GSM_ON_StageBReady(void);
GSM_ON_STATES GSM_ON_StateGet(void);

/* Exclusive AT-command channel used by the MQTT state machine. */
bool GSM_ON_CommandLockAcquire(void);
void GSM_ON_CommandLockRelease(void);
bool GSM_ON_CommandLockHeld(void);

#ifdef __cplusplus
}
#endif

#endif /* GSM_ON_H */
