#include "definitions.h"
#include "mqtt_client.h"
#include "gsm_on.h"
#include "uart_gsm.h"
#include "relay_control.h"
#include "potentiometer.h"

#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

MQTT_CLIENT_DATA mqtt_clientData;

static char mqttCommandBuffer[MQTT_COMMAND_BUFFER_SIZE];

static void StateSet(MQTT_CLIENT_STATES state)
{
    mqtt_clientData.state = state;
    mqtt_clientData.stateStartTicks = CORETIMER_CounterGet();
}

static bool TimeExpired(uint32_t delayMs)
{
    const uint32_t ticksPerMs = CORETIMER_FrequencyGet() / 1000U;
    const uint32_t elapsed = CORETIMER_CounterGet() - mqtt_clientData.stateStartTicks;

    return elapsed >= (ticksPerMs * delayMs);
}

static bool ResponseOK(void)
{
    return UART_GSM_ResponseContains("\r\nOK\r\n") ||
           UART_GSM_ResponseContains("\nOK\r\n");
}

static void ChannelRelease(void)
{
    if (mqtt_clientData.channelLocked)
    {
        GSM_ON_CommandLockRelease();
        mqtt_clientData.channelLocked = false;
    }
}

static bool ChannelAcquire(void)
{
    if (mqtt_clientData.channelLocked)
    {
        return true;
    }

    if (GSM_ON_CommandLockAcquire())
    {
        mqtt_clientData.channelLocked = true;
        return true;
    }

    return false;
}

static bool IsPlaceholder(const char *text)
{
    return (text == NULL) || (text[0] == '\0') ||
           (strstr(text, "PASTE_") != NULL) ||
           (strstr(text, "REPLACE_") != NULL);
}

static bool IsSafeQuotedAtText(const char *text)
{
    if ((text == NULL) || (text[0] == '\0'))
    {
        return false;
    }

    while (*text != '\0')
    {
        if ((*text == '"') || (*text == '\r') || (*text == '\n'))
        {
            return false;
        }
        text++;
    }

    return true;
}

static bool ConfigurationValid(void)
{
    if (IsPlaceholder(MQTT_BROKER_HOST) ||
        IsPlaceholder(MQTT_USERNAME) ||
        IsPlaceholder(MQTT_PASSWORD) ||
        IsPlaceholder(MQTT_CLIENT_ID))
    {
        return false;
    }  

    if (!IsSafeQuotedAtText(MQTT_BROKER_HOST) ||
        !IsSafeQuotedAtText(MQTT_USERNAME) ||
        !IsSafeQuotedAtText(MQTT_PASSWORD) ||
        !IsSafeQuotedAtText(MQTT_CLIENT_ID))
    {
        return false;
    }

    if ((MQTT_BROKER_PORT != 8883U) ||
        (MQTT_SECURE_CLIENT != 1U) ||
        (MQTT_TLS_ENABLE_SNI != 1U) ||
        (MQTT_TLS_SSL_VERSION > 4U) ||
        (MQTT_TLS_AUTH_MODE > 3U))
    {
        return false;
    }

    return true;
}

static bool ParseOneResult(const char *prefix, int *result)
{
    const char *response = UART_GSM_ResponseGet();
    const char *p = strstr(response, prefix);
    char *end;
    long value;

    if ((p == NULL) || (result == NULL))
    {
        return false;
    }

    p += strlen(prefix);
    while ((*p == ' ') || (*p == '\t'))
    {
        p++;
    }

    value = strtol(p, &end, 10);
    if (end == p)
    {
        return false;
    }

    *result = (int)value;
    return true;
}

static bool ParseClientResult(const char *prefix, int *clientIndex, int *result)
{
    const char *response = UART_GSM_ResponseGet();
    const char *p = strstr(response, prefix);
    char *end;
    long first;
    long second;

    if ((p == NULL) || (clientIndex == NULL) || (result == NULL))
    {
        return false;
    }

    p += strlen(prefix);
    while ((*p == ' ') || (*p == '\t'))
    {
        p++;
    }

    first = strtol(p, &end, 10);
    if (end == p)
    {
        return false;
    }

    p = end;
    while ((*p == ' ') || (*p == '\t'))
    {
        p++;
    }

    if (*p != ',')
    {
        return false;
    }

    p++;
    while ((*p == ' ') || (*p == '\t'))
    {
        p++;
    }

    second = strtol(p, &end, 10);
    if (end == p)
    {
        return false;
    }

    *clientIndex = (int)first;
    *result = (int)second;
    return true;
}

static bool BuildCommand(const char *format, ...)
{
    va_list arguments;
    int written;

    va_start(arguments, format);
    written = vsnprintf(mqttCommandBuffer,
                        sizeof(mqttCommandBuffer),
                        format,
                        arguments);
    va_end(arguments);

    return (written > 0) && ((size_t)written < sizeof(mqttCommandBuffer));
}

static void ReconnectSchedule(const char *reason)
{
    char message[280];

    ChannelRelease();
    mqtt_clientData.connected = false;
    mqtt_clientData.subscribed = false;
    mqtt_clientData.lastPublishSucceeded = false;
    UART_GSM_MqttConnectionLostClear();

    if (mqtt_clientData.retryCount < UINT8_MAX)
    {
        mqtt_clientData.retryCount++;
    }

    if (mqtt_clientData.retryCount >= MQTT_RETRY_LIMIT)
    {
        mqtt_clientData.reconnectDelayMs = MQTT_LONG_BACKOFF_MS;
        mqtt_clientData.retryCount = 0U;
    }
    else
    {
        mqtt_clientData.reconnectDelayMs = MQTT_RECONNECT_DELAY_MS;
    }

    (void)snprintf(message,
                   sizeof(message),
                   "\r\n[MQTT] %s Retry in %lu s.\r\n",
                   (reason != NULL) ? reason : "Operation failed.",
                   (unsigned long)(mqtt_clientData.reconnectDelayMs / 1000U));
    UART_GSM_Log(message);

    StateSet(MQTT_CLIENT_STATE_RECONNECT_WAIT);
}

static void CleanupAdvance(MQTT_CLIENT_STATES nextState)
{
    if (ResponseOK() || UART_GSM_ResponseHasError() ||
        TimeExpired(MQTT_CLEANUP_TIMEOUT_MS))
    {
        StateSet(nextState);
    }
}

static void ConnectedEnter(void)
{
    char message[192];

    mqtt_clientData.connected = true;
    mqtt_clientData.subscribed = true;
    mqtt_clientData.retryCount = 0U;
    mqtt_clientData.reconnectDelayMs = MQTT_RECONNECT_DELAY_MS;
    UART_GSM_MqttConnectionLostClear();

    (void)snprintf(message,
                   sizeof(message),
                   "\r\n[MQTT] Connected and subscribed to %s on %s:%u.\r\n",
                   MQTT_COMMAND_TOPIC,
                   MQTT_BROKER_HOST,
                   (unsigned int)MQTT_BROKER_PORT);
    UART_GSM_Log(message);

    if (mqtt_clientData.publishPending)
    {
        StateSet(MQTT_CLIENT_STATE_TOPIC_COMMAND_SEND);
    }
    else
    {
        ChannelRelease();
        StateSet(MQTT_CLIENT_STATE_CONNECTED);
    }
}

static bool PublishQueue(const char *topic, const char *payload)
{
    size_t topicLength;
    size_t payloadLength;

    if ((topic == NULL) || (payload == NULL) || mqtt_clientData.publishPending)
    {
        return false;
    }

    topicLength = strlen(topic);
    payloadLength = strlen(payload);

    if ((topicLength == 0U) || (topicLength > MQTT_MAX_TOPIC_LENGTH) ||
        (payloadLength == 0U) || (payloadLength > MQTT_MAX_PAYLOAD_LENGTH))
    {
        return false;
    }

    (void)memcpy(mqtt_clientData.pendingTopic, topic, topicLength + 1U);
    (void)memcpy(mqtt_clientData.pendingPayload, payload, payloadLength + 1U);
    mqtt_clientData.publishPending = true;
    mqtt_clientData.lastPublishSucceeded = false;
    return true;
}

static void IncomingMessageService(void)
{
    char message[480];

    if (!mqtt_clientData.connected || mqtt_clientData.publishPending ||
        !UART_GSM_MqttMessageAvailable())
    {
        return;
    }

    if (!UART_GSM_MqttMessageRead(mqtt_clientData.receivedTopic,
                                  sizeof(mqtt_clientData.receivedTopic),
                                  mqtt_clientData.receivedPayload,
                                  sizeof(mqtt_clientData.receivedPayload)))
    {
        return;
    }

    (void)snprintf(message,
                   sizeof(message),
                   "\r\n[MQTT RX] Topic: %s\r\n[MQTT RX] Payload: %s\r\n",
                   mqtt_clientData.receivedTopic,
                   mqtt_clientData.receivedPayload);
    UART_GSM_Log(message);

    if (strcmp(mqtt_clientData.receivedTopic, MQTT_COMMAND_TOPIC) != 0)
    {
        UART_GSM_Log("[MQTT RX] Ignored: topic is not the command topic.\r\n");
        return;
    }

    if (strcmp(mqtt_clientData.receivedPayload, MQTT_PING_COMMAND) == 0)
    {
        if (PublishQueue(MQTT_ACK_TOPIC, MQTT_PONG_RESPONSE))
        {
            UART_GSM_Log("[COMMAND] PING accepted. PONG acknowledgement queued.\r\n");
        }
    }
    else
    {
        const POTENTIOMETER_COMMAND_RESULT potentiometerResult =
            POTENTIOMETER_CommandExecute(
                mqtt_clientData.receivedPayload,
                mqtt_clientData.commandAcknowledgement,
                sizeof(mqtt_clientData.commandAcknowledgement));

        if (potentiometerResult != POTENTIOMETER_COMMAND_NOT_HANDLED)
        {
            if (PublishQueue(MQTT_ACK_TOPIC,
                             mqtt_clientData.commandAcknowledgement))
            {
                UART_GSM_Log(
                    potentiometerResult == POTENTIOMETER_COMMAND_ACCEPTED ?
                    "[COMMAND] Potentiometer command accepted. Acknowledgement queued.\r\n" :
                    "[COMMAND] Potentiometer command rejected. Error acknowledgement queued.\r\n");
            }
        }
        else
        {
            const bool accepted = RELAY_CONTROL_CommandExecute(
                mqtt_clientData.receivedPayload,
                mqtt_clientData.commandAcknowledgement,
                sizeof(mqtt_clientData.commandAcknowledgement));

            if (PublishQueue(MQTT_ACK_TOPIC,
                             mqtt_clientData.commandAcknowledgement))
            {
                UART_GSM_Log(accepted ?
                    "[COMMAND] Relay command accepted. Acknowledgement queued.\r\n" :
                    "[COMMAND] Command rejected. Error acknowledgement queued.\r\n");
            }
        }
    }
}

static void RelayEventService(void)
{
    if (!mqtt_clientData.connected || mqtt_clientData.publishPending)
    {
        return;
    }

    if (RELAY_CONTROL_EventRead(mqtt_clientData.commandAcknowledgement,
                                sizeof(mqtt_clientData.commandAcknowledgement)) &&
        PublishQueue(MQTT_ACK_TOPIC,
                     mqtt_clientData.commandAcknowledgement))
    {
        UART_GSM_Log(
            "[RELAY] Automatic shutdown completed. Event queued for MQTT.\r\n");
    }
}

void MQTT_CLIENT_Initialize(void)
{
    char buildInfo[320];

    (void)memset(&mqtt_clientData, 0, sizeof(mqtt_clientData));
    mqttCommandBuffer[0] = '\0';
    mqtt_clientData.state = MQTT_CLIENT_STATE_INIT;
    mqtt_clientData.reconnectDelayMs = MQTT_RECONNECT_DELAY_MS;

    (void)snprintf(
        buildInfo,
        sizeof(buildInfo),
        "\r\n[FIRMWARE BUILD] v%s %s %s\r\n"
        "[MQTT CONFIG] HiveMQ Cloud host=%s port=%u client=%s "
        "TLS=1 SNI=%u authmode=%u username_length=%u password_length=%u\r\n",
        FIRMWARE_VERSION,
        __DATE__,
        __TIME__,
        MQTT_BROKER_HOST,
        (unsigned int)MQTT_BROKER_PORT,
        MQTT_CLIENT_ID,
        (unsigned int)MQTT_TLS_ENABLE_SNI,
        (unsigned int)MQTT_TLS_AUTH_MODE,
        (unsigned int)strlen(MQTT_USERNAME),
        (unsigned int)strlen(MQTT_PASSWORD));
    UART_GSM_Log(buildInfo);

#if (MQTT_AUTOMATIC_TEST_PUBLISH != 0U)
    (void)strncpy(mqtt_clientData.pendingTopic,
                  MQTT_TELEMETRY_TOPIC,
                  sizeof(mqtt_clientData.pendingTopic) - 1U);
    mqtt_clientData.pendingTopic[sizeof(mqtt_clientData.pendingTopic) - 1U] = '\0';
    (void)strncpy(mqtt_clientData.pendingPayload,
                  MQTT_TEST_PAYLOAD,
                  sizeof(mqtt_clientData.pendingPayload) - 1U);
    mqtt_clientData.pendingPayload[sizeof(mqtt_clientData.pendingPayload) - 1U] = '\0';
    mqtt_clientData.publishPending = true;
#endif

    UART_GSM_Log("\r\n[MQTT] HiveMQ client initialized. Waiting for packet data.\r\n");
}

void MQTT_CLIENT_Tasks(void)
{
    int result = -1;
    int clientIndex = -1;
    const size_t topicLength = strlen(mqtt_clientData.pendingTopic);
    const size_t commandTopicLength = strlen(MQTT_COMMAND_TOPIC);
    const size_t payloadLength = strlen(mqtt_clientData.pendingPayload);

    if (mqtt_clientData.state == MQTT_CLIENT_STATE_INIT)
    {
        StateSet(ConfigurationValid() ?
                 MQTT_CLIENT_STATE_WAIT_NETWORK :
                 MQTT_CLIENT_STATE_CONFIG_ERROR);
    }

    if (mqtt_clientData.state == MQTT_CLIENT_STATE_CONFIG_ERROR)
    {
        if (!mqtt_clientData.configurationErrorLogged)
        {
            mqtt_clientData.configurationErrorLogged = true;
            UART_GSM_Log(
                "\r\n[MQTT CONFIG ERROR] Edit src/mqtt_config.h and paste the "
                "HiveMQ TLS hostname, MQTT username, and MQTT password. The "
                "hostname must not include mqtts:// or :8883. Then clean-build "
                "and program the PIC.\r\n");
        }
        return;
    }

    if (!GSM_ON_StageBReady())
    {
        if ((mqtt_clientData.state != MQTT_CLIENT_STATE_WAIT_NETWORK) ||
            mqtt_clientData.connected || mqtt_clientData.channelLocked)
        {
            UART_GSM_Log("\r\n[MQTT] Packet data unavailable. MQTT paused.\r\n");
        }

        ChannelRelease();
        mqtt_clientData.connected = false;
        mqtt_clientData.subscribed = false;
        UART_GSM_MqttConnectionLostClear();
        StateSet(MQTT_CLIENT_STATE_WAIT_NETWORK);
        return;
    }

    if (UART_GSM_MqttConnectionLostDetected())
    {
        ReconnectSchedule("The modem reported that the MQTT connection was lost.");
        return;
    }

    if (UART_GSM_MqttMessageDropped())
    {
        UART_GSM_Log("\r\n[MQTT RX WARNING] A command was overwritten before it was processed.\r\n");
        UART_GSM_MqttMessageDroppedClear();
    }

    IncomingMessageService();
    RelayEventService();

    switch (mqtt_clientData.state)
    {
        case MQTT_CLIENT_STATE_WAIT_NETWORK:
            UART_GSM_Log("\r\n[MQTT] Packet data ready. Connecting to HiveMQ Cloud.\r\n");
            StateSet(MQTT_CLIENT_STATE_ACQUIRE_CHANNEL);
            break;

        case MQTT_CLIENT_STATE_ACQUIRE_CHANNEL:
            if (ChannelAcquire())
            {
                StateSet(MQTT_CLIENT_STATE_CLEANUP_DISC_SEND);
            }
            break;

        case MQTT_CLIENT_STATE_CLEANUP_DISC_SEND:
            if (BuildCommand("AT+CMQTTDISC=%u,10", (unsigned int)MQTT_CLIENT_INDEX) &&
                UART_GSM_SendCommand(mqttCommandBuffer))
            {
                StateSet(MQTT_CLIENT_STATE_CLEANUP_DISC_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_CLEANUP_DISC_WAIT:
            CleanupAdvance(MQTT_CLIENT_STATE_CLEANUP_REL_SEND);
            break;

        case MQTT_CLIENT_STATE_CLEANUP_REL_SEND:
            if (BuildCommand("AT+CMQTTREL=%u", (unsigned int)MQTT_CLIENT_INDEX) &&
                UART_GSM_SendCommand(mqttCommandBuffer))
            {
                StateSet(MQTT_CLIENT_STATE_CLEANUP_REL_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_CLEANUP_REL_WAIT:
            CleanupAdvance(MQTT_CLIENT_STATE_CLEANUP_STOP_SEND);
            break;

        case MQTT_CLIENT_STATE_CLEANUP_STOP_SEND:
            if (UART_GSM_SendCommand("AT+CMQTTSTOP"))
            {
                StateSet(MQTT_CLIENT_STATE_CLEANUP_STOP_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_CLEANUP_STOP_WAIT:
            CleanupAdvance(MQTT_CLIENT_STATE_START_SEND);
            break;

        case MQTT_CLIENT_STATE_START_SEND:
            if (UART_GSM_SendCommand("AT+CMQTTSTART"))
            {
                StateSet(MQTT_CLIENT_STATE_START_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_START_WAIT:
            if (ParseOneResult("+CMQTTSTART:", &result))
            {
                if (result == 0)
                {
                    UART_GSM_Log("[MQTT] MQTT service started.\r\n");
                    StateSet(MQTT_CLIENT_STATE_TLS_VERSION_SEND);
                }
                else
                {
                    ReconnectSchedule("AT+CMQTTSTART returned a failure result.");
                }
            }
            else if (UART_GSM_ResponseHasError() || TimeExpired(MQTT_START_TIMEOUT_MS))
            {
                ReconnectSchedule("MQTT service did not start.");
            }
            break;

        case MQTT_CLIENT_STATE_TLS_VERSION_SEND:
            if (BuildCommand("AT+CSSLCFG=\"sslversion\",%u,%u",
                             (unsigned int)MQTT_TLS_CONTEXT_INDEX,
                             (unsigned int)MQTT_TLS_SSL_VERSION) &&
                UART_GSM_SendCommand(mqttCommandBuffer))
            {
                StateSet(MQTT_CLIENT_STATE_TLS_VERSION_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_TLS_VERSION_WAIT:
            if (ResponseOK())
            {
                StateSet(MQTT_CLIENT_STATE_TLS_AUTH_SEND);
            }
            else if (UART_GSM_ResponseHasError() ||
                     TimeExpired(MQTT_TLS_COMMAND_TIMEOUT_MS))
            {
                ReconnectSchedule("The modem rejected the TLS version setting.");
            }
            break;

        case MQTT_CLIENT_STATE_TLS_AUTH_SEND:
            if (BuildCommand("AT+CSSLCFG=\"authmode\",%u,%u",
                             (unsigned int)MQTT_TLS_CONTEXT_INDEX,
                             (unsigned int)MQTT_TLS_AUTH_MODE) &&
                UART_GSM_SendCommand(mqttCommandBuffer))
            {
                StateSet(MQTT_CLIENT_STATE_TLS_AUTH_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_TLS_AUTH_WAIT:
            if (ResponseOK())
            {
                StateSet(MQTT_CLIENT_STATE_TLS_SNI_SEND);
            }
            else if (UART_GSM_ResponseHasError() ||
                     TimeExpired(MQTT_TLS_COMMAND_TIMEOUT_MS))
            {
                ReconnectSchedule("The modem rejected the TLS authentication mode.");
            }
            break;

        case MQTT_CLIENT_STATE_TLS_SNI_SEND:
            if (BuildCommand("AT+CSSLCFG=\"enableSNI\",%u,%u",
                             (unsigned int)MQTT_TLS_CONTEXT_INDEX,
                             (unsigned int)MQTT_TLS_ENABLE_SNI) &&
                UART_GSM_SendCommand(mqttCommandBuffer))
            {
                StateSet(MQTT_CLIENT_STATE_TLS_SNI_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_TLS_SNI_WAIT:
            if (ResponseOK())
            {
                UART_GSM_Log("[MQTT] TLS 1.2 context configured; SNI enabled.\r\n");
                StateSet(MQTT_CLIENT_STATE_ACQUIRE_SEND);
            }
            else if (UART_GSM_ResponseHasError() ||
                     TimeExpired(MQTT_TLS_COMMAND_TIMEOUT_MS))
            {
                ReconnectSchedule("The modem rejected the TLS SNI setting.");
            }
            break;

        case MQTT_CLIENT_STATE_ACQUIRE_SEND:
            if (BuildCommand("AT+CMQTTACCQ=%u,\"%s\",%u",
                             (unsigned int)MQTT_CLIENT_INDEX,
                             MQTT_CLIENT_ID,
                             (unsigned int)MQTT_SECURE_CLIENT) &&
                UART_GSM_SendCommand(mqttCommandBuffer))
            {
                StateSet(MQTT_CLIENT_STATE_ACQUIRE_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_ACQUIRE_WAIT:
            if (ResponseOK())
            {
                UART_GSM_Log("[MQTT] Secure MQTT client acquired.\r\n");
                StateSet(MQTT_CLIENT_STATE_SSL_BIND_SEND);
            }
            else if (UART_GSM_ResponseHasError() || TimeExpired(MQTT_COMMAND_TIMEOUT_MS))
            {
                ReconnectSchedule("The modem could not acquire the secure MQTT client.");
            }
            break;

        case MQTT_CLIENT_STATE_SSL_BIND_SEND:
            if (BuildCommand("AT+CMQTTSSLCFG=%u,%u",
                             (unsigned int)MQTT_CLIENT_INDEX,
                             (unsigned int)MQTT_TLS_CONTEXT_INDEX) &&
                UART_GSM_SendCommand(mqttCommandBuffer))
            {
                StateSet(MQTT_CLIENT_STATE_SSL_BIND_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_SSL_BIND_WAIT:
            if (ResponseOK())
            {
                UART_GSM_Log("[MQTT] TLS context bound to MQTT client.\r\n");
                StateSet(MQTT_CLIENT_STATE_VERSION_SEND);
            }
            else if (UART_GSM_ResponseHasError() || TimeExpired(MQTT_COMMAND_TIMEOUT_MS))
            {
                ReconnectSchedule("The modem could not bind TLS to the MQTT client.");
            }
            break;

        case MQTT_CLIENT_STATE_VERSION_SEND:
            if (BuildCommand("AT+CMQTTCFG=\"version\",%u,4",
                             (unsigned int)MQTT_CLIENT_INDEX) &&
                UART_GSM_SendCommand(mqttCommandBuffer))
            {
                StateSet(MQTT_CLIENT_STATE_VERSION_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_VERSION_WAIT:
            if (ResponseOK())
            {
                UART_GSM_Log("[MQTT] Protocol set to MQTT 3.1.1.\r\n");
                StateSet(MQTT_CLIENT_STATE_CONNECT_SEND);
            }
            else if (UART_GSM_ResponseHasError() || TimeExpired(MQTT_COMMAND_TIMEOUT_MS))
            {
                ReconnectSchedule("The modem rejected MQTT 3.1.1 configuration.");
            }
            break;

        case MQTT_CLIENT_STATE_CONNECT_SEND:
            if (!BuildCommand(
                    "AT+CMQTTCONNECT=%u,\"tcp://%s:%u\",%u,%u,\"%s\",\"%s\"",
                    (unsigned int)MQTT_CLIENT_INDEX,
                    MQTT_BROKER_HOST,
                    (unsigned int)MQTT_BROKER_PORT,
                    (unsigned int)MQTT_KEEPALIVE_SECONDS,
                    (unsigned int)MQTT_CLEAN_SESSION,
                    MQTT_USERNAME,
                    MQTT_PASSWORD))
            {
                ReconnectSchedule("The generated connect command exceeded its buffer.");
            }
            else
            {
                char connectionInfo[224];

                (void)snprintf(connectionInfo,
                               sizeof(connectionInfo),
                               "[MQTT] Connecting to %s:%u as %s.\r\n",
                               MQTT_BROKER_HOST,
                               (unsigned int)MQTT_BROKER_PORT,
                               MQTT_USERNAME);
                UART_GSM_Log(connectionInfo);

                if (UART_GSM_SendCommandRedacted(
                        mqttCommandBuffer,
                        "AT+CMQTTCONNECT=<HiveMQ TLS parameters hidden>"))
                {
                    StateSet(MQTT_CLIENT_STATE_CONNECT_WAIT);
                }
            }
            break;

        case MQTT_CLIENT_STATE_CONNECT_WAIT:
            if (ParseClientResult("+CMQTTCONNECT:", &clientIndex, &result))
            {
                if ((clientIndex == (int)MQTT_CLIENT_INDEX) && (result == 0))
                {
                    UART_GSM_Log(
                        "[MQTT] Broker session established. "
                        "Subscribing to command topic.\r\n");
                    StateSet(MQTT_CLIENT_STATE_SUB_TOPIC_COMMAND_SEND);
                }
                else
                {
                    char reason[192];

                    (void)snprintf(reason,
                                   sizeof(reason),
                                   "HiveMQ connection failed with modem result %d. "
                                   "Check hostname, credentials, TLS, and HiveMQ permissions.",
                                   result);
                    ReconnectSchedule(reason);
                }
            }
            else if (UART_GSM_ResponseHasError())
            {
                ReconnectSchedule("The modem rejected AT+CMQTTCONNECT immediately.");
            }
            else if (TimeExpired(MQTT_CONNECT_TIMEOUT_MS))
            {
                ReconnectSchedule("The HiveMQ TLS connection timed out.");
            }
            break;

        case MQTT_CLIENT_STATE_SUB_TOPIC_COMMAND_SEND:
            if (BuildCommand("AT+CMQTTSUBTOPIC=%u,%u,%u",
                             (unsigned int)MQTT_CLIENT_INDEX,
                             (unsigned int)commandTopicLength,
                             (unsigned int)MQTT_QOS) &&
                UART_GSM_SendCommand(mqttCommandBuffer))
            {
                StateSet(MQTT_CLIENT_STATE_SUB_TOPIC_PROMPT_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_SUB_TOPIC_PROMPT_WAIT:
            if (UART_GSM_ResponseContains(">"))
            {
                StateSet(MQTT_CLIENT_STATE_SUB_TOPIC_DATA_SEND);
            }
            else if (UART_GSM_ResponseHasError() ||
                     TimeExpired(MQTT_COMMAND_TIMEOUT_MS))
            {
                ReconnectSchedule(
                    "The modem did not request the MQTT subscription topic.");
            }
            break;

        case MQTT_CLIENT_STATE_SUB_TOPIC_DATA_SEND:
            if (UART_GSM_SendRaw(MQTT_COMMAND_TOPIC, commandTopicLength))
            {
                StateSet(MQTT_CLIENT_STATE_SUB_TOPIC_DATA_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_SUB_TOPIC_DATA_WAIT:
            if (ResponseOK())
            {
                StateSet(MQTT_CLIENT_STATE_SUBSCRIBE_SEND);
            }
            else if (UART_GSM_ResponseHasError() ||
                     TimeExpired(MQTT_COMMAND_TIMEOUT_MS))
            {
                ReconnectSchedule(
                    "The modem rejected the MQTT subscription topic.");
            }
            break;

        case MQTT_CLIENT_STATE_SUBSCRIBE_SEND:
            if (BuildCommand("AT+CMQTTSUB=%u",
                             (unsigned int)MQTT_CLIENT_INDEX) &&
                UART_GSM_SendCommand(mqttCommandBuffer))
            {
                StateSet(MQTT_CLIENT_STATE_SUBSCRIBE_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_SUBSCRIBE_WAIT:
            if (ParseClientResult("+CMQTTSUB:", &clientIndex, &result))
            {
                if ((clientIndex == (int)MQTT_CLIENT_INDEX) && (result == 0))
                {
                    ConnectedEnter();
                }
                else
                {
                    ReconnectSchedule(
                        "The MQTT command-topic subscription failed.");
                }
            }
            else if (UART_GSM_ResponseHasError() ||
                     TimeExpired(MQTT_COMMAND_TIMEOUT_MS))
            {
                ReconnectSchedule(
                    "The MQTT command-topic subscription timed out.");
            }
            break;

        case MQTT_CLIENT_STATE_CONNECTED:
            if (mqtt_clientData.publishPending)
            {
                StateSet(MQTT_CLIENT_STATE_ACQUIRE_PUBLISH_CHANNEL);
            }
            break;

        case MQTT_CLIENT_STATE_ACQUIRE_PUBLISH_CHANNEL:
            if (ChannelAcquire())
            {
                StateSet(MQTT_CLIENT_STATE_TOPIC_COMMAND_SEND);
            }
            break;

        case MQTT_CLIENT_STATE_TOPIC_COMMAND_SEND:
            if (!mqtt_clientData.publishPending || (payloadLength == 0U))
            {
                ChannelRelease();
                StateSet(MQTT_CLIENT_STATE_CONNECTED);
            }
            else if (BuildCommand("AT+CMQTTTOPIC=%u,%u",
                                  (unsigned int)MQTT_CLIENT_INDEX,
                                  (unsigned int)topicLength) &&
                     UART_GSM_SendCommand(mqttCommandBuffer))
            {
                StateSet(MQTT_CLIENT_STATE_TOPIC_PROMPT_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_TOPIC_PROMPT_WAIT:
            if (UART_GSM_ResponseContains(">"))
            {
                StateSet(MQTT_CLIENT_STATE_TOPIC_DATA_SEND);
            }
            else if (UART_GSM_ResponseHasError() || TimeExpired(MQTT_COMMAND_TIMEOUT_MS))
            {
                ReconnectSchedule("The modem did not request MQTT topic data.");
            }
            break;

        case MQTT_CLIENT_STATE_TOPIC_DATA_SEND:
            if (UART_GSM_SendRaw(mqtt_clientData.pendingTopic, topicLength))
            {
                StateSet(MQTT_CLIENT_STATE_TOPIC_DATA_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_TOPIC_DATA_WAIT:
            if (ResponseOK())
            {
                StateSet(MQTT_CLIENT_STATE_PAYLOAD_COMMAND_SEND);
            }
            else if (UART_GSM_ResponseHasError() || TimeExpired(MQTT_COMMAND_TIMEOUT_MS))
            {
                ReconnectSchedule("The modem rejected the MQTT topic.");
            }
            break;

        case MQTT_CLIENT_STATE_PAYLOAD_COMMAND_SEND:
            if (BuildCommand("AT+CMQTTPAYLOAD=%u,%u",
                             (unsigned int)MQTT_CLIENT_INDEX,
                             (unsigned int)payloadLength) &&
                UART_GSM_SendCommand(mqttCommandBuffer))
            {
                StateSet(MQTT_CLIENT_STATE_PAYLOAD_PROMPT_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_PAYLOAD_PROMPT_WAIT:
            if (UART_GSM_ResponseContains(">"))
            {
                StateSet(MQTT_CLIENT_STATE_PAYLOAD_DATA_SEND);
            }
            else if (UART_GSM_ResponseHasError() || TimeExpired(MQTT_COMMAND_TIMEOUT_MS))
            {
                ReconnectSchedule("The modem did not request MQTT payload data.");
            }
            break;

        case MQTT_CLIENT_STATE_PAYLOAD_DATA_SEND:
            if (UART_GSM_SendRaw(mqtt_clientData.pendingPayload, payloadLength))
            {
                StateSet(MQTT_CLIENT_STATE_PAYLOAD_DATA_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_PAYLOAD_DATA_WAIT:
            if (ResponseOK())
            {
                StateSet(MQTT_CLIENT_STATE_PUBLISH_SEND);
            }
            else if (UART_GSM_ResponseHasError() || TimeExpired(MQTT_COMMAND_TIMEOUT_MS))
            {
                ReconnectSchedule("The modem rejected the MQTT payload.");
            }
            break;

        case MQTT_CLIENT_STATE_PUBLISH_SEND:
            if (BuildCommand("AT+CMQTTPUB=%u,%u,%u",
                             (unsigned int)MQTT_CLIENT_INDEX,
                             (unsigned int)MQTT_QOS,
                             (unsigned int)MQTT_PUBLISH_TIMEOUT_SECONDS) &&
                UART_GSM_SendCommand(mqttCommandBuffer))
            {
                StateSet(MQTT_CLIENT_STATE_PUBLISH_WAIT);
            }
            break;

        case MQTT_CLIENT_STATE_PUBLISH_WAIT:
            if (ParseClientResult("+CMQTTPUB:", &clientIndex, &result))
            {
                if ((clientIndex == (int)MQTT_CLIENT_INDEX) && (result == 0))
                {
                    char publishMessage[224];

                    mqtt_clientData.publishPending = false;
                    mqtt_clientData.lastPublishSucceeded = true;

                    (void)snprintf(publishMessage,
                                   sizeof(publishMessage),
                                   "\r\n[MQTT] Publish OK: %s\r\n",
                                   mqtt_clientData.pendingTopic);
                    UART_GSM_Log(publishMessage);

                    ChannelRelease();
                    StateSet(MQTT_CLIENT_STATE_CONNECTED);
                }
                else
                {
                    ReconnectSchedule("The MQTT publish returned a failure result.");
                }
            }
            else if (UART_GSM_ResponseHasError() || TimeExpired(MQTT_PUBLISH_TIMEOUT_MS))
            {
                ReconnectSchedule("The MQTT publish timed out.");
            }
            break;

        case MQTT_CLIENT_STATE_RECONNECT_WAIT:
            if (TimeExpired(mqtt_clientData.reconnectDelayMs))
            {
                StateSet(MQTT_CLIENT_STATE_ACQUIRE_CHANNEL);
            }
            break;

        default:
            ReconnectSchedule("Invalid MQTT state detected.");
            break;
    }
}

bool MQTT_CLIENT_PublishTelemetry(const char *jsonPayload)
{
    return PublishQueue(MQTT_TELEMETRY_TOPIC, jsonPayload);
}

bool MQTT_CLIENT_PublishAck(const char *payload)
{
    return PublishQueue(MQTT_ACK_TOPIC, payload);
}

bool MQTT_CLIENT_IsConnected(void)
{
    return mqtt_clientData.connected;
}

bool MQTT_CLIENT_IsSubscribed(void)
{
    return mqtt_clientData.subscribed;
}

bool MQTT_CLIENT_LastPublishSucceeded(void)
{
    return mqtt_clientData.lastPublishSucceeded;
}

MQTT_CLIENT_STATES MQTT_CLIENT_StateGet(void)
{
    return mqtt_clientData.state;
}
