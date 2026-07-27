#include "irrigation_controller.h"
#include "mqtt_client.h"
#include "potentiometer.h"
#include "relay_control.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint32_t counter;
static bool relays[4];
static uint32_t remaining[4];
static bool potValid = true;
static uint16_t potRaw = 307U;
static uint8_t potPercent = 30U;
static bool mqttConnected = true;
static char lastTelemetry[600];

uint32_t CORETIMER_CounterGet(void)
{
    return counter;
}

uint32_t CORETIMER_FrequencyGet(void)
{
    return 1000U;
}

void UART_GSM_Log(const char *text)
{
    (void)text;
}

bool RELAY_CONTROL_SetTimed(uint8_t relayNumber, uint32_t durationSeconds)
{
    if ((relayNumber < 1U) || (relayNumber > 4U) ||
        (durationSeconds == 0U))
    {
        return false;
    }
    relays[relayNumber - 1U] = true;
    remaining[relayNumber - 1U] = durationSeconds;
    return true;
}

bool RELAY_CONTROL_SetOff(uint8_t relayNumber)
{
    if ((relayNumber < 1U) || (relayNumber > 4U))
    {
        return false;
    }
    relays[relayNumber - 1U] = false;
    remaining[relayNumber - 1U] = 0U;
    return true;
}

bool RELAY_CONTROL_IsOn(uint8_t relayNumber)
{
    return (relayNumber >= 1U) && (relayNumber <= 4U) ?
           relays[relayNumber - 1U] : false;
}

uint32_t RELAY_CONTROL_RemainingSeconds(uint8_t relayNumber)
{
    return (relayNumber >= 1U) && (relayNumber <= 4U) ?
           remaining[relayNumber - 1U] : 0U;
}

void RELAY_CONTROL_AllOff(void)
{
    (void)memset(relays, 0, sizeof(relays));
    (void)memset(remaining, 0, sizeof(remaining));
}

bool POTENTIOMETER_IsValid(void)
{
    return potValid;
}

uint16_t POTENTIOMETER_RawValueGet(void)
{
    return potRaw;
}

uint16_t POTENTIOMETER_VoltageMvGet(void)
{
    return (uint16_t)(((uint32_t)potRaw * 3300U) / 1023U);
}

uint8_t POTENTIOMETER_PercentGet(void)
{
    return potPercent;
}

bool MQTT_CLIENT_IsConnected(void)
{
    return mqttConnected;
}

bool MQTT_CLIENT_PublishTelemetry(const char *jsonPayload)
{
    (void)snprintf(lastTelemetry,
                   sizeof(lastTelemetry),
                   "%s",
                   jsonPayload);
    return true;
}

static void Advance(uint32_t milliseconds)
{
    counter += milliseconds;
    IRRIGATION_Tasks();
}

static bool Command(const char *command, char *acknowledgement)
{
    return IRRIGATION_CommandExecute(
        command,
        acknowledgement,
        512U) == IRRIGATION_COMMAND_ACCEPTED;
}

int main(void)
{
    char acknowledgement[512];

    IRRIGATION_Initialize();
    assert(IRRIGATION_ModeGet() == IRRIGATION_MODE_MANUAL);
    assert(Command("MODE=AUTO", acknowledgement));

    Advance(1U);
    assert(RELAY_CONTROL_IsOn(2U));
    assert(!RELAY_CONTROL_IsOn(1U));
    assert(IRRIGATION_ActiveZoneGet() == 1U);

    Advance(1000U);
    assert(RELAY_CONTROL_IsOn(1U));
    Advance(5000U);
    assert(strstr(lastTelemetry, "\"soil\":[30,") != NULL);
    assert(strstr(lastTelemetry, "\"mode\":\"AUTO\"") != NULL);
    assert(strstr(lastTelemetry, "\"flow_lpm\":2.") != NULL);
    assert(strlen(lastTelemetry) < 480U);

    potPercent = 70U;
    potRaw = 716U;
    Advance(1000U);
    assert(!RELAY_CONTROL_IsOn(1U));
    Advance(1000U);
    assert(!RELAY_CONTROL_IsOn(2U));

    assert(Command("MODE=MANUAL", acknowledgement));
    assert(!Command("RELAY1=ON:30", acknowledgement));
    assert(strstr(acknowledgement, "open_one_valve_first") != NULL);
    assert(Command("RELAY2=ON:30", acknowledgement));
    assert(Command("RELAY1=ON:30", acknowledgement));
    assert(RELAY_CONTROL_IsOn(1U));
    assert(RELAY_CONTROL_IsOn(2U));

    assert(Command("SIM=TANK:LOW", acknowledgement));
    Advance(1000U);
    assert(!RELAY_CONTROL_IsOn(1U));
    assert(strstr(lastTelemetry, "\"alarm\":\"TANK_LOW\"") != NULL);
    assert(!Command("RESET_ALARM", acknowledgement));

    assert(Command("SIM=TANK:FULL", acknowledgement));
    assert(Command("RESET_ALARM", acknowledgement));
    assert(strstr(acknowledgement, "\"alarm\":\"NONE\"") != NULL);

    assert(Command("SET=TARGET:70", acknowledgement));
    assert(Command("SET=THRESHOLD:45", acknowledgement));
    assert(Command("SET=MAX_RUNTIME:60", acknowledgement));
    assert(!Command("SET=TARGET:47", acknowledgement));
    assert(Command("ALL=OFF", acknowledgement));

    puts("irrigation_controller_host_test: PASS");
    return 0;
}
