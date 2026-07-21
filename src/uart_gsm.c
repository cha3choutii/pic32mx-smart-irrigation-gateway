#include "definitions.h"
#include "uart_gsm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GSM_RESPONSE_BUFFER_SIZE      4096U
#define GSM_COMMAND_BUFFER_SIZE        512U
#define GSM_RAW_TX_BUFFER_SIZE         512U
#define DEBUG_QUEUE_SIZE              4096U
#define DEBUG_TX_CHUNK_SIZE             64U

#define MODEM_RESTART_TOKEN              "*ATREADY: 1"
#define MQTT_CONNECTION_LOST_TOKEN       "+CMQTTCONNLOST"
#define MQTT_NO_NETWORK_TOKEN            "+CMQTTNONET"

#define MQTT_RX_LINE_BUFFER_SIZE          128U

typedef enum
{
    MQTT_RX_STATE_IDLE = 0,
    MQTT_RX_STATE_WAIT_TOPIC_HEADER,
    MQTT_RX_STATE_READ_TOPIC,
    MQTT_RX_STATE_WAIT_PAYLOAD_HEADER,
    MQTT_RX_STATE_READ_PAYLOAD,
    MQTT_RX_STATE_WAIT_END
} MQTT_RX_STATES;

static uint8_t gsmRxByte;
static bool gsmReadArmed;

static char gsmResponse[GSM_RESPONSE_BUFFER_SIZE];
static size_t gsmResponseLength;

/* UART1_Write() is asynchronous, so source buffers must remain valid. */
static char gsmCommandBuffer[GSM_COMMAND_BUFFER_SIZE];
static uint8_t gsmRawTxBuffer[GSM_RAW_TX_BUFFER_SIZE];

static char debugQueue[DEBUG_QUEUE_SIZE];
static size_t debugHead;
static size_t debugTail;
static char debugTxChunk[DEBUG_TX_CHUNK_SIZE];

static bool modemRestartDetected;
static size_t modemRestartMatchIndex;
static bool mqttConnectionLostDetected;
static size_t mqttConnectionLostMatchIndex;
static size_t mqttNoNetworkMatchIndex;

static MQTT_RX_STATES mqttRxState;
static char mqttRxLine[MQTT_RX_LINE_BUFFER_SIZE];
static size_t mqttRxLineLength;
static size_t mqttRxExpectedTopicLength;
static size_t mqttRxExpectedPayloadLength;
static size_t mqttRxChunkRemaining;
static char mqttRxTopic[UART_GSM_MQTT_TOPIC_MAX_LENGTH + 1U];
static char mqttRxPayload[UART_GSM_MQTT_PAYLOAD_MAX_LENGTH + 1U];
static size_t mqttRxTopicLength;
static size_t mqttRxPayloadLength;
static bool mqttRxMessageReady;
static bool mqttRxMessageDropped;

static void MqttRxAssemblyReset(void)
{
    mqttRxState = MQTT_RX_STATE_IDLE;
    mqttRxLineLength = 0U;
    mqttRxLine[0] = '\0';
    mqttRxExpectedTopicLength = 0U;
    mqttRxExpectedPayloadLength = 0U;
    mqttRxChunkRemaining = 0U;
    mqttRxTopicLength = 0U;
    mqttRxPayloadLength = 0U;
    mqttRxTopic[0] = '\0';
    mqttRxPayload[0] = '\0';
}

static bool ParseMqttRxStart(const char *line,
                             size_t *topicLength,
                             size_t *payloadLength)
{
    const char *p = strstr(line, "+CMQTTRXSTART:");
    char *end;
    long clientIndex;
    long topicValue;
    long payloadValue;

    if ((p == NULL) || (topicLength == NULL) || (payloadLength == NULL))
    {
        return false;
    }

    p += strlen("+CMQTTRXSTART:");
    clientIndex = strtol(p, &end, 10);
    if ((end == p) || (*end != ','))
    {
        return false;
    }

    p = end + 1;
    topicValue = strtol(p, &end, 10);
    if ((end == p) || (*end != ','))
    {
        return false;
    }

    p = end + 1;
    payloadValue = strtol(p, &end, 10);

    if ((end == p) || (clientIndex != 0L) ||
        (topicValue <= 0L) ||
        (topicValue > (long)UART_GSM_MQTT_TOPIC_MAX_LENGTH) ||
        (payloadValue < 0L) ||
        (payloadValue > (long)UART_GSM_MQTT_PAYLOAD_MAX_LENGTH))
    {
        return false;
    }

    *topicLength = (size_t)topicValue;
    *payloadLength = (size_t)payloadValue;
    return true;
}

static bool ParseMqttRxChunkHeader(const char *line,
                                   const char *prefix,
                                   size_t *chunkLength)
{
    const char *p;
    char *end;
    long clientIndex;
    long lengthValue;

    if ((line == NULL) || (prefix == NULL) || (chunkLength == NULL))
    {
        return false;
    }

    p = strstr(line, prefix);
    if (p == NULL)
    {
        return false;
    }

    p += strlen(prefix);
    clientIndex = strtol(p, &end, 10);
    if ((end == p) || (*end != ','))
    {
        return false;
    }

    p = end + 1;
    lengthValue = strtol(p, &end, 10);
    if ((end == p) || (clientIndex != 0L) || (lengthValue < 0L))
    {
        return false;
    }

    *chunkLength = (size_t)lengthValue;
    return true;
}

static void MqttRxLineProcess(void)
{
    size_t length = 0U;
    size_t payloadLength = 0U;

    mqttRxLine[mqttRxLineLength] = '\0';

    if (strstr(mqttRxLine, "+CMQTTRXSTART:") != NULL)
    {
        if (mqttRxMessageReady)
        {
            mqttRxMessageDropped = true;
            mqttRxMessageReady = false;
        }

        if (ParseMqttRxStart(mqttRxLine, &length, &payloadLength))
        {
            MqttRxAssemblyReset();
            mqttRxExpectedTopicLength = length;
            mqttRxExpectedPayloadLength = payloadLength;
            mqttRxState = MQTT_RX_STATE_WAIT_TOPIC_HEADER;
        }
        else
        {
            MqttRxAssemblyReset();
        }
    }
    else if ((mqttRxState == MQTT_RX_STATE_WAIT_TOPIC_HEADER) &&
             ParseMqttRxChunkHeader(mqttRxLine,
                                    "+CMQTTRXTOPIC:",
                                    &length))
    {
        if ((length == 0U) ||
            (length > (mqttRxExpectedTopicLength - mqttRxTopicLength)))
        {
            MqttRxAssemblyReset();
        }
        else
        {
            mqttRxChunkRemaining = length;
            mqttRxState = MQTT_RX_STATE_READ_TOPIC;
        }
    }
    else if ((mqttRxState == MQTT_RX_STATE_WAIT_PAYLOAD_HEADER) &&
             ParseMqttRxChunkHeader(mqttRxLine,
                                    "+CMQTTRXPAYLOAD:",
                                    &length))
    {
        if (length > (mqttRxExpectedPayloadLength - mqttRxPayloadLength))
        {
            MqttRxAssemblyReset();
        }
        else if (length == 0U)
        {
            mqttRxState = MQTT_RX_STATE_WAIT_END;
        }
        else
        {
            mqttRxChunkRemaining = length;
            mqttRxState = MQTT_RX_STATE_READ_PAYLOAD;
        }
    }
    else if ((mqttRxState == MQTT_RX_STATE_WAIT_END) &&
             (strstr(mqttRxLine, "+CMQTTRXEND:") != NULL))
    {
        if ((mqttRxTopicLength == mqttRxExpectedTopicLength) &&
            (mqttRxPayloadLength == mqttRxExpectedPayloadLength))
        {
            mqttRxTopic[mqttRxTopicLength] = '\0';
            mqttRxPayload[mqttRxPayloadLength] = '\0';
            mqttRxMessageReady = true;
            mqttRxState = MQTT_RX_STATE_IDLE;
        }
        else
        {
            MqttRxAssemblyReset();
        }
    }

    mqttRxLineLength = 0U;
    mqttRxLine[0] = '\0';
}

static void MqttRxParserProcessByte(char value)
{
    if (mqttRxState == MQTT_RX_STATE_READ_TOPIC)
    {
        mqttRxTopic[mqttRxTopicLength] = value;
        mqttRxTopicLength++;
        mqttRxChunkRemaining--;

        if (mqttRxChunkRemaining == 0U)
        {
            mqttRxTopic[mqttRxTopicLength] = '\0';
            mqttRxState = (mqttRxTopicLength < mqttRxExpectedTopicLength) ?
                          MQTT_RX_STATE_WAIT_TOPIC_HEADER :
                          MQTT_RX_STATE_WAIT_PAYLOAD_HEADER;
        }
        return;
    }

    if (mqttRxState == MQTT_RX_STATE_READ_PAYLOAD)
    {
        mqttRxPayload[mqttRxPayloadLength] = value;
        mqttRxPayloadLength++;
        mqttRxChunkRemaining--;

        if (mqttRxChunkRemaining == 0U)
        {
            mqttRxPayload[mqttRxPayloadLength] = '\0';
            mqttRxState = (mqttRxPayloadLength < mqttRxExpectedPayloadLength) ?
                          MQTT_RX_STATE_WAIT_PAYLOAD_HEADER :
                          MQTT_RX_STATE_WAIT_END;
        }
        return;
    }

    if (mqttRxLineLength < (MQTT_RX_LINE_BUFFER_SIZE - 1U))
    {
        mqttRxLine[mqttRxLineLength] = value;
        mqttRxLineLength++;
    }
    else
    {
        mqttRxLineLength = 0U;
    }

    if (value == '\n')
    {
        MqttRxLineProcess();
    }
}

static void DebugQueuePushByte(char value)
{
    const size_t nextHead = (debugHead + 1U) % DEBUG_QUEUE_SIZE;

    if (nextHead != debugTail)
    {
        debugQueue[debugHead] = value;
        debugHead = nextHead;
    }
}

static void DebugQueuePushString(const char *text)
{
    if (text == NULL)
    {
        return;
    }

    while (*text != '\0')
    {
        DebugQueuePushByte(*text);
        text++;
    }
}

static void DebugTransmitService(void)
{
    size_t count = 0U;
    size_t oldTail;

    if (UART6_WriteIsBusy() || (debugHead == debugTail))
    {
        return;
    }

    oldTail = debugTail;

    while ((count < DEBUG_TX_CHUNK_SIZE) && (debugTail != debugHead))
    {
        debugTxChunk[count] = debugQueue[debugTail];
        debugTail = (debugTail + 1U) % DEBUG_QUEUE_SIZE;
        count++;
    }

    if (!UART6_Write(debugTxChunk, count))
    {
        debugTail = oldTail;
    }
}

static void StickyTokenProcessByte(char value,
                                   const char *token,
                                   size_t tokenLength,
                                   size_t *matchIndex,
                                   bool *detected)
{
    if ((token == NULL) || (matchIndex == NULL) ||
        (detected == NULL) || (tokenLength == 0U))
    {
        return;
    }

    if (value == token[*matchIndex])
    {
        (*matchIndex)++;

        if (*matchIndex >= tokenLength)
        {
            *detected = true;
            *matchIndex = 0U;
        }
    }
    else
    {
        *matchIndex = (value == token[0]) ? 1U : 0U;
    }
}

static void ModemEventProcessByte(char value)
{
    StickyTokenProcessByte(value,
                           MODEM_RESTART_TOKEN,
                           sizeof(MODEM_RESTART_TOKEN) - 1U,
                           &modemRestartMatchIndex,
                           &modemRestartDetected);

    StickyTokenProcessByte(value,
                           MQTT_CONNECTION_LOST_TOKEN,
                           sizeof(MQTT_CONNECTION_LOST_TOKEN) - 1U,
                           &mqttConnectionLostMatchIndex,
                           &mqttConnectionLostDetected);

    StickyTokenProcessByte(value,
                           MQTT_NO_NETWORK_TOKEN,
                           sizeof(MQTT_NO_NETWORK_TOKEN) - 1U,
                           &mqttNoNetworkMatchIndex,
                           &mqttConnectionLostDetected);
}

static void ResponseAppendByte(char value)
{
    if (gsmResponseLength >= (GSM_RESPONSE_BUFFER_SIZE - 1U))
    {
        const size_t keepCount = GSM_RESPONSE_BUFFER_SIZE / 2U;

        (void)memmove(gsmResponse,
                      &gsmResponse[gsmResponseLength - keepCount],
                      keepCount);
        gsmResponseLength = keepCount;
    }

    gsmResponse[gsmResponseLength] = value;
    gsmResponseLength++;
    gsmResponse[gsmResponseLength] = '\0';
}

static void GsmReceiveService(void)
{
    if (gsmReadArmed && !UART1_ReadIsBusy())
    {
        const UART_ERROR error = UART1_ErrorGet();
        gsmReadArmed = false;

        if (error == UART_ERROR_NONE)
        {
            ModemEventProcessByte((char)gsmRxByte);
            MqttRxParserProcessByte((char)gsmRxByte);
            ResponseAppendByte((char)gsmRxByte);
            DebugQueuePushByte((char)gsmRxByte);
        }
        else
        {
            DebugQueuePushString(
                "\r\n[UART1 ERROR] Receive error; restarting one-byte read.\r\n");
        }
    }

    if (!gsmReadArmed)
    {
        gsmReadArmed = UART1_Read(&gsmRxByte, 1U);
    }
}

static bool SendCommandInternal(const char *command,
                                const char *displayCommand)
{
    size_t commandLength;

    if ((command == NULL) || UART1_WriteIsBusy())
    {
        return false;
    }

    commandLength = strlen(command);

    if ((commandLength == 0U) ||
        (commandLength > (GSM_COMMAND_BUFFER_SIZE - 2U)))
    {
        return false;
    }

    (void)memcpy(gsmCommandBuffer, command, commandLength);
    gsmCommandBuffer[commandLength] = '\r';
    gsmCommandBuffer[commandLength + 1U] = '\0';

    UART_GSM_ClearResponse();

    DebugQueuePushString("\r\n[PIC -> GSM] ");
    DebugQueuePushString((displayCommand != NULL) ? displayCommand : command);
    DebugQueuePushString("\r\n");

    return UART1_Write(gsmCommandBuffer, commandLength + 1U);
}

void UART_GSM_Initialize(void)
{
    gsmRxByte = 0U;
    gsmReadArmed = false;
    gsmResponseLength = 0U;
    gsmResponse[0] = '\0';
    gsmCommandBuffer[0] = '\0';
    debugHead = 0U;
    debugTail = 0U;
    modemRestartDetected = false;
    modemRestartMatchIndex = 0U;
    mqttConnectionLostDetected = false;
    mqttConnectionLostMatchIndex = 0U;
    mqttNoNetworkMatchIndex = 0U;
    mqttRxMessageReady = false;
    mqttRxMessageDropped = false;
    MqttRxAssemblyReset();

    DebugQueuePushString("\r\n================================================\r\n");
    DebugQueuePushString(" PIC32MX795 + A7682E + HiveMQ Cloud MQTT v1.3\r\n");
    DebugQueuePushString(" UART1: modem, UART6: terminal diagnostics\r\n");
    DebugQueuePushString("================================================\r\n");

    gsmReadArmed = UART1_Read(&gsmRxByte, 1U);
}

void UART_GSM_Tasks(void)
{
    GsmReceiveService();
    DebugTransmitService();
}

bool UART_GSM_SendCommand(const char *command)
{
    return SendCommandInternal(command, command);
}

bool UART_GSM_SendCommandRedacted(const char *command,
                                  const char *displayCommand)
{
    return SendCommandInternal(command, displayCommand);
}

bool UART_GSM_SendRaw(const void *data, size_t length)
{
    char message[80];

    if ((data == NULL) || (length == 0U) ||
        (length > sizeof(gsmRawTxBuffer)) || UART1_WriteIsBusy())
    {
        return false;
    }

    (void)memcpy(gsmRawTxBuffer, data, length);
    UART_GSM_ClearResponse();

    (void)snprintf(message,
                   sizeof(message),
                   "\r\n[PIC -> GSM RAW] %u bytes\r\n",
                   (unsigned int)length);
    DebugQueuePushString(message);

    return UART1_Write(gsmRawTxBuffer, length);
}

void UART_GSM_ClearResponse(void)
{
    gsmResponseLength = 0U;
    gsmResponse[0] = '\0';
}

bool UART_GSM_ResponseContains(const char *token)
{
    if ((token == NULL) || (*token == '\0'))
    {
        return false;
    }

    return strstr(gsmResponse, token) != NULL;
}

bool UART_GSM_ResponseHasError(void)
{
    return UART_GSM_ResponseContains("\r\nERROR\r\n") ||
           UART_GSM_ResponseContains("+CME ERROR:") ||
           UART_GSM_ResponseContains("+CMS ERROR:");
}

const char *UART_GSM_ResponseGet(void)
{
    return gsmResponse;
}

size_t UART_GSM_ResponseLengthGet(void)
{
    return gsmResponseLength;
}

bool UART_GSM_CommandTransmitBusy(void)
{
    return UART1_WriteIsBusy();
}

bool UART_GSM_ModemRestartDetected(void)
{
    return modemRestartDetected;
}

void UART_GSM_ModemRestartClear(void)
{
    modemRestartDetected = false;
    modemRestartMatchIndex = 0U;
}

bool UART_GSM_MqttConnectionLostDetected(void)
{
    return mqttConnectionLostDetected;
}

void UART_GSM_MqttConnectionLostClear(void)
{
    mqttConnectionLostDetected = false;
    mqttConnectionLostMatchIndex = 0U;
    mqttNoNetworkMatchIndex = 0U;
}

bool UART_GSM_MqttMessageAvailable(void)
{
    return mqttRxMessageReady;
}

bool UART_GSM_MqttMessageRead(char *topic,
                              size_t topicSize,
                              char *payload,
                              size_t payloadSize)
{
    if (!mqttRxMessageReady || (topic == NULL) || (payload == NULL) ||
        (topicSize <= mqttRxTopicLength) ||
        (payloadSize <= mqttRxPayloadLength))
    {
        return false;
    }

    (void)memcpy(topic, mqttRxTopic, mqttRxTopicLength + 1U);
    (void)memcpy(payload, mqttRxPayload, mqttRxPayloadLength + 1U);

    mqttRxMessageReady = false;
    MqttRxAssemblyReset();
    return true;
}

bool UART_GSM_MqttMessageDropped(void)
{
    return mqttRxMessageDropped;
}

void UART_GSM_MqttMessageDroppedClear(void)
{
    mqttRxMessageDropped = false;
}

void UART_GSM_Log(const char *text)
{
    DebugQueuePushString(text);
}
