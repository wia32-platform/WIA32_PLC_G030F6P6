/* ==================================================================================
 *  STM32G0 port (STM32G030F6P6): Flash storage for the VM program image.
 *  Implements the VM/port/port_flash.h contract.
 *
 *  G0 Flash: 2 KB pages, programmed in 64-bit double words.
 *  The image resides in the last 12 KB (0x08005000..0x08007FFF); the linker script limits
 *  the firmware to 20 KB (0x5000) to prevent overlap (see vm_port_cfg.h).
 * ================================================================================== */

#include <string.h>
#include "stm32g0xx.h"
#include "vm_port.h"
#include "flash_img.h"

#define FLASH_KEY1              0x45670123U
#define FLASH_KEY2              0xCDEF89ABU

/* Flash size in KB (G0 factory register) and Flash base address */

#define FLASH_SIZE_KB()         (*(volatile const uint16_t *)0x1FFF75E0U)
#define FLASH_BASE_ADDR         0x08000000U

/* All Flash error flags on STM32G0 */
#define FLASH_ERRORS            (FLASH_SR_OPERR | FLASH_SR_PROGERR | FLASH_SR_WRPERR | \
                                 FLASH_SR_PGAERR | FLASH_SR_SIZERR | FLASH_SR_PGSERR | \
                                 FLASH_SR_MISERR | FLASH_SR_FASTERR)

/* Diagnostics: g_flash_stage / g_flash_addr / g_last_sr (defined in the kernel, descriptions are in FLASH_IMG.h).
 * Here g_last_sr = FLASH->SR at the time of error, 0xDEAD0000 = BSY1 timeout. */

uint8_t FLASH_IMG_AreaPresent(void)
{
    const uint32_t need = (FLASH_IMG_START_ADDRESS - FLASH_BASE_ADDR) + FLASH_IMG_MAX_SIZE;
    return ((uint32_t)FLASH_SIZE_KB() * 1024U >= need) ? 1U : 0U;
}

static void FLASH_IMG_ClearErrorFlags(void)
{
    FLASH->SR = FLASH_SR_EOP | FLASH_ERRORS;
}

static uint8_t FLASH_IMG_WaitForLastOperation(void)
{
    uint32_t timeout = 0xFFFFFFU;
    while ((FLASH->SR & FLASH_SR_BSY1) && --timeout);
    if (timeout == 0) {
        g_last_sr = 0xDEAD0000U;
        return 1;
    }

    g_last_sr = FLASH->SR;

    if (FLASH->SR & FLASH_ERRORS) {
        FLASH->SR = FLASH_ERRORS | FLASH_SR_EOP;
        return 1;
    }

    if (FLASH->SR & FLASH_SR_EOP) {
        FLASH->SR = FLASH_SR_EOP;
    }
    return 0;
}

void FLASH_IMG_Unlock(void)
{
    if (FLASH->CR & FLASH_CR_LOCK) {
        FLASH->KEYR = FLASH_KEY1;
        FLASH->KEYR = FLASH_KEY2;
    }
}

void FLASH_IMG_Lock(void)
{
    FLASH->CR |= FLASH_CR_LOCK;
}

uint8_t FLASH_IMG_EraseSector(void)
{
    FLASH_IMG_ClearErrorFlags();
    if (FLASH_IMG_WaitForLastOperation() != 0) return 1;

/* STM32G030F6: page size = 2048 bytes (0x800), 16 pages total (0..15) */

    uint32_t start_page = (FLASH_IMG_START_ADDRESS - 0x08000000U) / FLASH_PAGE_SIZE_BYTES;

    for (uint32_t p = 0; p < FLASH_IMG_PAGE_COUNT; p++) {
        uint32_t page_idx = start_page + p;

        uint32_t cr = FLASH->CR;
        cr &= ~(FLASH_CR_PNB_Msk | FLASH_CR_PG);
        cr |= FLASH_CR_PER | (page_idx << FLASH_CR_PNB_Pos);
        FLASH->CR = cr;
        FLASH->CR |= FLASH_CR_STRT;

        if (FLASH_IMG_WaitForLastOperation() != 0) {
            g_flash_stage = 2;
            g_flash_addr = FLASH_IMG_START_ADDRESS + p * FLASH_PAGE_SIZE_BYTES;
            FLASH->CR &= ~(FLASH_CR_PER | FLASH_CR_PNB_Msk);
            return 1;
        }
        FLASH->CR &= ~(FLASH_CR_PER | FLASH_CR_PNB_Msk);
    }
    return 0;
}

/* Program double words (64-bit). addr is 8-byte aligned; tail is padded with 0xFF. */

uint8_t FLASH_IMG_ProgramDoubleWords(uint32_t addr, const uint8_t* src,uint32_t size, uint8_t zeros)
{
    FLASH->CR &= ~FLASH_CR_PG;
    FLASH_IMG_ClearErrorFlags();

    for (uint32_t i = 0; i < size; i += 8U) {
        uint32_t w0;
        uint32_t w1;

        if (zeros) {
            w0 = 0x00000000U;
            w1 = 0x00000000U;
        } else {
            uint8_t buf[8] = {0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU};
            uint32_t chunk = (size - i >= 8U) ? 8U : (size - i);
            memcpy(buf, &src[i], chunk);

            w0 = (uint32_t)buf[0] | ((uint32_t)buf[1] << 8) |
                 ((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 24);
            w1 = (uint32_t)buf[4] | ((uint32_t)buf[5] << 8) |
                 ((uint32_t)buf[6] << 16) | ((uint32_t)buf[7] << 24);
        }

        if (FLASH_IMG_WaitForLastOperation() != 0) {
            g_flash_stage = 3;
            g_flash_addr = addr + i;
            FLASH->CR &= ~FLASH_CR_PG;
            return 1;
        }

        FLASH->CR |= FLASH_CR_PG;

/* On STM32G0, 64-bit programming is performed as two consecutive 32-bit words */

        *(volatile uint32_t*)(addr + i)      = w0;
        *(volatile uint32_t*)(addr + i + 4U) = w1;
        __DSB();

        if (FLASH_IMG_WaitForLastOperation() != 0) {
            g_flash_stage = 3;
            g_flash_addr = addr + i;
            FLASH->CR &= ~FLASH_CR_PG;
            return 1;
        }
        FLASH->CR &= ~FLASH_CR_PG;
    }
    return 0;
}
