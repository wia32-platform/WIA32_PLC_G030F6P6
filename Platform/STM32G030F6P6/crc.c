/* STM32G0 port: CRC-16/MODBUS in the hardware CRC unit.
 *
 * CRC-16/MODBUS: polynomial 0x8005, initial value 0xFFFF, input and output bits reflected, no final XOR.
 * The CRC unit is set up for exactly that once (HW_CRC_Init): 16-bit polynomial, bit reversal of every
 * input byte, bit reversal of the result. The data goes in as bytes, so the order is the order in memory.
 * Check value: the CRC of "123456789" is 0x4B37 (define WIA_CRC_SELFTEST to have HW_CRC_Init() verify it).
 *
 * The unit has one state, so it is not reentrant: HW_CRC16_Modbus() must not be called from an interrupt
 * handler or from two contexts at once. In this firmware every caller (Modbus slave and master, the
 * connection protocol, the flash image check) runs in the VM context; the interrupts only collect bytes.
 *
 * The portable software version (a table) is in VM/src/CRC.c; it is compiled out here (PORT_HAS_HW_CRC). */

#include "stm32g0xx.h"
#include "vm_port.h"

#define CRC_CFG   (CRC_CR_POLYSIZE_0 | CRC_CR_REV_IN_0 | CRC_CR_REV_OUT)   /* 16-bit poly, reverse by byte, reverse out */

void HW_CRC_Init(void)
{
    RCC->AHBENR |= RCC_AHBENR_CRCEN;
    (void)RCC->AHBENR;                       /* the clock is on before the first access */

    CRC->CR   = CRC_CFG;                     /* the polynomial size first, then the polynomial and the start value */
    CRC->POL  = 0x8005U;
    CRC->INIT = 0xFFFFU;

#ifdef WIA_CRC_SELFTEST
    {
        extern uint16_t HW_CRC16_Modbus(const uint8_t *, uint32_t);
        extern void Error_Handler(void);
        if (HW_CRC16_Modbus((const uint8_t *)"123456789", 9U) != 0x4B37U) Error_Handler();
    }
#endif
}

uint16_t HW_CRC16_Modbus(const uint8_t *pBuffer, uint32_t BufferLength)
{
    volatile uint8_t *const dr = (volatile uint8_t *)&CRC->DR;     /* a byte write feeds one byte */

    CRC->CR = CRC_CFG | CRC_CR_RESET;                              /* DR = INIT (0xFFFF) */
    while (BufferLength--) {
        *dr = *pBuffer++;
    }
    return (uint16_t)CRC->DR;
}
