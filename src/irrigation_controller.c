#include "definitions.h"
#include "irrigation_controller.h"
#include "mqtt_client.h"
#include "mqtt_config.h"
#include "potentiometer.h"
#include "relay_control.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IRRIGATION_TELEMETRY_SIZE              480U
#define IRRIGATION_VALVE_OPEN_DELAY_MS         1000U
#define IRRIGATION_VALVE_CLOSE_DELAY_MS        1000U
#define IRRIGATION_AUTO_COOLDOWN_MS             10000U
#define IRRIGATION_FLOW_GRACE_MS                3000U
#define IRRIGATION_MIN_FLOW_CENTILPM            20U
#define IRRIGATION_MIN_TANK_PCT                 15U
#define IRRIGATION_SIMULATION_STEP_MS           1000U
#define IRRIGATION_SIMULATED_RAIN_CYCLE_S       90U
#define IRRIGATION_SIMULATED_RAIN_START_S       60U
#define IRRIGATION_SIMULATED_RAIN_END_S         74U

typedef enum
{
    AUTO_STATE_IDLE = 0,
    AUTO_STATE_OPENING_VALVE,
    AUTO_STATE_WATERING,
    AUTO_STATE_CLOSING_VALVE,
    AUTO_STATE_COOLDOWN
} AUTO_STATE;

typedef enum
{
    RAIN_OVERRIDE_AUTO = 0,
    RAIN_OVERRIDE_OFF,
    RAIN_OVERRIDE_ON
} RAIN_OVERRIDE;

typedef enum
{
    TANK_OVERRIDE_AUTO = 0,
    TANK_OVERRIDE_LOW,
    TANK_OVERRIDE_FULL
} TANK_OVERRIDE;

typedef enum
{
    ALARM_NONE = 0,
    ALARM_NO_VALVE,
    ALARM_MULTIPLE_VALVES,
    ALARM_NO_FLOW,
    ALARM_TANK_LOW
} ALARM_CODE;

typedef struct
{
    IRRIGATION_MODE mode;
    AUTO_STATE autoState;
    RAIN_OVERRIDE rainOverride;
    TANK_OVERRIDE tankOverride;
    ALARM_CODE alarm;
    uint32_t lastServiceTicks;
    uint32_t simulationAccumulatorMs;
    uint32_t telemetryAccumulatorMs;
    uint32_t autoStateElapsedMs;
    uint32_t flowFailureElapsedMs;
    uint32_t rainCycleSeconds;
    uint32_t randomState;
    uint16_t soilTenths[IRRIGATION_ZONE_COUNT];
    uint16_t tankTenths;
    uint16_t flowCentiLpm;
    int16_t temperatureTenths;
    int8_t temperatureDirection;
    uint8_t temperatureStepDivider;
    uint8_t thresholdPercent;
    uint8_t targetPercent;
    uint16_t maxRuntimeSeconds;
    uint8_t activeZone;
    bool raining;
    bool publishingEnabled;
    bool immediateTelemetry;
    char telemetry[IRRIGATION_TELEMETRY_SIZE];
} IRRIGATION_DATA;

static IRRIGATION_DATA irrigationData;

static const char *ModeText(void)
{
    return irrigationData.mode == IRRIGATION_MODE_AUTO ? "AUTO" : "MANUAL";
}

static const char *AlarmText(void)
{
    switch (irrigationData.alarm)
    {
        case ALARM_NO_VALVE:
            return "NO_VALVE";
        case ALARM_MULTIPLE_VALVES:
            return "MULTIPLE_VALVES";
        case ALARM_NO_FLOW:
            return "NO_FLOW";
        case ALARM_TANK_LOW:
            return "TANK_LOW";
        case ALARM_NONE:
        default:
            return "NONE";
    }
}

static uint32_t RandomNext(void)
{
    irrigationData.randomState =
        (irrigationData.randomState * 1664525UL) + 1013904223UL;
    return irrigationData.randomState;
}

static uint8_t ValveCount(void)
{
    uint8_t count = 0U;
    uint8_t relayNumber;

    for (relayNumber = 2U; relayNumber <= 4U; relayNumber++)
    {
        if (RELAY_CONTROL_IsOn(relayNumber))
        {
            count++;
        }
    }
    return count;
}

static uint8_t OpenValveZone(void)
{
    uint8_t zone;

    for (zone = 1U; zone <= IRRIGATION_ZONE_COUNT; zone++)
    {
        if (RELAY_CONTROL_IsOn((uint8_t)(zone + 1U)))
        {
            return zone;
        }
    }
    return 0U;
}

static void AllActuatorsOff(void)
{
    RELAY_CONTROL_AllOff();
    irrigationData.activeZone = 0U;
    irrigationData.autoState = AUTO_STATE_IDLE;
    irrigationData.autoStateElapsedMs = 0U;
    irrigationData.flowFailureElapsedMs = 0U;
}

static void AlarmSet(ALARM_CODE alarm)
{
    irrigationData.alarm = alarm;
    AllActuatorsOff();
    irrigationData.immediateTelemetry = true;
}

static uint8_t SoilPercent(uint8_t index)
{
    return (uint8_t)((irrigationData.soilTenths[index] + 5U) / 10U);
}

static void SimulatedRainUpdate(void)
{
    if (irrigationData.rainOverride == RAIN_OVERRIDE_ON)
    {
        irrigationData.raining = true;
    }
    else if (irrigationData.rainOverride == RAIN_OVERRIDE_OFF)
    {
        irrigationData.raining = false;
    }
    else
    {
        irrigationData.raining =
            (irrigationData.rainCycleSeconds >=
             IRRIGATION_SIMULATED_RAIN_START_S) &&
            (irrigationData.rainCycleSeconds <=
             IRRIGATION_SIMULATED_RAIN_END_S);
    }
}

static void SimulationStep(void)
{
    const bool pumpOn = RELAY_CONTROL_IsOn(1U);
    const uint8_t openZone = OpenValveZone();
    uint8_t index;

    if (POTENTIOMETER_IsValid())
    {
        irrigationData.soilTenths[0] =
            (uint16_t)POTENTIOMETER_PercentGet() * 10U;
    }

    for (index = 1U; index < IRRIGATION_ZONE_COUNT; index++)
    {
        const bool wateringThisZone =
            pumpOn && (openZone == (uint8_t)(index + 1U));

        if (wateringThisZone)
        {
            const uint16_t rise =
                (uint16_t)(12U + (RandomNext() % 7U));
            irrigationData.soilTenths[index] =
                (uint16_t)((irrigationData.soilTenths[index] + rise > 1000U) ?
                           1000U :
                           irrigationData.soilTenths[index] + rise);
        }
        else if (irrigationData.soilTenths[index] > 50U)
        {
            irrigationData.soilTenths[index]--;
        }
    }

    irrigationData.temperatureStepDivider++;
    if (irrigationData.temperatureStepDivider >= 5U)
    {
        irrigationData.temperatureStepDivider = 0U;
        irrigationData.temperatureTenths +=
            irrigationData.temperatureDirection;
        if (irrigationData.temperatureTenths >= 315)
        {
            irrigationData.temperatureTenths = 315;
            irrigationData.temperatureDirection = -1;
        }
        else if (irrigationData.temperatureTenths <= 235)
        {
            irrigationData.temperatureTenths = 235;
            irrigationData.temperatureDirection = 1;
        }
    }

    if (irrigationData.tankOverride == TANK_OVERRIDE_LOW)
    {
        irrigationData.tankTenths = 50U;
    }
    else if (irrigationData.tankOverride == TANK_OVERRIDE_FULL)
    {
        irrigationData.tankTenths = 1000U;
    }
    else if (pumpOn)
    {
        irrigationData.tankTenths =
            irrigationData.tankTenths > 2U ?
            (uint16_t)(irrigationData.tankTenths - 2U) : 0U;
    }
    else if (irrigationData.tankTenths < 900U)
    {
        irrigationData.tankTenths++;
    }

    if (pumpOn && (ValveCount() == 1U) &&
        (irrigationData.tankTenths >
         (IRRIGATION_MIN_TANK_PCT * 10U)))
    {
        const int32_t jitter = (int32_t)(RandomNext() % 25U) - 12;
        irrigationData.flowCentiLpm = (uint16_t)(225 + jitter);
    }
    else
    {
        irrigationData.flowCentiLpm = 0U;
    }

    irrigationData.rainCycleSeconds =
        (irrigationData.rainCycleSeconds + 1U) %
        IRRIGATION_SIMULATED_RAIN_CYCLE_S;
    SimulatedRainUpdate();
}

static bool AutoConditionsAllowStart(void)
{
    return POTENTIOMETER_IsValid() &&
           !irrigationData.raining &&
           (irrigationData.tankTenths >
            (IRRIGATION_MIN_TANK_PCT * 10U)) &&
           (irrigationData.alarm == ALARM_NONE);
}

static uint8_t DryZoneFind(void)
{
    uint8_t index;

    for (index = 0U; index < IRRIGATION_ZONE_COUNT; index++)
    {
        if (SoilPercent(index) < irrigationData.thresholdPercent)
        {
            return (uint8_t)(index + 1U);
        }
    }
    return 0U;
}

static void AutoService(uint32_t elapsedMs)
{
    uint8_t requestedZone;

    if (irrigationData.mode != IRRIGATION_MODE_AUTO)
    {
        return;
    }

    irrigationData.autoStateElapsedMs += elapsedMs;

    if (irrigationData.raining &&
        (irrigationData.autoState != AUTO_STATE_IDLE) &&
        (irrigationData.autoState != AUTO_STATE_COOLDOWN))
    {
        AllActuatorsOff();
        irrigationData.autoState = AUTO_STATE_COOLDOWN;
        irrigationData.autoStateElapsedMs = 0U;
        irrigationData.immediateTelemetry = true;
        return;
    }

    switch (irrigationData.autoState)
    {
        case AUTO_STATE_IDLE:
            if (!AutoConditionsAllowStart())
            {
                return;
            }

            requestedZone = DryZoneFind();
            if (requestedZone != 0U)
            {
                irrigationData.activeZone = requestedZone;
                (void)RELAY_CONTROL_SetTimed(
                    (uint8_t)(requestedZone + 1U),
                    (uint32_t)irrigationData.maxRuntimeSeconds + 10U);
                irrigationData.autoState = AUTO_STATE_OPENING_VALVE;
                irrigationData.autoStateElapsedMs = 0U;
                irrigationData.immediateTelemetry = true;
            }
            break;

        case AUTO_STATE_OPENING_VALVE:
            if (irrigationData.autoStateElapsedMs >=
                IRRIGATION_VALVE_OPEN_DELAY_MS)
            {
                (void)RELAY_CONTROL_SetTimed(
                    1U,
                    irrigationData.maxRuntimeSeconds);
                irrigationData.autoState = AUTO_STATE_WATERING;
                irrigationData.autoStateElapsedMs = 0U;
                irrigationData.flowFailureElapsedMs = 0U;
                irrigationData.immediateTelemetry = true;
            }
            break;

        case AUTO_STATE_WATERING:
            if ((irrigationData.activeZone == 0U) ||
                (SoilPercent(
                    (uint8_t)(irrigationData.activeZone - 1U)) >=
                 irrigationData.targetPercent) ||
                (irrigationData.autoStateElapsedMs >=
                 ((uint32_t)irrigationData.maxRuntimeSeconds * 1000U)))
            {
                (void)RELAY_CONTROL_SetOff(1U);
                irrigationData.autoState = AUTO_STATE_CLOSING_VALVE;
                irrigationData.autoStateElapsedMs = 0U;
                irrigationData.immediateTelemetry = true;
            }
            break;

        case AUTO_STATE_CLOSING_VALVE:
            if (irrigationData.autoStateElapsedMs >=
                IRRIGATION_VALVE_CLOSE_DELAY_MS)
            {
                if (irrigationData.activeZone != 0U)
                {
                    (void)RELAY_CONTROL_SetOff(
                        (uint8_t)(irrigationData.activeZone + 1U));
                }
                irrigationData.activeZone = 0U;
                irrigationData.autoState = AUTO_STATE_COOLDOWN;
                irrigationData.autoStateElapsedMs = 0U;
                irrigationData.immediateTelemetry = true;
            }
            break;

        case AUTO_STATE_COOLDOWN:
            if (irrigationData.autoStateElapsedMs >=
                IRRIGATION_AUTO_COOLDOWN_MS)
            {
                irrigationData.autoState = AUTO_STATE_IDLE;
                irrigationData.autoStateElapsedMs = 0U;
            }
            break;

        default:
            AllActuatorsOff();
            break;
    }
}

static void SafetyService(uint32_t elapsedMs)
{
    const bool pumpOn = RELAY_CONTROL_IsOn(1U);
    const uint8_t valveCount = ValveCount();

    if (valveCount > 1U)
    {
        AlarmSet(ALARM_MULTIPLE_VALVES);
        return;
    }

    if (pumpOn && (valveCount == 0U))
    {
        AlarmSet(ALARM_NO_VALVE);
        return;
    }

    if (pumpOn &&
        (irrigationData.tankTenths <=
         (IRRIGATION_MIN_TANK_PCT * 10U)))
    {
        AlarmSet(ALARM_TANK_LOW);
        return;
    }

    if (pumpOn && (irrigationData.flowCentiLpm <
                   IRRIGATION_MIN_FLOW_CENTILPM))
    {
        irrigationData.flowFailureElapsedMs += elapsedMs;
        if (irrigationData.flowFailureElapsedMs >=
            IRRIGATION_FLOW_GRACE_MS)
        {
            AlarmSet(ALARM_NO_FLOW);
        }
    }
    else
    {
        irrigationData.flowFailureElapsedMs = 0U;
    }
}

static bool TelemetryBuild(void)
{
    const int32_t temperature = irrigationData.temperatureTenths;
    const uint16_t flow = irrigationData.flowCentiLpm;
    const int written = snprintf(
        irrigationData.telemetry,
        sizeof(irrigationData.telemetry),
        "{\"v\":2,\"device\":\"%s\",\"mode\":\"%s\","
        "\"publishing\":%u,\"sensor_ready\":%u,"
        "\"soil\":[%u,%u,%u],\"soil1_raw\":%u,"
        "\"temperature_c\":%ld.%01lu,\"tank_pct\":%u,"
        "\"flow_lpm\":%u.%02u,\"raining\":%u,"
        "\"relays\":[%u,%u,%u,%u],\"active_zone\":%u,"
        "\"threshold\":%u,\"target\":%u,\"max_runtime_s\":%u,"
        "\"alarm\":\"%s\",\"simulation\":true,\"period_s\":%u}",
        MQTT_CLIENT_ID,
        ModeText(),
        irrigationData.publishingEnabled ? 1U : 0U,
        POTENTIOMETER_IsValid() ? 1U : 0U,
        (unsigned int)SoilPercent(0U),
        (unsigned int)SoilPercent(1U),
        (unsigned int)SoilPercent(2U),
        (unsigned int)POTENTIOMETER_RawValueGet(),
        (long)(temperature / 10),
        (unsigned long)abs((int)(temperature % 10)),
        (unsigned int)((irrigationData.tankTenths + 5U) / 10U),
        (unsigned int)(flow / 100U),
        (unsigned int)(flow % 100U),
        irrigationData.raining ? 1U : 0U,
        RELAY_CONTROL_IsOn(1U) ? 1U : 0U,
        RELAY_CONTROL_IsOn(2U) ? 1U : 0U,
        RELAY_CONTROL_IsOn(3U) ? 1U : 0U,
        RELAY_CONTROL_IsOn(4U) ? 1U : 0U,
        (unsigned int)irrigationData.activeZone,
        (unsigned int)irrigationData.thresholdPercent,
        (unsigned int)irrigationData.targetPercent,
        (unsigned int)irrigationData.maxRuntimeSeconds,
        AlarmText(),
        (unsigned int)IRRIGATION_TELEMETRY_PERIOD_SECONDS);

    return (written > 0) &&
           ((size_t)written < sizeof(irrigationData.telemetry));
}

static void TelemetryService(uint32_t elapsedMs)
{
    irrigationData.telemetryAccumulatorMs += elapsedMs;

    if (!irrigationData.publishingEnabled ||
        !MQTT_CLIENT_IsConnected())
    {
        return;
    }

    if (!irrigationData.immediateTelemetry &&
        (irrigationData.telemetryAccumulatorMs <
         IRRIGATION_TELEMETRY_PERIOD_MS))
    {
        return;
    }

    if (TelemetryBuild() &&
        MQTT_CLIENT_PublishTelemetry(irrigationData.telemetry))
    {
        irrigationData.telemetryAccumulatorMs = 0U;
        irrigationData.immediateTelemetry = false;
    }
}

static bool ParseUnsignedAfter(const char *text,
                               const char *prefix,
                               uint32_t *value)
{
    char *end;
    unsigned long parsed;
    const size_t prefixLength = strlen(prefix);

    if ((strncmp(text, prefix, prefixLength) != 0) ||
        (text[prefixLength] == '\0'))
    {
        return false;
    }

    parsed = strtoul(&text[prefixLength], &end, 10);
    if ((end == &text[prefixLength]) || (*end != '\0'))
    {
        return false;
    }

    *value = (uint32_t)parsed;
    return true;
}

static void WriteError(char *acknowledgement,
                       size_t acknowledgementSize,
                       const char *error)
{
    (void)snprintf(acknowledgement,
                   acknowledgementSize,
                   "{\"ok\":false,\"error\":\"%s\"}",
                   error);
}

static void WriteStatus(char *acknowledgement,
                        size_t acknowledgementSize)
{
    (void)snprintf(
        acknowledgement,
        acknowledgementSize,
        "{\"ok\":true,\"mode\":\"%s\",\"publishing\":%u,"
        "\"relays\":[%u,%u,%u,%u],\"active_zone\":%u,"
        "\"threshold\":%u,\"target\":%u,\"max_runtime_s\":%u,"
        "\"alarm\":\"%s\"}",
        ModeText(),
        irrigationData.publishingEnabled ? 1U : 0U,
        RELAY_CONTROL_IsOn(1U) ? 1U : 0U,
        RELAY_CONTROL_IsOn(2U) ? 1U : 0U,
        RELAY_CONTROL_IsOn(3U) ? 1U : 0U,
        RELAY_CONTROL_IsOn(4U) ? 1U : 0U,
        (unsigned int)irrigationData.activeZone,
        (unsigned int)irrigationData.thresholdPercent,
        (unsigned int)irrigationData.targetPercent,
        (unsigned int)irrigationData.maxRuntimeSeconds,
        AlarmText());
}

static IRRIGATION_COMMAND_RESULT RelayCommandExecute(
    const char *command,
    char *acknowledgement,
    size_t acknowledgementSize)
{
    uint8_t relayNumber;
    const char *action;
    uint32_t durationSeconds = 30U;

    if ((strncmp(command, "RELAY", 5U) != 0) ||
        (command[5] < '1') || (command[5] > '4') ||
        (command[6] != '='))
    {
        WriteError(acknowledgement, acknowledgementSize, "bad_command");
        return IRRIGATION_COMMAND_REJECTED;
    }

    if (irrigationData.mode != IRRIGATION_MODE_MANUAL)
    {
        WriteError(acknowledgement,
                   acknowledgementSize,
                   "manual_mode_required");
        return IRRIGATION_COMMAND_REJECTED;
    }

    relayNumber = (uint8_t)(command[5] - '0');
    action = &command[7];

    if (strcmp(action, "OFF") == 0)
    {
        if ((relayNumber > 1U) && RELAY_CONTROL_IsOn(1U))
        {
            (void)RELAY_CONTROL_SetOff(1U);
        }
        (void)RELAY_CONTROL_SetOff(relayNumber);
        irrigationData.immediateTelemetry = true;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"relay\":%u,\"state\":\"OFF\"}",
                       (unsigned int)relayNumber);
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if (strncmp(action, "ON", 2U) != 0)
    {
        WriteError(acknowledgement, acknowledgementSize, "bad_command");
        return IRRIGATION_COMMAND_REJECTED;
    }

    if (action[2] == ':')
    {
        if (!ParseUnsignedAfter(action, "ON:", &durationSeconds))
        {
            WriteError(acknowledgement,
                       acknowledgementSize,
                       "bad_duration");
            return IRRIGATION_COMMAND_REJECTED;
        }
    }
    else if (action[2] != '\0')
    {
        WriteError(acknowledgement, acknowledgementSize, "bad_command");
        return IRRIGATION_COMMAND_REJECTED;
    }

    if ((durationSeconds == 0U) ||
        (durationSeconds > IRRIGATION_MAX_MANUAL_RUNTIME_S))
    {
        WriteError(acknowledgement, acknowledgementSize, "bad_duration");
        return IRRIGATION_COMMAND_REJECTED;
    }

    if (irrigationData.alarm != ALARM_NONE)
    {
        WriteError(acknowledgement,
                   acknowledgementSize,
                   "reset_alarm_first");
        return IRRIGATION_COMMAND_REJECTED;
    }

    if (relayNumber == 1U)
    {
        if (ValveCount() != 1U)
        {
            WriteError(acknowledgement,
                       acknowledgementSize,
                       "open_one_valve_first");
            return IRRIGATION_COMMAND_REJECTED;
        }
        if (irrigationData.raining)
        {
            WriteError(acknowledgement,
                       acknowledgementSize,
                       "rain_active");
            return IRRIGATION_COMMAND_REJECTED;
        }
        if (irrigationData.tankTenths <=
            (IRRIGATION_MIN_TANK_PCT * 10U))
        {
            WriteError(acknowledgement,
                       acknowledgementSize,
                       "tank_low");
            return IRRIGATION_COMMAND_REJECTED;
        }
    }
    else
    {
        uint8_t valveRelay;

        if (RELAY_CONTROL_IsOn(1U))
        {
            WriteError(acknowledgement,
                       acknowledgementSize,
                       "stop_pump_before_valve_change");
            return IRRIGATION_COMMAND_REJECTED;
        }

        for (valveRelay = 2U; valveRelay <= 4U; valveRelay++)
        {
            if (valveRelay != relayNumber)
            {
                (void)RELAY_CONTROL_SetOff(valveRelay);
            }
        }
    }

    if (!RELAY_CONTROL_SetTimed(relayNumber, durationSeconds))
    {
        WriteError(acknowledgement, acknowledgementSize, "relay_failed");
        return IRRIGATION_COMMAND_REJECTED;
    }

    irrigationData.activeZone =
        relayNumber > 1U ? (uint8_t)(relayNumber - 1U) :
        OpenValveZone();
    irrigationData.immediateTelemetry = true;
    (void)snprintf(
        acknowledgement,
        acknowledgementSize,
        "{\"ok\":true,\"relay\":%u,\"state\":\"ON\",\"duration_s\":%lu}",
        (unsigned int)relayNumber,
        (unsigned long)durationSeconds);
    return IRRIGATION_COMMAND_ACCEPTED;
}

void IRRIGATION_Initialize(void)
{
    (void)memset(&irrigationData, 0, sizeof(irrigationData));

    irrigationData.mode = IRRIGATION_MODE_MANUAL;
    irrigationData.autoState = AUTO_STATE_IDLE;
    irrigationData.rainOverride = RAIN_OVERRIDE_AUTO;
    irrigationData.tankOverride = TANK_OVERRIDE_AUTO;
    irrigationData.alarm = ALARM_NONE;
    irrigationData.lastServiceTicks = CORETIMER_CounterGet();
    irrigationData.randomState = 0x32A795UL;
    irrigationData.soilTenths[0] = 0U;
    irrigationData.soilTenths[1] = 530U;
    irrigationData.soilTenths[2] = 670U;
    irrigationData.tankTenths = 860U;
    irrigationData.temperatureTenths = 267;
    irrigationData.temperatureDirection = 1;
    irrigationData.thresholdPercent =
        IRRIGATION_DEFAULT_THRESHOLD_PCT;
    irrigationData.targetPercent = IRRIGATION_DEFAULT_TARGET_PCT;
    irrigationData.maxRuntimeSeconds =
        IRRIGATION_DEFAULT_MAX_RUNTIME_S;
    irrigationData.publishingEnabled = true;
    irrigationData.immediateTelemetry = true;

    AllActuatorsOff();
    UART_GSM_Log(
        "\r\n[IRRIGATION] Controller ready in MANUAL mode. "
        "Soil 1 is real; remaining sensors are dynamic simulations.\r\n");
}

void IRRIGATION_Tasks(void)
{
    const uint32_t ticksPerMs = CORETIMER_FrequencyGet() / 1000U;
    const uint32_t now = CORETIMER_CounterGet();
    const uint32_t elapsedTicks = now - irrigationData.lastServiceTicks;
    uint32_t elapsedMs;

    if (ticksPerMs == 0U)
    {
        AlarmSet(ALARM_NO_FLOW);
        return;
    }

    elapsedMs = elapsedTicks / ticksPerMs;
    if (elapsedMs == 0U)
    {
        return;
    }
    irrigationData.lastServiceTicks += elapsedMs * ticksPerMs;

    if (POTENTIOMETER_IsValid())
    {
        irrigationData.soilTenths[0] =
            (uint16_t)POTENTIOMETER_PercentGet() * 10U;
    }

    irrigationData.simulationAccumulatorMs += elapsedMs;
    while (irrigationData.simulationAccumulatorMs >=
           IRRIGATION_SIMULATION_STEP_MS)
    {
        irrigationData.simulationAccumulatorMs -=
            IRRIGATION_SIMULATION_STEP_MS;
        SimulationStep();
    }

    AutoService(elapsedMs);
    SafetyService(elapsedMs);
    TelemetryService(elapsedMs);
}

IRRIGATION_COMMAND_RESULT IRRIGATION_CommandExecute(
    const char *command,
    char *acknowledgement,
    size_t acknowledgementSize)
{
    uint32_t value;

    if ((command == NULL) || (acknowledgement == NULL) ||
        (acknowledgementSize == 0U))
    {
        return IRRIGATION_COMMAND_REJECTED;
    }
    acknowledgement[0] = '\0';

    if (strcmp(command, "MODE=AUTO") == 0)
    {
        AllActuatorsOff();
        irrigationData.mode = IRRIGATION_MODE_AUTO;
        irrigationData.immediateTelemetry = true;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"mode\":\"AUTO\"}");
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if (strcmp(command, "MODE=MANUAL") == 0)
    {
        AllActuatorsOff();
        irrigationData.mode = IRRIGATION_MODE_MANUAL;
        irrigationData.immediateTelemetry = true;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"mode\":\"MANUAL\"}");
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if ((strcmp(command, "TELEMETRY=ON") == 0) ||
        (strcmp(command, "ON") == 0))
    {
        irrigationData.publishingEnabled = true;
        irrigationData.immediateTelemetry = true;
        (void)snprintf(
            acknowledgement,
            acknowledgementSize,
            "{\"ok\":true,\"publishing\":1,\"period_s\":%u}",
            (unsigned int)IRRIGATION_TELEMETRY_PERIOD_SECONDS);
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if ((strcmp(command, "TELEMETRY=OFF") == 0) ||
        (strcmp(command, "OFF") == 0))
    {
        irrigationData.publishingEnabled = false;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"publishing\":0}");
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if (strcmp(command, "ALL=OFF") == 0)
    {
        AllActuatorsOff();
        irrigationData.mode = IRRIGATION_MODE_MANUAL;
        irrigationData.immediateTelemetry = true;
        (void)snprintf(
            acknowledgement,
            acknowledgementSize,
            "{\"ok\":true,\"all\":\"OFF\",\"mode\":\"MANUAL\"}");
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if (strcmp(command, "RESET_ALARM") == 0)
    {
        if ((irrigationData.tankTenths <=
             (IRRIGATION_MIN_TANK_PCT * 10U)) ||
            (ValveCount() > 1U))
        {
            WriteError(acknowledgement,
                       acknowledgementSize,
                       "unsafe_condition_still_present");
            return IRRIGATION_COMMAND_REJECTED;
        }
        irrigationData.alarm = ALARM_NONE;
        irrigationData.immediateTelemetry = true;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"alarm\":\"NONE\"}");
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if (strcmp(command, "STATUS") == 0)
    {
        WriteStatus(acknowledgement, acknowledgementSize);
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if (strcmp(command, "POT=STATUS") == 0)
    {
        (void)snprintf(
            acknowledgement,
            acknowledgementSize,
            "{\"ok\":true,\"soil1_pct\":%u,\"adc_raw\":%u,"
            "\"voltage_mV\":%u,\"valid\":%u}",
            (unsigned int)POTENTIOMETER_PercentGet(),
            (unsigned int)POTENTIOMETER_RawValueGet(),
            (unsigned int)POTENTIOMETER_VoltageMvGet(),
            POTENTIOMETER_IsValid() ? 1U : 0U);
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if (ParseUnsignedAfter(command, "SET=THRESHOLD:", &value))
    {
        if ((value < 10U) || (value > 80U) ||
            (value + 5U > irrigationData.targetPercent))
        {
            WriteError(acknowledgement,
                       acknowledgementSize,
                       "threshold_must_be_10_to_target_minus_5");
            return IRRIGATION_COMMAND_REJECTED;
        }
        irrigationData.thresholdPercent = (uint8_t)value;
        irrigationData.immediateTelemetry = true;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"threshold\":%lu}",
                       (unsigned long)value);
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if (ParseUnsignedAfter(command, "SET=TARGET:", &value))
    {
        if ((value < (uint32_t)irrigationData.thresholdPercent + 5U) ||
            (value > 95U))
        {
            WriteError(acknowledgement,
                       acknowledgementSize,
                       "target_must_be_threshold_plus_5_to_95");
            return IRRIGATION_COMMAND_REJECTED;
        }
        irrigationData.targetPercent = (uint8_t)value;
        irrigationData.immediateTelemetry = true;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"target\":%lu}",
                       (unsigned long)value);
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if (ParseUnsignedAfter(command, "SET=MAX_RUNTIME:", &value))
    {
        if ((value < 10U) ||
            (value > IRRIGATION_MAX_MANUAL_RUNTIME_S))
        {
            WriteError(acknowledgement,
                       acknowledgementSize,
                       "max_runtime_must_be_10_to_300");
            return IRRIGATION_COMMAND_REJECTED;
        }
        irrigationData.maxRuntimeSeconds = (uint16_t)value;
        irrigationData.immediateTelemetry = true;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"max_runtime_s\":%lu}",
                       (unsigned long)value);
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if (strcmp(command, "SIM=RAIN:ON") == 0)
    {
        irrigationData.rainOverride = RAIN_OVERRIDE_ON;
        SimulatedRainUpdate();
        irrigationData.immediateTelemetry = true;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"raining\":1,\"override\":\"ON\"}");
        return IRRIGATION_COMMAND_ACCEPTED;
    }
    if (strcmp(command, "SIM=RAIN:OFF") == 0)
    {
        irrigationData.rainOverride = RAIN_OVERRIDE_OFF;
        SimulatedRainUpdate();
        irrigationData.immediateTelemetry = true;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"raining\":0,\"override\":\"OFF\"}");
        return IRRIGATION_COMMAND_ACCEPTED;
    }
    if (strcmp(command, "SIM=RAIN:AUTO") == 0)
    {
        irrigationData.rainOverride = RAIN_OVERRIDE_AUTO;
        SimulatedRainUpdate();
        irrigationData.immediateTelemetry = true;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"rain_override\":\"AUTO\"}");
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if (strcmp(command, "SIM=TANK:LOW") == 0)
    {
        irrigationData.tankOverride = TANK_OVERRIDE_LOW;
        irrigationData.tankTenths = 50U;
        irrigationData.immediateTelemetry = true;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"tank_pct\":5,\"override\":\"LOW\"}");
        return IRRIGATION_COMMAND_ACCEPTED;
    }
    if (strcmp(command, "SIM=TANK:FULL") == 0)
    {
        irrigationData.tankOverride = TANK_OVERRIDE_FULL;
        irrigationData.tankTenths = 1000U;
        irrigationData.immediateTelemetry = true;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"tank_pct\":100,\"override\":\"FULL\"}");
        return IRRIGATION_COMMAND_ACCEPTED;
    }
    if (strcmp(command, "SIM=TANK:AUTO") == 0)
    {
        irrigationData.tankOverride = TANK_OVERRIDE_AUTO;
        irrigationData.immediateTelemetry = true;
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"tank_override\":\"AUTO\"}");
        return IRRIGATION_COMMAND_ACCEPTED;
    }

    if (strncmp(command, "RELAY", 5U) == 0)
    {
        return RelayCommandExecute(command,
                                   acknowledgement,
                                   acknowledgementSize);
    }

    WriteError(acknowledgement, acknowledgementSize, "bad_command");
    return IRRIGATION_COMMAND_REJECTED;
}

IRRIGATION_MODE IRRIGATION_ModeGet(void)
{
    return irrigationData.mode;
}

bool IRRIGATION_PublishingIsEnabled(void)
{
    return irrigationData.publishingEnabled;
}

uint8_t IRRIGATION_SoilPercentGet(uint8_t zoneNumber)
{
    if ((zoneNumber == 0U) ||
        (zoneNumber > IRRIGATION_ZONE_COUNT))
    {
        return 0U;
    }
    return SoilPercent((uint8_t)(zoneNumber - 1U));
}

uint8_t IRRIGATION_ActiveZoneGet(void)
{
    return irrigationData.activeZone;
}
