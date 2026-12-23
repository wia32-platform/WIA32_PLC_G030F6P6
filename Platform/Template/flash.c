/* PORT TEMPLATE: Flash. Contract and a description of each function - VM/port/port_flash.h.
 * The stubs return "no Flash / error": the VM will start, but a program cannot be loaded. */
#include "vm_port.h"

uint8_t FLASH_IMG_AreaPresent(void)
{
    return 0U;                  /* TODO: 1 if the image area physically exists on the chip */
}

void FLASH_IMG_Unlock(void)
{
    /* TODO: remove the Flash controller write/erase protection */
}

void FLASH_IMG_Lock(void)
{
    /* TODO: restore the protection */
}

uint8_t FLASH_IMG_EraseSector(void)
{
    /* TODO: erase FLASH_IMG_PAGE_COUNT pages starting at FLASH_IMG_START_ADDRESS; 0 - success */
    return 1U;
}

uint8_t FLASH_IMG_ProgramDoubleWords(uint32_t addr, const uint8_t *src, uint32_t size, uint8_t zeros)
{
    (void)addr; (void)src; (void)size; (void)zeros;
    /* TODO: write size bytes (addr is a multiple of 8; pad a tail < 8 bytes with 0xFF; zeros != 0 - write zeros); 0 - success */
    return 1U;
}
