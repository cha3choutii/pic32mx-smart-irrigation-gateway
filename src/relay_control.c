#include "definitions.h"
#include "relay_control.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RELAY_MILLISECONDS_PER_SECOND 1000U

typedef struct
{
    bool on;
    uint32_t remainingMs;
} RELAY_CHANNEL_DATA;

static const GPIO_PIN relayPins[RELAY_CONTROL_CHANNEL_COUNT] =
{
    GPIO_PIN_RD2,
    GPIO_PIN_RD3,
    GPIO_PIN_RD4,
    GPIO_PIN_RD5
};

static RELAY_CHANNEL_DATA relayChannels[RELAY_CONTROL_CHANNEL_COUNT];
static uint32_t relayLastServiceTicks;
static uint8_t relayTimeoutEventMask;

static bool RelayIndexValid(uint8_t relayNumber)
{
    return (relayNumber >= 1U) &&
           (relayNumber <= RELAY_CONTROL_CHANNEL_COUNT);
}

static void RelayWrite(uint8_t index, bool on)
{
    if (on)
    {
        GPIO_PinSet(relayPins[index]);
    }
    else
    {
        GPIO_PinClear(relayPins[index]);
    }
}

static void RelayOffInternal(uint8_t index, bool timedOut)
{
    RelayWrite(index, false);
    relayChannels[index].on = false;
    relayChannels[index].remainingMs = 0U;

    if (timedOut)
    {
        relayTimeoutEventMask |= (uint8_t)(1U << index);
    }
}

bool RELAY_CONTROL_SetTimed(uint8_t relayNumber, uint32_t durationSeconds)
{
    const uint8_t index = (uint8_t)(relayNumber - 1U);

    if (!RelayIndexValid(relayNumber) || (durationSeconds == 0U) ||
        (durationSeconds > RELAY_CONTROL_MAX_ON_SECONDS))
    {
        return false;
    }

    relayTimeoutEventMask &= (uint8_t)~(1U << index);
    relayChannels[index].remainingMs =
        durationSeconds * RELAY_MILLISECONDS_PER_SECOND;
    relayChannels[index].on = true;
    RelayWrite(index, true);
    return true;
}

bool RELAY_CONTROL_SetOff(uint8_t relayNumber)
{
    const uint8_t index = (uint8_t)(relayNumber - 1U);

    if (!RelayIndexValid(relayNumber))
    {
        return false;
    }

    relayTimeoutEventMask &= (uint8_t)~(1U << index);
    RelayOffInternal(index, false);
    return true;
}

static void WriteError(char *acknowledgement,
                       size_t acknowledgementSize,
                       const char *error)
{
    if ((acknowledgement != NULL) && (acknowledgementSize > 0U))
    {
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":false,\"error\":\"%s\"}",
                       error);
    }
}

void RELAY_CONTROL_Initialize(void)
{
    uint8_t index;

    relayTimeoutEventMask = 0U;

    /* Set the output latches LOW before enabling the pins as outputs. */
    for (index = 0U; index < RELAY_CONTROL_CHANNEL_COUNT; index++)
    {
        GPIO_PinClear(relayPins[index]);
        relayChannels[index].on = false;
        relayChannels[index].remainingMs = 0U;
    }

    for (index = 0U; index < RELAY_CONTROL_CHANNEL_COUNT; index++)
    {
        GPIO_PinOutputEnable(relayPins[index]);
    }

    relayLastServiceTicks = CORETIMER_CounterGet();
}

void RELAY_CONTROL_Tasks(void)
{
    const uint32_t ticksPerMs = CORETIMER_FrequencyGet() / 1000U;
    const uint32_t now = CORETIMER_CounterGet();
    const uint32_t elapsedTicks = now - relayLastServiceTicks;
    uint32_t elapsedMs;
    uint8_t index;

    if (ticksPerMs == 0U)
    {
        RELAY_CONTROL_AllOff();
        return;
    }

    elapsedMs = elapsedTicks / ticksPerMs;
    if (elapsedMs == 0U)
    {
        return;
    }

    relayLastServiceTicks += elapsedMs * ticksPerMs;

    for (index = 0U; index < RELAY_CONTROL_CHANNEL_COUNT; index++)
    {
        if (!relayChannels[index].on)
        {
            continue;
        }

        if (elapsedMs >= relayChannels[index].remainingMs)
        {
            RelayOffInternal(index, true);
        }
        else
        {
            relayChannels[index].remainingMs -= elapsedMs;
        }
    }
}

bool RELAY_CONTROL_CommandExecute(const char *command,
                                  char *acknowledgement,
                                  size_t acknowledgementSize)
{
    uint8_t relayNumber;
    const char *action;
    uint32_t durationSeconds = RELAY_CONTROL_DEFAULT_ON_SECONDS;

    if ((command == NULL) || (acknowledgement == NULL) ||
        (acknowledgementSize == 0U))
    {
        return false;
    }

    acknowledgement[0] = '\0';

    if (strcmp(command, "ALL=OFF") == 0)
    {
        RELAY_CONTROL_AllOff();
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"all\":\"OFF\"}");
        return true;
    }

    if (strcmp(command, "STATUS") == 0)
    {
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"r1\":%u,\"r2\":%u,\"r3\":%u,\"r4\":%u}",
                       relayChannels[0].on ? 1U : 0U,
                       relayChannels[1].on ? 1U : 0U,
                       relayChannels[2].on ? 1U : 0U,
                       relayChannels[3].on ? 1U : 0U);
        return true;
    }

    if ((strncmp(command, "RELAY", 5U) != 0) ||
        (command[5] < '1') || (command[5] > '4') ||
        (command[6] != '='))
    {
        WriteError(acknowledgement, acknowledgementSize, "bad_command");
        return false;
    }

    relayNumber = (uint8_t)(command[5] - '0');
    action = &command[7];

    if (strcmp(action, "OFF") == 0)
    {
        (void)RELAY_CONTROL_SetOff(relayNumber);
        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"relay\":%u,\"state\":\"OFF\"}",
                       (unsigned int)relayNumber);
        return true;
    }

    if (strncmp(action, "ON", 2U) == 0)
    {
        if (action[2] == ':')
        {
            char *end;
            const unsigned long parsedDuration = strtoul(&action[3], &end, 10);

            if ((end == &action[3]) || (*end != '\0') ||
                (parsedDuration == 0UL) ||
                (parsedDuration > RELAY_CONTROL_MAX_ON_SECONDS))
            {
                WriteError(acknowledgement,
                           acknowledgementSize,
                           "bad_duration");
                return false;
            }

            durationSeconds = (uint32_t)parsedDuration;
        }
        else if (action[2] != '\0')
        {
            WriteError(acknowledgement,
                       acknowledgementSize,
                       "bad_command");
            return false;
        }

        if (!RELAY_CONTROL_SetTimed(relayNumber, durationSeconds))
        {
            WriteError(acknowledgement,
                       acknowledgementSize,
                       "bad_duration");
            return false;
        }

        (void)snprintf(acknowledgement,
                       acknowledgementSize,
                       "{\"ok\":true,\"relay\":%u,\"state\":\"ON\",\"duration_s\":%lu}",
                       (unsigned int)relayNumber,
                       (unsigned long)durationSeconds);
        return true;
    }

    WriteError(acknowledgement, acknowledgementSize, "bad_command");
    return false;
}

bool RELAY_CONTROL_EventRead(char *eventPayload, size_t eventPayloadSize)
{
    uint8_t index;

    if ((eventPayload == NULL) || (eventPayloadSize == 0U))
    {
        return false;
    }

    for (index = 0U; index < RELAY_CONTROL_CHANNEL_COUNT; index++)
    {
        const uint8_t mask = (uint8_t)(1U << index);

        if ((relayTimeoutEventMask & mask) != 0U)
        {
            relayTimeoutEventMask &= (uint8_t)~mask;
            (void)snprintf(eventPayload,
                           eventPayloadSize,
                           "{\"event\":\"timeout\",\"relay\":%u,\"state\":\"OFF\"}",
                           (unsigned int)(index + 1U));
            return true;
        }
    }

    return false;
}

bool RELAY_CONTROL_IsOn(uint8_t relayNumber)
{
    return RelayIndexValid(relayNumber) ?
           relayChannels[relayNumber - 1U].on : false;
}

uint32_t RELAY_CONTROL_RemainingSeconds(uint8_t relayNumber)
{
    uint32_t remainingMs;

    if (!RelayIndexValid(relayNumber))
    {
        return 0U;
    }

    remainingMs = relayChannels[relayNumber - 1U].remainingMs;
    return (remainingMs + 999U) / 1000U;
}

void RELAY_CONTROL_AllOff(void)
{
    uint8_t index;

    relayTimeoutEventMask = 0U;
    for (index = 0U; index < RELAY_CONTROL_CHANNEL_COUNT; index++)
    {
        RelayOffInternal(index, false);
    }
}
