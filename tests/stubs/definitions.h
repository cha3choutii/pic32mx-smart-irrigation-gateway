#ifndef TEST_DEFINITIONS_H
#define TEST_DEFINITIONS_H

#include <stdbool.h>
#include <stdint.h>

typedef uint32_t GPIO_PIN;
typedef uint32_t ADC_MUX;
typedef uint32_t ADC_INPUT_POSITIVE;
typedef uint32_t ADC_INPUT_NEGATIVE;
typedef uint32_t ADC_RESULT_BUFFER;

#define GPIO_PIN_RD2                    50U
#define GPIO_PIN_RD3                    51U
#define GPIO_PIN_RD4                    52U
#define GPIO_PIN_RD5                    53U
#define ADC_MUX_A                       0U
#define ADC_INPUT_POSITIVE_AN7          7U
#define ADC_INPUT_NEGATIVE_VREFL        0U
#define ADC_RESULT_BUFFER_0             0U

extern uint32_t TRISBSET;
extern uint32_t AD1PCFGCLR;

uint32_t CORETIMER_CounterGet(void);
uint32_t CORETIMER_FrequencyGet(void);
void UART_GSM_Log(const char *text);
void GPIO_PinSet(GPIO_PIN pin);
void GPIO_PinClear(GPIO_PIN pin);
void GPIO_PinOutputEnable(GPIO_PIN pin);
void MUXA_Clear(void);
void MUXB_Clear(void);
void MUXA_OutputEnable(void);
void MUXB_OutputEnable(void);
void ADC_InputSelect(ADC_MUX mux,
                     ADC_INPUT_POSITIVE positive,
                     ADC_INPUT_NEGATIVE negative);
void ADC_SamplingStart(void);
void ADC_ConversionStart(void);
bool ADC_ResultIsReady(void);
uint32_t ADC_ResultGet(ADC_RESULT_BUFFER buffer);

#endif
