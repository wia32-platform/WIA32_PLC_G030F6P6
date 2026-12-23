#ifndef VM_PORT_CFG_H
#define VM_PORT_CFG_H

/* ==================================================================================
 *  STM32G0 port parameters (STM32G030F6P6, TSSOP20: Cortex-M0+, 32 KB Flash, 8 KB RAM, 64 MHz).
 *  The meaning of each parameter is in VM/port/vm_port.h and VM/port/port_*.h.
 *  This file includes no MCU headers: only numbers and macros.
 * ================================================================================== */

/* --- Flash (32 KB = 16 pages of 2 KB). Firmware: 0x08000000..0x08004FFF (20 KB, the linker script
 *     limits it: FLASH LENGTH in STM32G030F6PX_FLASH.ld must be FLASH_IMG_START_ADDRESS - 0x08000000),
 *     VM program image: the last 6 pages (10..15), 0x08005000..0x08007FFF (12 KB).
 *     The image header takes 32 bytes, so the program itself (code + initial data) may be at most 12256 bytes. --- */
#define FLASH_IMG_START_ADDRESS   0x08005000U  /* start of page 10 (20 KB from flash start) */
#define FLASH_IMG_PAGE_COUNT      6U           /* pages 10..15 (12 KB total) */
#define FLASH_PAGE_SIZE_BYTES     2048U        /* all STM32G0 have 2 KB pages */

/* --- I/O (pins - at the top of gpio.c and adc.c) --- */
#define DI_COUNT                3U   /* PA5, PA6, PA7 (PA14 = hardware button, not visible to the PLC) */
#define DO_COUNT                4U   /* PA8, PA11, PA12, PB6 (PA4 = hardware LED, not part of the PLC) */
#define ADC_NUM_AI              3U   /* PA0 (IN0), PA1 (IN1), PB7 (IN11) */

/* --- Float VM instructions: off by default, saves about 4 KB of Flash (no soft-float library).
 *     With 0 an image containing a float instruction is rejected / the instruction ends in MODEERROR.
 *     Enable with the CMake option -DWIA_FLOAT_SUPPORT=ON. --- */
#ifndef VM_FLOAT_SUPPORT
#define VM_FLOAT_SUPPORT        0
#endif

/* --- CRC-16/MODBUS is computed by the hardware CRC unit (crc.c); the 512-byte table of VM/src/CRC.c is left out.
 *     The host simulator (tools/host_sim, -DWIA_HOST_SIM) has no such unit and uses the table. --- */
#ifndef WIA_HOST_SIM
#define PORT_HAS_HW_CRC         1
#endif

/* --- Real-time clock (rtc.c): 32.768 kHz crystal on PC14-OSC32_IN (pin 2) and PC15-OSC32_OUT (pin 3).
 *     No VBAT pin on the TSSOP20 package: the time survives resets but not a power loss. --- */
#define PORT_HAS_RTC            1

/* --- VM RAM (out of the MCU's 8 KB RAM) --- */
#define VM_RAM_SIZE_BYTES       4096

/* --- SDPHY: forbid the VM program from writing to the Flash controller registers --- */
#define PORT_PHY_DENY_BEGIN     0x40022000u
#define PORT_PHY_DENY_END       0x40022400u

/* --- IWDG watchdog: 1 - enable (resets the MCU if the main loop hangs) --- */
#ifndef PLC_USE_IWDG
#define PLC_USE_IWDG            0
#endif
#define PLC_IWDG_MS             1000U

#if PLC_USE_IWDG
#define PORT_WDG_FEED()         (*(volatile uint32_t *)0x40003000UL = 0xAAAAUL)   /* IWDG->KR */
#endif

/* The image area must end exactly at the end of the 32 KB flash */
_Static_assert(FLASH_IMG_START_ADDRESS + FLASH_IMG_PAGE_COUNT * FLASH_PAGE_SIZE_BYTES == 0x08008000U,
               "image area must end at the end of the STM32G030F6 flash (0x08008000)");

#endif /* VM_PORT_CFG_H */
