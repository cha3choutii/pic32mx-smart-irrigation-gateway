#include "definitions.h"
#include "potentiometer.h"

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

static void ValuesUpdate(uint16_t rawValue)
{
    uint32_t percent =
        ((uint32_t)rawValue * 100U +
         (POTENTIOMETER_ADC_MAX_VALUE / 2U)) /
        POTENTIOMETER_ADC_MAX_VALUE;

#if (POTENTIOMETER_INVERT_PERCENT != 0U)
    percent = 100U - percent;
#endif

    potentiometerData.rawValue = rawValue;
    potentiometerData.voltageMv = (uint16_t)(
        ((uint32_t)rawValue * POTENTIOMETER_REFERENCE_MV +
         (POTENTIOMETER_ADC_MAX_VALUE / 2U)) /
        POTENTIOMETER_ADC_MAX_VALUE);
    potentiometerData.percent = (uint8_t)percent;
    potentiometerData.valid = true;
}

void POTENTIOMETER_Initialize(void)
{
    (void)memset(&potentiometerData, 0, sizeof(potentiometerData));

    /* Select A1 on the SIM32-IoT4 CD4052 analog multiplexer. */
    MUXA_Clear();
    MUXB_Clear();
    MUXA_OutputEnable();
    MUXB_OutputEnable();

    /* RB7 is AN7: input pin with the digital input buffer disabled. */
    TRISBSET = (1U << 7);
    AD1PCFGCLR = (1U << 7);
    ADC_InputSelect(ADC_MUX_A,
                    ADC_INPUT_POSITIVE_AN7,
                    ADC_INPUT_NEGATIVE_VREFL);

    potentiometerData.lastSampleTicks = CORETIMER_CounterGet();
    StateSet(POTENTIOMETER_STATE_WAIT_SAMPLE);

    UART_GSM_Log(
        "\r\n[SENSOR] Soil 1 initialized: A1 -> AN7/RB7, 250 ms sampling.\r\n");
}

void POTENTIOMETER_Tasks(void)
{
    switch (potentiometerData.state)
    {
        case POTENTIOMETER_STATE_WAIT_SAMPLE:
            if (!potentiometerData.valid ||
                DelayExpired(potentiometerData.lastSampleTicks,
                             POTENTIOMETER_SAMPLE_PERIOD_MS))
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
                             POTENTIOMETER_ACQUISITION_MS))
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

                ValuesUpdate(rawValue);
                potentiometerData.lastSampleTicks = CORETIMER_CounterGet();
                StateSet(POTENTIOMETER_STATE_WAIT_SAMPLE);
            }
            break;

        default:
            StateSet(POTENTIOMETER_STATE_WAIT_SAMPLE);
            break;
    }
}

bool POTENTIOMETER_IsValid(void)
{
    return potentiometerData.valid;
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
