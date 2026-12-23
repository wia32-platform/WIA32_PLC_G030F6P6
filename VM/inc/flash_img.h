#ifndef FLASH_IMG_H
#define FLASH_IMG_H

/* FLASH_IMG_START_ADDRESS, FLASH_PAGE_SIZE_BYTES and FLASH_IMG_PAGE_COUNT are set by the PORT
 * (vm_port_cfg.h), and the Flash access functions the port must write (Unlock, Lock,
 * EraseSector, ProgramDoubleWords, AreaPresent) are described in port_flash.h. Everything
 * else in this file is a platform-independent core layer on top of them. */
#include "vm_port.h"

/* Flash failure diagnostics (inspect in a debugger). Defined in FlashInterface.c;
 * filled in by both the core and the port.
 *   g_flash_stage: 0 = no error, 1 = size does not fit the area / no area,
 *                  2 = erase, 3 = image write, 4 = CRC/header write,
 *                  5 = CRC mismatch after write, 6 = bounds/alignment error
 *   g_flash_addr : address at which the error occurred
 *   g_last_sr    : port-dependent value (STM32G0: FLASH->SR, 0xDEAD0000 = timeout);
 *                  on a CRC error the core stores (read_CRC << 16) | computed_CRC here */
extern uint32_t g_flash_stage;
extern uint32_t g_flash_addr;
extern uint32_t g_last_sr;

/* Image area = [FLASH_IMG_START_ADDRESS, FLASH_IMG_SECTOR_END] */
#define FLASH_IMG_MAX_SIZE         (FLASH_IMG_PAGE_COUNT * FLASH_PAGE_SIZE_BYTES)
#define FLASH_IMG_SECTOR_END       (FLASH_IMG_START_ADDRESS + FLASH_IMG_MAX_SIZE - 1U)

/* Size rounded up to the write unit (FLASH_IMG_PROG_UNIT = 8 bytes), and the CRC address
 * in the old "CRC right after the image" format (FLASH_IMG_SaveProgram/LoadProgram) */
#define FLASH_IMG_ALIGN8(x)        (((x) + 7U) & ~7U)
#define FLASH_IMG_CRC_ADDR(size)   (FLASH_IMG_START_ADDRESS + FLASH_IMG_ALIGN8(size))

// ---------- Core API (implemented in FlashInterface.c) ----------
uint8_t FLASH_IMG_WriteBytes(uint32_t addr, const uint8_t* src, uint32_t size);
void    FLASH_IMG_ReadBytes(uint32_t addr, uint8_t* dst, uint32_t size);
uint8_t FLASH_IMG_WriteCRC(uint32_t addr, uint16_t crc);
uint16_t FLASH_IMG_ReadCRC(uint32_t addr);
uint8_t FLASH_IMG_SaveProgram(const uint8_t* prog, uint32_t size);
uint8_t FLASH_IMG_LoadProgram(uint8_t* prog, uint32_t size);

/* ---- The only image format: instruction memory and data memory are SEPARATE ---
 * Flash[START .. START+size)        image = [ code ][ initial data contents ]
 * [0, ro_end)                       INSTRUCTION MEMORY: code, executed from Flash (instruction address pc == Flash[START+pc])
 * [ro_end, size)                    initial data (.const/.data): copied into the virtual
 *                                   RAM vm_ram[0 .. size-ro_end) on load; program data addresses start at 0
 * ram_need                          size of the data in virtual RAM (from address 0); the tail [size-ro_end, ram_need)
 *                                   (.bss) is zeroed on load
 * ro_end is mandatory, a multiple of 4 and not greater than size (size == ro_end - a program with no initialized data).
 * ---------------------------------------------------------------------------*/
#define FLASH_IMG_HDR_MAGIC       0x57493332U          /* "WI32" */
#define FLASH_IMG_HDR_SIZE        32U
#define FLASH_IMG_HDR_ADDR        (FLASH_IMG_START_ADDRESS + FLASH_IMG_MAX_SIZE - FLASH_IMG_HDR_SIZE)
#define FLASH_IMG_IMAGE_MAX       (FLASH_IMG_MAX_SIZE - FLASH_IMG_HDR_SIZE)

typedef struct {
    uint32_t image_size;   /* image size in bytes */
    uint32_t ro_end;       /* code size = code|data boundary in the image, multiple of 4 */
    uint32_t ram_need;     /* data size in virtual RAM from address 0: .const + .data + .bss (0 - unknown) */
} FLASH_IMG_ImageInfo;

/* Whether the chip has Flash for the image area (1 = present). Implemented by the port: FLASH_IMG_AreaPresent(), port_flash.h */
#ifndef VM_FLASH_PRESENT
#define VM_FLASH_PRESENT()  FLASH_IMG_AreaPresent()
#endif

uint8_t FLASH_IMG_SaveImage(const uint8_t* img, uint32_t size, uint32_t ro_end, uint32_t ram_need);
/* 0 - ok; 1 - header missing/corrupted; 2 - image CRC mismatch */
uint8_t FLASH_IMG_ReadImageInfo(FLASH_IMG_ImageInfo* info);

uint8_t FLASH_IMG_FillWithZeros(uint32_t size);
uint8_t FLASH_IMG_WriteImageHeader(uint32_t size, uint32_t ro_end, uint32_t ram_need, uint16_t crc);

#endif // FLASH_IMG_H
