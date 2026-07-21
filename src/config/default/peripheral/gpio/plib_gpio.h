/*******************************************************************************
  GPIO PLIB

  Company:
    Microchip Technology Inc.

  File Name:
    plib_gpio.h

  Summary:
    GPIO PLIB Header File

  Description:
    This library provides an interface to control and interact with Parallel
    Input/Output controller (GPIO) module.

*******************************************************************************/

/*******************************************************************************
* Copyright (C) 2019 Microchip Technology Inc. and its subsidiaries.
*
* Subject to your compliance with these terms, you may use Microchip software
* and any derivatives exclusively with Microchip products. It is your
* responsibility to comply with third party license terms applicable to your
* use of third party software (including open source software) that may
* accompany Microchip software.
*
* THIS SOFTWARE IS SUPPLIED BY MICROCHIP "AS IS". NO WARRANTIES, WHETHER
* EXPRESS, IMPLIED OR STATUTORY, APPLY TO THIS SOFTWARE, INCLUDING ANY IMPLIED
* WARRANTIES OF NON-INFRINGEMENT, MERCHANTABILITY, AND FITNESS FOR A
* PARTICULAR PURPOSE.
*
* IN NO EVENT WILL MICROCHIP BE LIABLE FOR ANY INDIRECT, SPECIAL, PUNITIVE,
* INCIDENTAL OR CONSEQUENTIAL LOSS, DAMAGE, COST OR EXPENSE OF ANY KIND
* WHATSOEVER RELATED TO THE SOFTWARE, HOWEVER CAUSED, EVEN IF MICROCHIP HAS
* BEEN ADVISED OF THE POSSIBILITY OR THE DAMAGES ARE FORESEEABLE. TO THE
* FULLEST EXTENT ALLOWED BY LAW, MICROCHIP'S TOTAL LIABILITY ON ALL CLAIMS IN
* ANY WAY RELATED TO THIS SOFTWARE WILL NOT EXCEED THE AMOUNT OF FEES, IF ANY,
* THAT YOU HAVE PAID DIRECTLY TO MICROCHIP FOR THIS SOFTWARE.
*******************************************************************************/

#ifndef PLIB_GPIO_H
#define PLIB_GPIO_H

#include <device.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// DOM-IGNORE-BEGIN
#ifdef __cplusplus  // Provide C++ Compatibility

    extern "C" {

#endif
// DOM-IGNORE-END

// *****************************************************************************
// *****************************************************************************
// Section: Data types and constants
// *****************************************************************************
// *****************************************************************************


/*** Macros for ENABLE_ALI_GSM pin ***/
#define ENABLE_ALI_GSM_Set()               (LATESET = (1<<5))
#define ENABLE_ALI_GSM_Clear()             (LATECLR = (1<<5))
#define ENABLE_ALI_GSM_Toggle()            (LATEINV= (1<<5))
#define ENABLE_ALI_GSM_OutputEnable()      (TRISECLR = (1<<5))
#define ENABLE_ALI_GSM_InputEnable()       (TRISESET = (1<<5))
#define ENABLE_ALI_GSM_Get()               ((PORTE >> 5) & 0x1)
#define ENABLE_ALI_GSM_GetLatch()          ((LATE >> 5) & 0x1)
#define ENABLE_ALI_GSM_PIN                  GPIO_PIN_RE5

/*** Macros for TX_PIC_RX_TERMINAL pin ***/
#define TX_PIC_RX_TERMINAL_Get()               ((PORTG >> 6) & 0x1)
#define TX_PIC_RX_TERMINAL_GetLatch()          ((LATG >> 6) & 0x1)
#define TX_PIC_RX_TERMINAL_PIN                  GPIO_PIN_RG6

/*** Macros for RX_PIC_TX_TERMINAL pin ***/
#define RX_PIC_TX_TERMINAL_Get()               ((PORTG >> 9) & 0x1)
#define RX_PIC_TX_TERMINAL_GetLatch()          ((LATG >> 9) & 0x1)
#define RX_PIC_TX_TERMINAL_PIN                  GPIO_PIN_RG9

/*** Macros for enable_5v pin ***/
#define enable_5v_Set()               (LATBSET = (1<<4))
#define enable_5v_Clear()             (LATBCLR = (1<<4))
#define enable_5v_Toggle()            (LATBINV= (1<<4))
#define enable_5v_OutputEnable()      (TRISBCLR = (1<<4))
#define enable_5v_InputEnable()       (TRISBSET = (1<<4))
#define enable_5v_Get()               ((PORTB >> 4) & 0x1)
#define enable_5v_GetLatch()          ((LATB >> 4) & 0x1)
#define enable_5v_PIN                  GPIO_PIN_RB4

/*** Macros for PIC_CTS pin ***/
#define PIC_CTS_Get()               ((PORTD >> 14) & 0x1)
#define PIC_CTS_GetLatch()          ((LATD >> 14) & 0x1)
#define PIC_CTS_PIN                  GPIO_PIN_RD14

/*** Macros for PIC_RTS pin ***/
#define PIC_RTS_Get()               ((PORTD >> 15) & 0x1)
#define PIC_RTS_GetLatch()          ((LATD >> 15) & 0x1)
#define PIC_RTS_PIN                  GPIO_PIN_RD15

/*** Macros for UART_RX_PICTOGSM pin ***/
#define UART_RX_PICTOGSM_Get()               ((PORTF >> 2) & 0x1)
#define UART_RX_PICTOGSM_GetLatch()          ((LATF >> 2) & 0x1)
#define UART_RX_PICTOGSM_PIN                  GPIO_PIN_RF2

/*** Macros for UART_TX_PICTOGSM pin ***/
#define UART_TX_PICTOGSM_Get()               ((PORTF >> 8) & 0x1)
#define UART_TX_PICTOGSM_GetLatch()          ((LATF >> 8) & 0x1)
#define UART_TX_PICTOGSM_PIN                  GPIO_PIN_RF8

/*** Macros for GPIO_RD2 pin ***/
#define GPIO_RD2_Set()               (LATDSET = (1<<2))
#define GPIO_RD2_Clear()             (LATDCLR = (1<<2))
#define GPIO_RD2_Toggle()            (LATDINV= (1<<2))
#define GPIO_RD2_OutputEnable()      (TRISDCLR = (1<<2))
#define GPIO_RD2_InputEnable()       (TRISDSET = (1<<2))
#define GPIO_RD2_Get()               ((PORTD >> 2) & 0x1)
#define GPIO_RD2_GetLatch()          ((LATD >> 2) & 0x1)
#define GPIO_RD2_PIN                  GPIO_PIN_RD2

/*** Macros for GPIO_RD3 pin ***/
#define GPIO_RD3_Set()               (LATDSET = (1<<3))
#define GPIO_RD3_Clear()             (LATDCLR = (1<<3))
#define GPIO_RD3_Toggle()            (LATDINV= (1<<3))
#define GPIO_RD3_OutputEnable()      (TRISDCLR = (1<<3))
#define GPIO_RD3_InputEnable()       (TRISDSET = (1<<3))
#define GPIO_RD3_Get()               ((PORTD >> 3) & 0x1)
#define GPIO_RD3_GetLatch()          ((LATD >> 3) & 0x1)
#define GPIO_RD3_PIN                  GPIO_PIN_RD3

/*** Macros for GPIO_RD4 pin ***/
#define GPIO_RD4_Set()               (LATDSET = (1<<4))
#define GPIO_RD4_Clear()             (LATDCLR = (1<<4))
#define GPIO_RD4_Toggle()            (LATDINV= (1<<4))
#define GPIO_RD4_OutputEnable()      (TRISDCLR = (1<<4))
#define GPIO_RD4_InputEnable()       (TRISDSET = (1<<4))
#define GPIO_RD4_Get()               ((PORTD >> 4) & 0x1)
#define GPIO_RD4_GetLatch()          ((LATD >> 4) & 0x1)
#define GPIO_RD4_PIN                  GPIO_PIN_RD4

/*** Macros for GPIO_RD5 pin ***/
#define GPIO_RD5_Set()               (LATDSET = (1<<5))
#define GPIO_RD5_Clear()             (LATDCLR = (1<<5))
#define GPIO_RD5_Toggle()            (LATDINV= (1<<5))
#define GPIO_RD5_OutputEnable()      (TRISDCLR = (1<<5))
#define GPIO_RD5_InputEnable()       (TRISDSET = (1<<5))
#define GPIO_RD5_Get()               ((PORTD >> 5) & 0x1)
#define GPIO_RD5_GetLatch()          ((LATD >> 5) & 0x1)
#define GPIO_RD5_PIN                  GPIO_PIN_RD5

/*** Macros for ring_Indicator pin ***/
#define ring_Indicator_Set()               (LATDSET = (1<<6))
#define ring_Indicator_Clear()             (LATDCLR = (1<<6))
#define ring_Indicator_Toggle()            (LATDINV= (1<<6))
#define ring_Indicator_OutputEnable()      (TRISDCLR = (1<<6))
#define ring_Indicator_InputEnable()       (TRISDSET = (1<<6))
#define ring_Indicator_Get()               ((PORTD >> 6) & 0x1)
#define ring_Indicator_GetLatch()          ((LATD >> 6) & 0x1)
#define ring_Indicator_PIN                  GPIO_PIN_RD6

/*** Macros for RED_LED pin ***/
#define RED_LED_Set()               (LATFSET = (1<<0))
#define RED_LED_Clear()             (LATFCLR = (1<<0))
#define RED_LED_Toggle()            (LATFINV= (1<<0))
#define RED_LED_OutputEnable()      (TRISFCLR = (1<<0))
#define RED_LED_InputEnable()       (TRISFSET = (1<<0))
#define RED_LED_Get()               ((PORTF >> 0) & 0x1)
#define RED_LED_GetLatch()          ((LATF >> 0) & 0x1)
#define RED_LED_PIN                  GPIO_PIN_RF0

/*** Macros for GREEN_LED pin ***/
#define GREEN_LED_Set()               (LATFSET = (1<<1))
#define GREEN_LED_Clear()             (LATFCLR = (1<<1))
#define GREEN_LED_Toggle()            (LATFINV= (1<<1))
#define GREEN_LED_OutputEnable()      (TRISFCLR = (1<<1))
#define GREEN_LED_InputEnable()       (TRISFSET = (1<<1))
#define GREEN_LED_Get()               ((PORTF >> 1) & 0x1)
#define GREEN_LED_GetLatch()          ((LATF >> 1) & 0x1)
#define GREEN_LED_PIN                  GPIO_PIN_RF1

/*** Macros for MUXA pin ***/
#define MUXA_Set()               (LATGSET = (1<<12))
#define MUXA_Clear()             (LATGCLR = (1<<12))
#define MUXA_Toggle()            (LATGINV= (1<<12))
#define MUXA_OutputEnable()      (TRISGCLR = (1<<12))
#define MUXA_InputEnable()       (TRISGSET = (1<<12))
#define MUXA_Get()               ((PORTG >> 12) & 0x1)
#define MUXA_GetLatch()          ((LATG >> 12) & 0x1)
#define MUXA_PIN                  GPIO_PIN_RG12

/*** Macros for MUXB pin ***/
#define MUXB_Set()               (LATGSET = (1<<13))
#define MUXB_Clear()             (LATGCLR = (1<<13))
#define MUXB_Toggle()            (LATGINV= (1<<13))
#define MUXB_OutputEnable()      (TRISGCLR = (1<<13))
#define MUXB_InputEnable()       (TRISGSET = (1<<13))
#define MUXB_Get()               ((PORTG >> 13) & 0x1)
#define MUXB_GetLatch()          ((LATG >> 13) & 0x1)
#define MUXB_PIN                  GPIO_PIN_RG13

/*** Macros for gsmRESET pin ***/
#define gsmRESET_Set()               (LATESET = (1<<2))
#define gsmRESET_Clear()             (LATECLR = (1<<2))
#define gsmRESET_Toggle()            (LATEINV= (1<<2))
#define gsmRESET_OutputEnable()      (TRISECLR = (1<<2))
#define gsmRESET_InputEnable()       (TRISESET = (1<<2))
#define gsmRESET_Get()               ((PORTE >> 2) & 0x1)
#define gsmRESET_GetLatch()          ((LATE >> 2) & 0x1)
#define gsmRESET_PIN                  GPIO_PIN_RE2

/*** Macros for gsmButton pin ***/
#define gsmButton_Set()               (LATESET = (1<<3))
#define gsmButton_Clear()             (LATECLR = (1<<3))
#define gsmButton_Toggle()            (LATEINV= (1<<3))
#define gsmButton_OutputEnable()      (TRISECLR = (1<<3))
#define gsmButton_InputEnable()       (TRISESET = (1<<3))
#define gsmButton_Get()               ((PORTE >> 3) & 0x1)
#define gsmButton_GetLatch()          ((LATE >> 3) & 0x1)
#define gsmButton_PIN                  GPIO_PIN_RE3

/*** Macros for gsm_STATE pin ***/
#define gsm_STATE_Set()               (LATESET = (1<<4))
#define gsm_STATE_Clear()             (LATECLR = (1<<4))
#define gsm_STATE_Toggle()            (LATEINV= (1<<4))
#define gsm_STATE_OutputEnable()      (TRISECLR = (1<<4))
#define gsm_STATE_InputEnable()       (TRISESET = (1<<4))
#define gsm_STATE_Get()               ((PORTE >> 4) & 0x1)
#define gsm_STATE_GetLatch()          ((LATE >> 4) & 0x1)
#define gsm_STATE_PIN                  GPIO_PIN_RE4


// *****************************************************************************
/* GPIO Port

  Summary:
    Identifies the available GPIO Ports.

  Description:
    This enumeration identifies the available GPIO Ports.

  Remarks:
    The caller should not rely on the specific numbers assigned to any of
    these values as they may change from one processor to the next.

    Not all ports are available on all devices.  Refer to the specific
    device data sheet to determine which ports are supported.
*/


#define    GPIO_PORT_A   (0)
#define    GPIO_PORT_B   (1)
#define    GPIO_PORT_C   (2)
#define    GPIO_PORT_D   (3)
#define    GPIO_PORT_E   (4)
#define    GPIO_PORT_F   (5)
#define    GPIO_PORT_G   (6)
typedef uint32_t GPIO_PORT;

// *****************************************************************************
/* GPIO Port Pins

  Summary:
    Identifies the available GPIO port pins.

  Description:
    This enumeration identifies the available GPIO port pins.

  Remarks:
    The caller should not rely on the specific numbers assigned to any of
    these values as they may change from one processor to the next.

    Not all pins are available on all devices.  Refer to the specific
    device data sheet to determine which pins are supported.
*/
#define    GPIO_PIN_RA0   (0)
#define    GPIO_PIN_RA1   (1)
#define    GPIO_PIN_RA2   (2)
#define    GPIO_PIN_RA3   (3)
#define    GPIO_PIN_RA4   (4)
#define    GPIO_PIN_RA5   (5)
#define    GPIO_PIN_RA6   (6)
#define    GPIO_PIN_RA7   (7)
#define    GPIO_PIN_RA9   (9)
#define    GPIO_PIN_RA10   (10)
#define    GPIO_PIN_RA14   (14)
#define    GPIO_PIN_RA15   (15)
#define    GPIO_PIN_RB0   (16)
#define    GPIO_PIN_RB1   (17)
#define    GPIO_PIN_RB2   (18)
#define    GPIO_PIN_RB3   (19)
#define    GPIO_PIN_RB4   (20)
#define    GPIO_PIN_RB5   (21)
#define    GPIO_PIN_RB6   (22)
#define    GPIO_PIN_RB7   (23)
#define    GPIO_PIN_RB8   (24)
#define    GPIO_PIN_RB9   (25)
#define    GPIO_PIN_RB10   (26)
#define    GPIO_PIN_RB11   (27)
#define    GPIO_PIN_RB12   (28)
#define    GPIO_PIN_RB13   (29)
#define    GPIO_PIN_RB14   (30)
#define    GPIO_PIN_RB15   (31)
#define    GPIO_PIN_RC1   (33)
#define    GPIO_PIN_RC2   (34)
#define    GPIO_PIN_RC3   (35)
#define    GPIO_PIN_RC4   (36)
#define    GPIO_PIN_RC12   (44)
#define    GPIO_PIN_RC13   (45)
#define    GPIO_PIN_RC14   (46)
#define    GPIO_PIN_RC15   (47)
#define    GPIO_PIN_RD0   (48)
#define    GPIO_PIN_RD1   (49)
#define    GPIO_PIN_RD2   (50)
#define    GPIO_PIN_RD3   (51)
#define    GPIO_PIN_RD4   (52)
#define    GPIO_PIN_RD5   (53)
#define    GPIO_PIN_RD6   (54)
#define    GPIO_PIN_RD7   (55)
#define    GPIO_PIN_RD8   (56)
#define    GPIO_PIN_RD9   (57)
#define    GPIO_PIN_RD10   (58)
#define    GPIO_PIN_RD11   (59)
#define    GPIO_PIN_RD12   (60)
#define    GPIO_PIN_RD13   (61)
#define    GPIO_PIN_RD14   (62)
#define    GPIO_PIN_RD15   (63)
#define    GPIO_PIN_RE0   (64)
#define    GPIO_PIN_RE1   (65)
#define    GPIO_PIN_RE2   (66)
#define    GPIO_PIN_RE3   (67)
#define    GPIO_PIN_RE4   (68)
#define    GPIO_PIN_RE5   (69)
#define    GPIO_PIN_RE6   (70)
#define    GPIO_PIN_RE7   (71)
#define    GPIO_PIN_RE8   (72)
#define    GPIO_PIN_RE9   (73)
#define    GPIO_PIN_RF0   (80)
#define    GPIO_PIN_RF1   (81)
#define    GPIO_PIN_RF2   (82)
#define    GPIO_PIN_RF3   (83)
#define    GPIO_PIN_RF4   (84)
#define    GPIO_PIN_RF5   (85)
#define    GPIO_PIN_RF8   (88)
#define    GPIO_PIN_RF12   (92)
#define    GPIO_PIN_RF13   (93)
#define    GPIO_PIN_RG0   (96)
#define    GPIO_PIN_RG1   (97)
#define    GPIO_PIN_RG2   (98)
#define    GPIO_PIN_RG3   (99)
#define    GPIO_PIN_RG6   (102)
#define    GPIO_PIN_RG7   (103)
#define    GPIO_PIN_RG8   (104)
#define    GPIO_PIN_RG9   (105)
#define    GPIO_PIN_RG12   (108)
#define    GPIO_PIN_RG13   (109)
#define    GPIO_PIN_RG14   (110)
#define    GPIO_PIN_RG15   (111)

    /* This element should not be used in any of the GPIO APIs.
       It will be used by other modules or application to denote that none of the GPIO Pin is used */
#define    GPIO_PIN_NONE     (-1)

typedef uint32_t GPIO_PIN;

typedef enum
{
  CN0_PIN = 1 << 0,
  CN1_PIN = 1 << 1,
  CN2_PIN = 1 << 2,
  CN3_PIN = 1 << 3,
  CN4_PIN = 1 << 4,
  CN5_PIN = 1 << 5,
  CN6_PIN = 1 << 6,
  CN7_PIN = 1 << 7,
  CN8_PIN = 1 << 8,
  CN9_PIN = 1 << 9,
  CN10_PIN = 1 << 10,
  CN11_PIN = 1 << 11,
  CN12_PIN = 1 << 12,
  CN13_PIN = 1 << 13,
  CN14_PIN = 1 << 14,
  CN15_PIN = 1 << 15,
  CN16_PIN = 1 << 16,
  CN17_PIN = 1 << 17,
  CN18_PIN = 1 << 18,
  CN19_PIN = 1 << 19,
  CN20_PIN = 1 << 20,
  CN21_PIN = 1 << 21,
}CN_PIN;


void GPIO_Initialize(void);

// *****************************************************************************
// *****************************************************************************
// Section: GPIO Functions which operates on multiple pins of a port
// *****************************************************************************
// *****************************************************************************

uint32_t GPIO_PortRead(GPIO_PORT port);

void GPIO_PortWrite(GPIO_PORT port, uint32_t mask, uint32_t value);

uint32_t GPIO_PortLatchRead ( GPIO_PORT port );

void GPIO_PortSet(GPIO_PORT port, uint32_t mask);

void GPIO_PortClear(GPIO_PORT port, uint32_t mask);

void GPIO_PortToggle(GPIO_PORT port, uint32_t mask);

void GPIO_PortInputEnable(GPIO_PORT port, uint32_t mask);

void GPIO_PortOutputEnable(GPIO_PORT port, uint32_t mask);

// *****************************************************************************
// *****************************************************************************
// Section: GPIO Functions which operates on one pin at a time
// *****************************************************************************
// *****************************************************************************

static inline void GPIO_PinWrite(GPIO_PIN pin, bool value)
{
    GPIO_PortWrite((GPIO_PORT)(pin>>4), (uint32_t)(0x1UL) << (pin & 0xFU), (uint32_t)(value) << (pin & 0xFU));
}

static inline bool GPIO_PinRead(GPIO_PIN pin)
{
    return (bool)(((GPIO_PortRead((GPIO_PORT)(pin>>4U))) >> (pin & 0xFU)) & 0x1U);
}

static inline bool GPIO_PinLatchRead(GPIO_PIN pin)
{
    return (bool)((GPIO_PortLatchRead((GPIO_PORT)(pin>>4U)) >> (pin & 0xFU)) & 0x1U);
}

static inline void GPIO_PinToggle(GPIO_PIN pin)
{
    GPIO_PortToggle((GPIO_PORT)(pin>>4U), 0x1UL << (pin & 0xFU));
}

static inline void GPIO_PinSet(GPIO_PIN pin)
{
    GPIO_PortSet((GPIO_PORT)(pin>>4U), 0x1UL << (pin & 0xFU));
}

static inline void GPIO_PinClear(GPIO_PIN pin)
{
    GPIO_PortClear((GPIO_PORT)(pin>>4U), 0x1UL << (pin & 0xFU));
}

static inline void GPIO_PinInputEnable(GPIO_PIN pin)
{
    GPIO_PortInputEnable((GPIO_PORT)(pin>>4U), 0x1UL << (pin & 0xFU));
}

static inline void GPIO_PinOutputEnable(GPIO_PIN pin)
{
    GPIO_PortOutputEnable((GPIO_PORT)(pin>>4U), 0x1UL << (pin & 0xFU));
}


// DOM-IGNORE-BEGIN
#ifdef __cplusplus  // Provide C++ Compatibility

    }

#endif
// DOM-IGNORE-END
#endif // PLIB_GPIO_H
