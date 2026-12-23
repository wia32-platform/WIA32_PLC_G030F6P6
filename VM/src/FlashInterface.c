#include "flash_img.h"
#include <stdint.h>
#include <string.h>

/* Flash failure diagnostics: field descriptions are in FLASH_IMG_flash.h */

uint32_t g_last_sr     = 0;
uint32_t g_flash_stage = 0;
uint32_t g_flash_addr  = 0;

uint8_t FLASH_IMG_WriteBytes(uint32_t addr, const uint8_t* src, uint32_t size)
{
    if (size == 0) return 0;
    if ((addr & 7U) != 0) return 1;
    if (addr < FLASH_IMG_START_ADDRESS) return 1;
    if (addr + size > (FLASH_IMG_SECTOR_END + 1U)) return 1;

    return FLASH_IMG_ProgramDoubleWords(addr, src, size, 0);
}

void FLASH_IMG_ReadBytes(uint32_t addr, uint8_t* dst, uint32_t size)
{
    const uint8_t* flash = (const uint8_t*)addr;
    for (uint32_t i = 0; i < size; i++) {
        dst[i] = flash[i];
    }
}

uint8_t FLASH_IMG_WriteCRC(uint32_t addr, uint16_t crc)
{
    uint8_t w[8] = {0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU};
    w[0] = (uint8_t)(crc & 0xFFU);   // lo
    w[1] = (uint8_t)(crc >> 8);      // hi
    return FLASH_IMG_WriteBytes(addr & ~7U, w, 8U);
}

uint16_t FLASH_IMG_ReadCRC(uint32_t addr)
{
    uint8_t w[4];
    FLASH_IMG_ReadBytes(addr & ~7U, w, 4U);
    return (uint16_t)w[0] | ((uint16_t)w[1] << 8);
}

uint8_t FLASH_IMG_SaveProgram(const uint8_t* prog, uint32_t size)
{
    g_flash_stage = 0; g_flash_addr = 0;
    if (size == 0) return 1;
    if (FLASH_IMG_CRC_ADDR(size) + 8U > (FLASH_IMG_SECTOR_END + 1U)) {
        g_flash_stage = 1;
        g_flash_addr = FLASH_IMG_CRC_ADDR(size) + 8U;
        return 1;
    }

    extern uint16_t HW_CRC16_Modbus(const uint8_t*, uint32_t);
    uint16_t crc = HW_CRC16_Modbus(prog, size);

    FLASH_IMG_Unlock();

    if (FLASH_IMG_EraseSector() != 0) {
        FLASH_IMG_Lock();
        return 1;
    }

    if (FLASH_IMG_WriteBytes(FLASH_IMG_START_ADDRESS, prog, size) != 0) {
        FLASH_IMG_Lock();
        return 1;
    }

    if (FLASH_IMG_WriteCRC(FLASH_IMG_CRC_ADDR(size), crc) != 0) {
        g_flash_stage = 4;
        g_flash_addr = FLASH_IMG_CRC_ADDR(size);
        FLASH_IMG_Lock();
        return 1;
    }

    FLASH_IMG_Lock();
    return 0;
}

uint8_t FLASH_IMG_LoadProgram(uint8_t* prog, uint32_t size)
{
    if (size == 0) return 1;
    if (FLASH_IMG_CRC_ADDR(size) + 8U > (FLASH_IMG_SECTOR_END + 1U)) return 1;

    FLASH_IMG_ReadBytes(FLASH_IMG_START_ADDRESS, prog, size);

    uint16_t stored = FLASH_IMG_ReadCRC(FLASH_IMG_CRC_ADDR(size));
    extern uint16_t HW_CRC16_Modbus(const uint8_t*, uint32_t);
    uint16_t calc   = HW_CRC16_Modbus(prog, size);

    if (stored != calc) {
        g_flash_stage = 5;
        g_flash_addr = FLASH_IMG_CRC_ADDR(size);
        g_last_sr = ((uint32_t)stored << 16) | calc;
    }
    return (stored == calc) ? 0 : 2;
}

uint8_t FLASH_IMG_FillWithZeros(uint32_t size)
{
    if (size == 0) return 1;
    if (FLASH_IMG_CRC_ADDR(size) + 8U > (FLASH_IMG_SECTOR_END + 1U)) return 1;

    uint32_t total_size = FLASH_IMG_ALIGN8(size) + 8U;

    FLASH_IMG_Unlock();

    if (FLASH_IMG_EraseSector() != 0) {
        FLASH_IMG_Lock();
        return 1;
    }

    if (FLASH_IMG_ProgramDoubleWords(FLASH_IMG_START_ADDRESS, NULL, total_size, 1) != 0) {
        FLASH_IMG_Lock();
        return 1;
    }

    FLASH_IMG_Lock();
    return 0;
}

/* ================================================================
 *  Image with header ("execute code from Flash" mode)
 *  Flash[START .. START+size)  - image, virtual address a == Flash[START+a]
 *  Flash[HDR .. HDR+16)        - header: magic, size, ro_end, crc16 | ~crc16<<16
 * ================================================================ */

static void put_le32(uint8_t* d, uint32_t v)
{
    d[0] = (uint8_t)v;
    d[1] = (uint8_t)(v >> 8);
    d[2] = (uint8_t)(v >> 16);
    d[3] = (uint8_t)(v >> 24);
}

static uint32_t get_le32(const uint8_t* s)
{
    return (uint32_t)s[0] | ((uint32_t)s[1] << 8) | ((uint32_t)s[2] << 16) | ((uint32_t)s[3] << 24);
}

uint8_t FLASH_IMG_SaveImage(const uint8_t* img, uint32_t size, uint32_t ro_end, uint32_t ram_need)
{
    extern uint16_t HW_CRC16_Modbus(const uint8_t*, uint32_t);
    g_flash_stage = 0; g_flash_addr = 0;

    if (!VM_FLASH_PRESENT()) { g_flash_stage = 1; g_flash_addr = 0; return 1; }
    if (size == 0 || size > FLASH_IMG_IMAGE_MAX ||
        ro_end == 0U || (ro_end & 3U) != 0U || ro_end > size) {
        g_flash_stage = 1; g_flash_addr = size; return 1;
    }

    const uint16_t crc = HW_CRC16_Modbus(img, size);

    uint8_t hdr[FLASH_IMG_HDR_SIZE];
    put_le32(&hdr[0],  FLASH_IMG_HDR_MAGIC);
    put_le32(&hdr[4],  size);
    put_le32(&hdr[8],  ro_end);
    put_le32(&hdr[12], ram_need);
    put_le32(&hdr[16], (uint32_t)crc | ((uint32_t)(uint16_t)~crc << 16));
    put_le32(&hdr[20], 0xFFFFFFFFU);
    put_le32(&hdr[24], 0xFFFFFFFFU);
    put_le32(&hdr[28], 0xFFFFFFFFU);

    FLASH_IMG_Unlock();

    if (FLASH_IMG_EraseSector() != 0)                               { FLASH_IMG_Lock(); return 1; }
    if (FLASH_IMG_WriteBytes(FLASH_IMG_START_ADDRESS, img, size) != 0) { FLASH_IMG_Lock(); return 1; }
    /* the header is written last: an interrupted write will not leave a "half image" with a valid header */
    if (FLASH_IMG_WriteBytes(FLASH_IMG_HDR_ADDR, hdr, FLASH_IMG_HDR_SIZE) != 0)
    {
        g_flash_stage = 4; g_flash_addr = FLASH_IMG_HDR_ADDR;
        FLASH_IMG_Lock();
        return 1;
    }

    FLASH_IMG_Lock();
    return 0;
}

uint8_t FLASH_IMG_ReadImageInfo(FLASH_IMG_ImageInfo* info)
{
    extern uint16_t HW_CRC16_Modbus(const uint8_t*, uint32_t);
    uint8_t hdr[FLASH_IMG_HDR_SIZE];
    if (!VM_FLASH_PRESENT()) return 1;
    FLASH_IMG_ReadBytes(FLASH_IMG_HDR_ADDR, hdr, FLASH_IMG_HDR_SIZE);

    if (get_le32(&hdr[0]) != FLASH_IMG_HDR_MAGIC) return 1;

    const uint32_t size    = get_le32(&hdr[4]);
    const uint32_t ro_end  = get_le32(&hdr[8]);
    const uint32_t ramneed = get_le32(&hdr[12]);
    const uint32_t cw      = get_le32(&hdr[16]);
    const uint16_t crc_h   = (uint16_t)(cw & 0xFFFFU);

    if (size == 0 || size > FLASH_IMG_IMAGE_MAX)                   return 1;
    if (ro_end == 0U || (ro_end & 3U) != 0U || ro_end > size)   return 1;
    if ((uint16_t)(cw >> 16) != (uint16_t)~crc_h)               return 1;

    const uint16_t calc = HW_CRC16_Modbus((const uint8_t*)FLASH_IMG_START_ADDRESS, size);
    if (calc != crc_h) {
        g_flash_stage = 5;
        g_flash_addr = FLASH_IMG_START_ADDRESS;
        g_last_sr = ((uint32_t)crc_h << 16) | calc;
        return 2;
    }

    info->image_size = size;
    info->ro_end     = ro_end;
    info->ram_need   = ramneed;
    return 0;
}

uint8_t FLASH_IMG_WriteImageHeader(uint32_t size, uint32_t ro_end,
                                uint32_t ram_need, uint16_t crc)
{
    g_flash_stage = 0; g_flash_addr = 0;

    if (!VM_FLASH_PRESENT())                  { g_flash_stage = 1; return 1; }
    if (size == 0 || size > FLASH_IMG_IMAGE_MAX) { g_flash_stage = 1; return 1; }

    /* The image must not overlap the header zone */
    if (FLASH_IMG_START_ADDRESS + size > FLASH_IMG_HDR_ADDR) {
        g_flash_stage = 6; g_flash_addr = FLASH_IMG_START_ADDRESS + size;
        return 1;
    }
    if ((FLASH_IMG_HDR_ADDR & 7U) != 0U ||
        FLASH_IMG_HDR_ADDR + FLASH_IMG_HDR_SIZE > (FLASH_IMG_SECTOR_END + 1U)) {
        g_flash_stage = 6; g_flash_addr = FLASH_IMG_HDR_ADDR;
        return 1;
    }

    uint8_t hdr[FLASH_IMG_HDR_SIZE];
    memset(hdr, 0xFF, sizeof(hdr));
    put_le32(&hdr[0],  FLASH_IMG_HDR_MAGIC);
    put_le32(&hdr[4],  size);
    put_le32(&hdr[8],  ro_end);
    put_le32(&hdr[12], ram_need);
    put_le32(&hdr[16], (uint32_t)crc | ((uint32_t)(uint16_t)~crc << 16));

    FLASH_IMG_Unlock();
    uint8_t rc = FLASH_IMG_WriteBytes(FLASH_IMG_HDR_ADDR, hdr, FLASH_IMG_HDR_SIZE);
    FLASH_IMG_Lock();
    if (rc != 0) { g_flash_stage = 4; g_flash_addr = FLASH_IMG_HDR_ADDR; }
    return rc;
}
