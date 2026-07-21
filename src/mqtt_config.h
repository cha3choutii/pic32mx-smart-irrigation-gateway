#ifndef MQTT_CONFIG_H
#define MQTT_CONFIG_H
#include "mqtt_credentials.h"
/*
 * HiveMQ Cloud connection settings.
 *
 * Copy these three values from the HiveMQ Cloud console:
 *   1. Overview -> TLS MQTT URL: use only the hostname, without mqtts://
 *   2. Access Management -> Username
 *   3. Access Management -> Password
 *
 * Example hostname format:
 *   xxxxxxxxxxxx.s1.eu.hivemq.cloud
 */
#define MQTT_BROKER_HOST                 "671fd204cecd4669bc79f3058a207556.s1.eu.hivemq.cloud"
#define MQTT_BROKER_PORT                 8883U


/* Must be unique among clients connected to the same broker. */
#define FIRMWARE_VERSION                 "1.4-POT-MQTT"
#define MQTT_CLIENT_ID                   "pic32-irrigation-001"
#define MQTT_CONNECTION_LABEL            "HiveMQ Cloud"

/* HiveMQ Cloud requires MQTT over TLS. */
#define MQTT_CLIENT_INDEX                0U
#define MQTT_SECURE_CLIENT               1U
#define MQTT_TLS_CONTEXT_INDEX           0U

/*
 * SIMCom CSSLCFG SSL version values:
 *   3 = TLS 1.2
 *   4 = negotiate all supported versions
 * TLS 1.2 is selected deliberately for HiveMQ Cloud.
 */
#define MQTT_TLS_SSL_VERSION             3U

/*
 * 0 = encrypted TLS connection without server-certificate verification.
 *     This is the default here because the project does not yet upload a CA
 *     certificate into the A7682E file system.
 * 1 = verify the broker certificate. This additionally requires configuring
 *     a CA file with AT+CCERTDOWN and AT+CSSLCFG="cacert",...
 */
#define MQTT_TLS_AUTH_MODE               0U
#define MQTT_TLS_ENABLE_SNI              1U

/* MQTT protocol/session settings. */
#define MQTT_KEEPALIVE_SECONDS           60U
#define MQTT_CLEAN_SESSION               1U
#define MQTT_QOS                         1U
#define MQTT_PUBLISH_TIMEOUT_SECONDS     60U

/* Application topics and first automatic test message. */
#define MQTT_TELEMETRY_TOPIC             "pic32/irrigation/telemetry"
#define MQTT_COMMAND_TOPIC               "pic32/irrigation/command"
#define MQTT_ACK_TOPIC                   "pic32/irrigation/ack"
#define MQTT_AUTOMATIC_TEST_PUBLISH      0U
#define MQTT_TEST_PAYLOAD                "{\"device\":\"pic32-irrigation-001\",\"sensor\":\"potentiometer\"}"
#define MQTT_PING_COMMAND                "PING"
#define MQTT_PONG_RESPONSE               "PONG"

/* Buffers. */
#define MQTT_MAX_TOPIC_LENGTH            128U
#define MQTT_MAX_PAYLOAD_LENGTH          256U
#define MQTT_COMMAND_BUFFER_SIZE         512U

/* Non-blocking state-machine timing. */
#define MQTT_CLEANUP_TIMEOUT_MS          12000U
#define MQTT_COMMAND_TIMEOUT_MS          15000U
#define MQTT_TLS_COMMAND_TIMEOUT_MS      30000U
#define MQTT_START_TIMEOUT_MS            30000U
#define MQTT_CONNECT_TIMEOUT_MS          90000U
#define MQTT_PUBLISH_TIMEOUT_MS          70000U
#define MQTT_RECONNECT_DELAY_MS          30000U
#define MQTT_RETRY_LIMIT                 5U
#define MQTT_LONG_BACKOFF_MS             90000U

#endif /* MQTT_CONFIG_H */
