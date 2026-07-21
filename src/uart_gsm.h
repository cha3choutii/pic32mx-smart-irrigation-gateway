#ifndef UART_GSM_H
#define UART_GSM_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "configuration.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UART_GSM_MQTT_TOPIC_MAX_LENGTH       128U
#define UART_GSM_MQTT_PAYLOAD_MAX_LENGTH     256U

/* UART1 = PIC32MX795 <-> A7682E; UART6 = PIC32MX795 -> PC diagnostics. */
void UART_GSM_Initialize(void);
void UART_GSM_Tasks(void);

/* Sends one AT command. A trailing carriage return is added automatically. */
bool UART_GSM_SendCommand(const char *command);

/* Sends an AT command while printing a redacted form to UART6 diagnostics. */
bool UART_GSM_SendCommandRedacted(const char *command,
                                  const char *displayCommand);

/* Sends an exact binary/text block without appending CR or LF. */
bool UART_GSM_SendRaw(const void *data, size_t length);

void UART_GSM_ClearResponse(void);
bool UART_GSM_ResponseContains(const char *token);
bool UART_GSM_ResponseHasError(void);
const char *UART_GSM_ResponseGet(void);
size_t UART_GSM_ResponseLengthGet(void);
bool UART_GSM_CommandTransmitBusy(void);

/* Sticky A7682E unsolicited events, independent of the response buffer. */
bool UART_GSM_ModemRestartDetected(void);
void UART_GSM_ModemRestartClear(void);
bool UART_GSM_MqttConnectionLostDetected(void);
void UART_GSM_MqttConnectionLostClear(void);

/*
 * MQTT receive URCs are asynchronous and may arrive while another AT command
 * is active.  The UART layer therefore assembles +CMQTTRXSTART/TOPIC/PAYLOAD/
 * END independently from the normal command-response buffer.
 */
bool UART_GSM_MqttMessageAvailable(void);
bool UART_GSM_MqttMessageRead(char *topic,
                              size_t topicSize,
                              char *payload,
                              size_t payloadSize);
bool UART_GSM_MqttMessageDropped(void);
void UART_GSM_MqttMessageDroppedClear(void);

void UART_GSM_Log(const char *text);

#ifdef __cplusplus
}
#endif

#endif /* UART_GSM_H */
