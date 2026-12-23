/* Stub port for the host simulators (x86): everything the VM core needs from the port, with no hardware behind it.
 * Include in exactly one .c file of the host program. The Flash image area is a plain mmap'ed region. */
#ifndef HOST_STUBS_H
#define HOST_STUBS_H
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdint.h>
#include "vm_port.h"
#include "CPU.h"
#include "io.h"
#include "flash_img.h"
#include "port_rtc.h"

uint32_t Port_IrqSave(void) { return 0; }
void     Port_IrqRestore(uint32_t s) { (void)s; }
void     Port_Tick1msStart(void) {}
void     indicate(void) {}

uint8_t Port_RtcGet(PortRtcTime *t)       { (void)t; return 1; }
uint8_t Port_RtcSet(const PortRtcTime *t) { (void)t; return 1; }
uint8_t Port_RtcStatus(void)              { return 0; }

uint8_t FLASH_IMG_AreaPresent(void) { return 1; }
void    FLASH_IMG_Unlock(void) {}
void    FLASH_IMG_Lock(void) {}
uint8_t FLASH_IMG_EraseSector(void)
{
    memset((void *)(uintptr_t)FLASH_IMG_START_ADDRESS, 0xFF, FLASH_IMG_MAX_SIZE);
    return 0;
}
uint8_t FLASH_IMG_ProgramDoubleWords(uint32_t a, const uint8_t *s, uint32_t n, uint8_t z)
{
    if (z) memset((void *)(uintptr_t)a, 0, n); else memcpy((void *)(uintptr_t)a, s, n);
    return 0;
}

void     IO_HwInit(void) {}
uint32_t IO_ReadInputsRaw(void) { return 0; }
uint32_t IO_ReadOutputs(void) { return 0; }
void     IO_WriteOutputs(uint32_t v) { (void)v; }
void     IO_SetOutputs(uint32_t m) { (void)m; }
void     IO_ClearOutputs(uint32_t m) { (void)m; }
void     IO_ToggleOutputs(uint32_t m) { (void)m; }
void     IO_OutputsOff(void) {}
void     ADC_Tick1ms(void) {}
uint16_t ADC_Get(uint8_t a) { (void)a; return 1000; }
uint32_t ADC_GetMilliVolts(uint8_t a) { (void)a; return 800; }
uint32_t ADC_GetVddaMilliVolts(void) { return 3300; }
int      uart_send_byte(uint8_t b) { putchar(b); return 0; }

/* Maps the Flash image area (the address is not page aligned on the real chip, so round down) */
static inline int host_map_flash(void)
{
    const uintptr_t base = (uintptr_t)FLASH_IMG_START_ADDRESS & ~(uintptr_t)0xFFF;
    void *f = mmap((void *)base, FLASH_IMG_MAX_SIZE + 0x2000, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (f == MAP_FAILED) { perror("mmap flash"); return 0; }
    memset((void *)(uintptr_t)FLASH_IMG_START_ADDRESS, 0xFF, FLASH_IMG_MAX_SIZE);
    return 1;
}
#endif
