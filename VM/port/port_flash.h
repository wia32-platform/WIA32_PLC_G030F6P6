#ifndef PORT_FLASH_H
#define PORT_FLASH_H

#include <stdint.h>

/* ==================================================================================
 *  PORT CONTRACT: Flash memory for the VM program image
 *
 *  These functions are NOT implemented in the core - the port author writes them for
 *  their MCU (reference: Platform/STM32G030F6P6/flash.c, template: Platform/Template/flash.c).
 *
 *  The area parameters are set in the port's vm_port_cfg.h:
 *    FLASH_IMG_START_ADDRESS   start address of the image area in the CPU address space.
 *                           The area MUST be readable directly through a pointer
 *                           (memory-mapped): the core executes VM code and reads image
 *                           data straight from it, without calling port functions.
 *                           The address is aligned to a page boundary.
 *    FLASH_PAGE_SIZE_BYTES  erase page size, in bytes.
 *    FLASH_IMG_PAGE_COUNT   number of pages reserved for the image; area size =
 *                           FLASH_IMG_PAGE_COUNT * FLASH_PAGE_SIZE_BYTES. The last
 *                           32 bytes of the area are taken by the image header
 *                           (see flash_img.h).
 *
 *  The write unit for the core is 8 bytes (FLASH_IMG_PROG_UNIT): the core always writes
 *  at addresses that are multiples of 8 and pads the tail with 0xFF. If your Flash has
 *  a different granularity (2, 4, 16 bytes), split/pad the write inside
 *  FLASH_IMG_ProgramDoubleWords().
 *
 *  Call order from the core (always in pairs):
 *      FLASH_IMG_Unlock();  [FLASH_IMG_EraseSector();]  [FLASH_IMG_ProgramDoubleWords() ...];  FLASH_IMG_Lock();
 *
 *  Diagnostics (optional, but very helpful when debugging a port): on error the port may
 *  store the location and cause of the failure in g_flash_stage / g_flash_addr / g_last_sr
 *  (defined in the core, FlashInterface.c); the stage codes are listed in flash_img.h.
 * ================================================================================== */

#define FLASH_IMG_PROG_UNIT   8U

/**
 * Whether this chip has physical Flash for the image area.
 *
 * Needed for families where the same firmware runs on MCUs with different Flash sizes
 * (e.g. STM32G030F6 - 32 KB and G030C8 - 64 KB): an image whose address lies outside
 * the real Flash cannot be written.
 *
 * @return 1 - the area FLASH_IMG_START_ADDRESS .. +FLASH_IMG_PAGE_COUNT*FLASH_PAGE_SIZE_BYTES exists;
 *         0 - it does not (the core will refuse to accept/run a program, but will not hang).
 *         If your MCU always has this area, simply return 1.
 */
uint8_t FLASH_IMG_AreaPresent(void);

/**
 * Allow Flash erase/write (remove the Flash controller protection).
 * Must be safe to call repeatedly when Flash is already unlocked.
 */
void FLASH_IMG_Unlock(void);

/**
 * Forbid Flash erase/write (restore protection). Called after every operation.
 */
void FLASH_IMG_Lock(void);

/**
 * Erase the ENTIRE image area: FLASH_IMG_PAGE_COUNT pages starting at FLASH_IMG_START_ADDRESS.
 * Called between FLASH_IMG_Unlock() and FLASH_IMG_Lock(). Blocking.
 * After a successful erase, all bytes of the area read as 0xFF.
 *
 * @return 0 - success; 1 - error (timeout, controller error flags, etc.).
 *         On error it is recommended to set g_flash_stage = 2, g_flash_addr = page address.
 */
uint8_t FLASH_IMG_EraseSector(void);

/**
 * Write a block to Flash. Blocking; called between Unlock() and Lock().
 *
 * Guarantees from the core (the port does not need to check them):
 *   - addr is a multiple of FLASH_IMG_PROG_UNIT (8) and lies inside the image area;
 *   - addr .. addr+size-1 does not go beyond the area;
 *   - the cells being written are already erased (0xFF) and are not rewritten.
 *
 * @param addr   absolute address of the first byte in the CPU address space.
 * @param src    where to write from. May be NULL if zeros != 0.
 * @param size   number of bytes to write. Need not be a multiple of 8: if the last
 *               fragment is shorter than 8 bytes, the port pads it to 8 with 0xFF.
 * @param zeros  0 - write the data from src; non-zero - write zero words instead of src.
 *
 * @return 0 - success; 1 - write error (on error it is recommended to set
 *         g_flash_stage = 3, g_flash_addr = address of the failed fragment).
 *
 * Note: on single-bank Flash the CPU stalls during erase/write (code fetch comes from
 * the same Flash), so 1 ms ticks may be skipped during that time. The STM32G0 reference
 * port behaves the same way; the download session tolerates pauses up to PROG_SESSION_MS.
 */
uint8_t FLASH_IMG_ProgramDoubleWords(uint32_t addr, const uint8_t *src, uint32_t size, uint8_t zeros);

#endif /* PORT_FLASH_H */
