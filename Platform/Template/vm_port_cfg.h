#ifndef VM_PORT_CFG_H
#define VM_PORT_CFG_H

/* ==================================================================================
 *  PORT TEMPLATE: parameters. Fill in ALL lines marked TODO.
 *  The meaning of the parameters and their valid values - VM/port/vm_port.h and VM/port/port_*.h.
 *  Do not include MCU headers here: this file is included by every core file.
 * ================================================================================== */

/* --- Flash for the program image (port_flash.h) --- */
#define FLASH_IMG_START_ADDRESS    0x08000000U   /* TODO: start address of the image area, page-aligned */
#define FLASH_PAGE_SIZE_BYTES   1024U         /* TODO: erase page size, bytes */
#define FLASH_IMG_PAGE_COUNT       8U            /* TODO: number of pages given to the image */

/* --- I/O (port_io.h, port_adc.h) --- */
#define DI_COUNT                1U            /* TODO: 1..5  */
#define DO_COUNT                1U            /* TODO: 1..31 */
#define ADC_NUM_AI              1U            /* TODO: 1..6  */

/* --- Optional (defaults are in vm_port.h) --- */
/* #define VM_RAM_SIZE_BYTES    4096 */
/* #define PORT_WDG_FEED()      (WDT_KICK_REGISTER = KICK_VALUE) */
/* #define PORT_PHY_DENY_BEGIN  0x...u */
/* #define PORT_PHY_DENY_END    0x...u */

#endif /* VM_PORT_CFG_H */
