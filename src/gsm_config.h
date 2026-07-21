#ifndef GSM_CONFIG_H
#define GSM_CONFIG_H

/*
 * Stage A/B configuration for the SIMCom A7682E.
 *
 * The SIM used during the previous manual test registered on PLMN 60503,
 * which is Ooredoo Tunisia. Its Internet APN is internet.ooredoo.tn.
 * Change only GSM_APN if another SIM/operator is installed.
 */
#define GSM_APN                         "internet.ooredoo.tn"
#define GSM_PDP_CONTEXT_ID              1U

/* Leave empty when the SIM PIN lock is disabled. */
#define GSM_SIM_PIN                     ""

/* Hardware timing. PWRKEY is active-low. */
#define GSM_SUPPLY_OFF_TIME_MS          500U
#define GSM_SUPPLY_STABILIZE_TIME_MS    250U
#define GSM_PWRKEY_LOW_TIME_MS          1200U
#define GSM_MODEM_BOOT_TIME_MS          8000U

/* AT-command and recovery timing. */
#define GSM_SHORT_COMMAND_TIMEOUT_MS    2500U
#define GSM_LONG_COMMAND_TIMEOUT_MS     15000U
#define GSM_REGISTRATION_RETRY_MS       3000U
#define GSM_DATA_RETRY_MS               5000U
#define GSM_READY_MONITOR_PERIOD_MS     30000U
#define GSM_RESTART_SETTLE_TIME_MS       5000U
#define GSM_POWER_CYCLE_DELAY_MS        3000U
#define GSM_FATAL_BACKOFF_MS            60000U

/* Retry limits before a complete modem power cycle. */
#define GSM_AT_RETRY_LIMIT              10U
#define GSM_SIM_RETRY_LIMIT             30U
#define GSM_REGISTRATION_RETRY_LIMIT    60U
#define GSM_DATA_RETRY_LIMIT            12U
#define GSM_POWER_CYCLE_LIMIT           5U

#endif /* GSM_CONFIG_H */
