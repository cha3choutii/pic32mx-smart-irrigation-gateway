#include "definitions.h"
#include "potentiometer.h"
#include "mqtt_client.h"
#include "mqtt_config.h"

#include <stdio.h>
#include <string.h>

POTENTIOMETER_DATA potentiometerData;

static uint32_t MillisecondsToTicks(uint32_t milliseconds)
{
    return (CORETIMER_FrequencyGet() / 1000U) * milliseconds;
}

static bool DelayExpired(uint32_t startTicks, uint32_t delayMs)
{
    const uint32_t elapsedTicks = CORETIMER_CounterGet() - startTicks;
    return elapsedTicks >= MillisecondsToTicks(delayMs);
}

static void StateSet(POTENTIOMETER_STATES state)
{
    potentiometerData.state = state;
    potentiometerData.stateStartTicks = CORETIMER_CounterGet();
}

static bool PublishIntervalExpired(void)
{
    const uint32_t elapsedTicks =
        CORETIMER_CounterGet() - potentiometerData.lastPublishTicks;

    return elapsedTicks >= MillisecondsToTicks(POTENTIOMETER_PUBLISH_PERIOD_MS);
}

static void SensorValuesUpdate(uint16_t rawValue)
{
    const uint32_t voltageMv =
        ((uint32_t)rawValue * POTENTIOMETER_REFERENCE_MV +
         (POTENTIOMETER_ADC_MAX_VALUE / 2U)) /
        POTENTIOMETER_ADC_MAX_VALUE;
    const uint32_t percent =
        ((uint32_t)rawValue * 100U +
         (POTENTIOMETER_ADC_MAX_VALUE / 2U)) /
        POTENTIOMETER_ADC_MAX_VALUE;

    potentiometerData.rawValue = rawValue;
    potentiometerData.voltageMv = (uint16_t)voltageMv;
    potentiometerData.percent = (uint8_t)percent;
}

static bool TelemetryBuild(void)
{
    const uint32_t volts = potentiometerData.voltageMv / 1000U;
    const uint32_t millivolts = potentiometerData.voltageMv % 1000U;
    const int written = snprintf(
        potentiometerData.telemetry,
        sizeof(potentiometerData.telemetry),
        "{\"device\":\"%s\",\"sensor\":\"potentiometer\","
        "\"adc_raw\":%u,\"adc_max\":%u,\"voltage_V\":%lu.%03lu,"
        "\"percent\":%u,\"period_s\":%u}",
        MQTT_CLIENT_ID,
        (unsigned int)potentiometerData.rawValue,
        (unsigned int)POTENTIOMETER_ADC_MAX_VALUE,
        (unsigned long)volts,
        (unsigned long)millivolts,
        (unsigned int)potentiometerData.percent,
        (unsigned int)POTENTIOMETER_PUBLISH_PERIOD_SECONDS);

    return (written > 0) &&
           ((size_t)written < sizeof(potentiometerData.telemetry));
}

void POTENTIOMETER_Initialize(void)
{
    (void)memset(&potentiometerData, 0, sizeof(potentiometerData));

    /* Select A1 on the Sim32-iot4 CD4052 analog multiplexer. */
    MUXA_Clear();
    MUXB_Clear();
    MUXA_OutputEnable();
    MUXB_OutputEnable();

    /* RB7 is AN7. It must be an input and its digital buffer must be disabled. */
    TRISBSET = (1U << 7);
    AD1PCFGCLR = (1U << 7);

    ADC_InputSelect(ADC_MUX_A,
                    ADC_INPUT_POSITIVE_AN7,
                    ADC_INPUT_NEGATIVE_VREFL);

    potentiometerData.publishingEnabled = true;
    potentiometerData.immediatePublishRequested = true;
    potentiometerData.lastPublishTicks = CORETIMER_CounterGet();
    StateSet(POTENTIOMETER_STATE_WAIT_INTERVAL);

    UART_GSM_Log(
        "\r\n[POT] Sensor initialized on A1 -> AN7/RB7. "
        "Publishing is ON; interval is 15 seconds.\r\n");
}

void POTENTIOMETER_Tasks(void)
{
    if (!potentiometerData.publishingEnabled)
    {
        StateSet(POTENTIOMETER_STATE_WAIT_INTERVAL);
        return;
    }

    switch (potentiometerData.state)
    {
        case POTENTIOMETER_STATE_WAIT_INTERVAL:
            if (!MQTT_CLIENT_IsConnected())
            {
                return;
            }

            if (potentiometerData.immediatePublishRequested ||
                PublishIntervalExpired())
            {
                ADC_InputSelect(ADC_MUX_A,
                                ADC_INPUT_POSITIVE_AN7,
                                ADC_INPUT_NEGATIVE_VREFL);
                ADC_SamplingStart();
                StateSet(POTENTIOMETER_STATE_SAMPLING);
            }
            break;

        case POTENTIOMETER_STATE_SAMPLING:
            if (DelayExpired(potentiometerData.stateStartTicks,
                             POTENTIOMETER_SAMPLE_TIME_MS))
            {
                ADC_ConversionStart();
                StateSet(POTENTIOMETER_STATE_WAIT_RESULT);
            }
            break;

        case POTENTIOMETER_STATE_WAIT_RESULT:
            if (ADC_ResultIsReady())
            {
                const uint16_t rawValue =
                    (uint16_t)(ADC_ResultGet(ADC_RESULT_BUFFER_0) &
                               POTENTIOMETER_ADC_MAX_VALUE);

                SensorValuesUpdate(rawValue);

                if (TelemetryBuild())
                {
                    StateSet(POTENTIOMETER_STATE_QUEUE_TELEMETRY);
                }
                else
                {
                    UART_GSM_Log(
                        "[POT ERROR] Telemetry JSON buffer is too small.\r\n");
                    potentiometerData.lastPublishTicks = CORETIMER_CounterGet();
                    potentiometerData.immediatePublishRequested = false;
                    StateSet(POTENTIOMETER_STATE_WAIT_INTERVAL);
                }
            }
            break;

        case POTENTIOMETER_STATE_QUEUE_TELEMETRY:
            if (!MQTT_CLIENT_IsConnected())
            {
                StateSet(POTENTIOMETER_STATE_WAIT_INTERVAL);
                return;
            }

            if (MQTT_CLIENT_PublishTelemetry(potentiometerData.telemetry))
            {
                char message[280];

                (void)snprintf(
                    message,
                    sizeof(message),
                    "[POT] MQTT telemetry queued: raw=%u, voltage=%u mV, "
                    "value=%u%%.\r\n",
                    (unsigned int)potentiometerData.rawValue,
                    (unsigned int)potentiometerData.voltageMv,
                    (unsigned int)potentiometerData.percent);
                UART_GSM_Log(message);

                potentiometerData.lastPublishTicks = CORETIMER_CounterGet();
                potentiometerData.immediatePublishRequested = false;
                StateSet(POTENTIOMETER_STATE_WAIT_INTERVAL);
            }
            break;

        default:
            StateSet(POTENTIOMETER_STATE_WAIT_INTERVAL);
            break;
    }
}

POTENTIOMETER_COMMAND_RESULT POTENTIOMETER_CommandExecute(
    const char *command,
    char *acknowledgement,
    size_t acknowledgementSize)
{
    bool turnOn;

    if ((command == NULL) || (acknowledgement == NULL) ||
        (acknowledgementSize == 0U))
    {
        return POTENTIOMETER_COMMAND_REJECTED;
    }

    if ((strcmp(command, "ON") == 0) ||
        (strcmp(command, "POT=ON") == 0))
    {
        turnOn = true;
    }
    else if ((strcmp(command, "OFF") == 0) ||
             (strcmp(command, "POT=OFF") == 0))
    {
        turnOn = false;
    }
    else if (strcmp(command, "POT=STATUS") == 0)
    {
        /*(void)snprintf(
            acknowledgement,
            acknowledgementSize,
            "{\"ok\":true,\"sensor\":\"potentiometer\","
            "\"publishing\":\"%s\",\"adc_raw\":%u,"
            "\"voltage_mV\":%u,\"percent\":%u,\"period_s\":%u}",
            potentiometerData.publishingEnabled ? "ON" : "OFF",
            (unsigned int)potentiometerData.rawValue,
            (unsigned int)potentiometerData.voltageMv,
            (unsigned int)potentiometerData.percent,
            (unsigned int)POTENTIOMETER_PUBLISH_PERIOD_SECONDS);*/
       
        (void)snprintf(
    acknowledgement,
    acknowledgementSize,
    "POT=%u",
    (unsigned int)potentiometerData.rawValue);
         return POTENTIOMETER_COMMAND_ACCEPTED;
;

return POTENTIOMETER_COMMAND_ACCEPTED;
    }
    else if (strncmp(command, "POT=", 4U) == 0)
    {
        (void)snprintf(
            acknowledgement,
            acknowledgementSize,
            "{\"ok\":false,\"sensor\":\"potentiometer\","
            "\"error\":\"use_ON_OFF_or_STATUS\"}");
        return POTENTIOMETER_COMMAND_REJECTED;
    }
    else
    {
        return POTENTIOMETER_COMMAND_NOT_HANDLED;
    }

    potentiometerData.publishingEnabled = turnOn;
    potentiometerData.immediatePublishRequested = turnOn;
    StateSet(POTENTIOMETER_STATE_WAIT_INTERVAL);

    (void)snprintf(
        acknowledgement,
        acknowledgementSize,
        "{\"ok\":true,\"sensor\":\"potentiometer\","
        "\"publishing\":\"%s\",\"period_s\":%u}",
        turnOn ? "ON" : "OFF",
        (unsigned int)POTENTIOMETER_PUBLISH_PERIOD_SECONDS);

    UART_GSM_Log(turnOn ?
        "[POT COMMAND] Publishing started. Immediate reading requested.\r\n" :
        "[POT COMMAND] Publishing stopped.\r\n");

    return POTENTIOMETER_COMMAND_ACCEPTED;
}

bool POTENTIOMETER_PublishingIsEnabled(void)
{
    return potentiometerData.publishingEnabled;
}

uint16_t POTENTIOMETER_RawValueGet(void)
{
    return potentiometerData.rawValue;
}

uint16_t POTENTIOMETER_VoltageMvGet(void)
{
    return potentiometerData.voltageMv;
}

uint8_t POTENTIOMETER_PercentGet(void)
{
    return potentiometerData.percent;
}
