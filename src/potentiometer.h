#ifndef POTENTIOMETER_H
#define POTENTIOMETER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Real sensor available in the prototype.
 *
 * Signal path:
 *   A1 -> CD4052 (MUXA=0, MUXB=0) -> ANA_TENSION -> AN7/RB7
 *
 * The potentiometer is treated as soil-moisture sensor 1. By default,
 * 0 V means 0% and 3.3 V means 100%. Set INVERT_PERCENT to 1 if the
 * physical soil probe later produces the opposite voltage direction.
 */
#define POTENTIOMETER_ADC_MAX_VALUE       1023U
#define POTENTIOMETER_REFERENCE_MV        3300U
#define POTENTIOMETER_SAMPLE_PERIOD_MS    250U
#define POTENTIOMETER_ACQUISITION_MS      1U
#define POTENTIOMETER_INVERT_PERCENT      0U

typedef enum
{
    POTENTIOMETER_STATE_WAIT_SAMPLE = 0,
    POTENTIOMETER_STATE_SAMPLING,
    POTENTIOMETER_STATE_WAIT_RESULT
} POTENTIOMETER_STATES;

typedef struct
{
    POTENTIOMETER_STATES state;
    uint32_t stateStartTicks;
    uint32_t lastSampleTicks;
    uint16_t rawValue;
    uint16_t voltageMv;
    uint8_t percent;
    bool valid;
} POTENTIOMETER_DATA;

void POTENTIOMETER_Initialize(void);
void POTENTIOMETER_Tasks(void);

bool POTENTIOMETER_IsValid(void);
uint16_t POTENTIOMETER_RawValueGet(void);
uint16_t POTENTIOMETER_VoltageMvGet(void);
uint8_t POTENTIOMETER_PercentGet(void);

#ifdef __cplusplus
}
#endif

#endif /* POTENTIOMETER_H */
