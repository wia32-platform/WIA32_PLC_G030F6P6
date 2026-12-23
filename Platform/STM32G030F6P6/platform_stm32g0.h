#ifndef PLATFORM_STM32G0_H
#define PLATFORM_STM32G0_H

/* Internal functions of the STM32G0 port: called by main() and the interrupt handlers
 * (Core/Src). The core does not know about them. The core contract is VM/port/port_*.h. */

#include <stdint.h>

void     MX_GPIO_Init(void);                      /* gpio.c: port clocks, IO_Init(), system LED PA4 */
uint8_t  HW_ButtonPressed(void);                   /* gpio.c: on-board button PA14 (firmware only, not a PLC input) */
void     STM32G0_UART_Init(uint32_t baud);        /* uart.c: USART2 8N1, receive interrupt */
void     Uart_RxIrq(void);                        /* uart.c: called from USART2_IRQHandler */
void     ADC_Init(void);                          /* adc.c: clocks, DMA, calibration, enable ADC1 */
uint16_t ADC_GetRaw(uint8_t ai);                  /* adc.c: last raw value (not used by the core) */
void     IO_WdgInit(void);                        /* WDT.c: start the IWDG if PLC_USE_IWDG = 1 */

#endif
