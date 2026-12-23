#ifndef IO_H
#define IO_H

#include <stdint.h>
#include "vm_port.h"        /* DI_COUNT, DO_COUNT, ADC_NUM_AI - from the port's vm_port_cfg.h */

/* ------------------------------------------------------------------
 *  PLC I/O - the platform-independent layer of the core.
 *
 *  Digital inputs DI0..DI(DI_COUNT-1), digital outputs DO0..DO(DO_COUNT-1),
 *  analog inputs AI0..AI(ADC_NUM_AI-1). Which MCU pins they map to is up to the port
 *  (port_io.h, port_adc.h; in the reference port - the comment at the top of
 *  Platform/STM32G030F6P6/gpio.c).
 *
 *  Digital inputs are debounced (DI_FILTER_MS) in VM_Tick1ms(); for each input, edge
 *  latches and a pulse counter are kept (up to ~1/(2*DI_FILTER_MS) kHz).
 * ------------------------------------------------------------------ */

/* The limits follow from the EXTFN codes listed below: each channel has its own code */
#if (DI_COUNT < 1) || (DI_COUNT > 5)
#error "DI_COUNT must be 1..5: the instruction set reserves EXT_CNT0..EXT_CNT0+4 for input counters"
#endif
#if (DO_COUNT < 1) || (DO_COUNT > 31)
#error "DO_COUNT must be 1..31 (the output mask is 32-bit)"
#endif
#if (ADC_NUM_AI < 1) || (ADC_NUM_AI > 6)
#error "ADC_NUM_AI must be 1..6: the instruction set reserves EXT_AI0..EXT_AI0+5 for analog inputs"
#endif

#define DI_MASK        ((1UL << DI_COUNT) - 1UL)
#define DO_MASK        ((1UL << DO_COUNT) - 1UL)

#ifndef DI_FILTER_MS
#define DI_FILTER_MS   5U          /* input stability time required to accept a change, ms */
#endif

/* --- Core API (io.c) --- */
void     IO_Init(void);                  /* call ONCE at startup: the port's IO_HwInit() + initial DI filter state */
void     IO_Tick1ms(void);               /* called from VM_Tick1ms(): DI filter + ADC_Tick1ms() */

uint32_t IO_ReadInputs(void);            /* DI after filtering, bit n = DIn */
uint32_t IO_TakeRise(void);              /* rising-edge latch (read and cleared) */
uint32_t IO_TakeFall(void);              /* falling-edge latch (read and cleared) */
uint32_t IO_Counter(uint8_t di);         /* rising-edge counter of DIn */
void     IO_CountersReset(uint32_t mask);

/* Raw input reading (IO_ReadInputsRaw) and output read/write (IO_ReadOutputs, IO_WriteOutputs,
 * IO_SetOutputs, IO_ClearOutputs, IO_ToggleOutputs, IO_OutputsOff) are implemented by the PORT - port_io.h. */

/* ------------------------------------------------------------------
 *  EXTFN commands for the VM program (result/argument - register OP_A):
 *    EXTFN Rx Rx Rx <code>
 * ------------------------------------------------------------------ */
#define EXT_UART_TX        32U   /* string output (as before) */
#define EXT_AI0            33U   /* 33..38: AI0..AI5, 0..4095 (after filtering) */
#define EXT_AI_VDDA        39U   /* VDDA, mV */
#define EXT_AI0_MV         40U   /* 40..45: AI0..AI5, mV at the pin */
#define EXT_DI             46U   /* DI after filtering */
#define EXT_DI_RAW         47U   /* DI without filtering */
#define EXT_DI_RISE        48U   /* rising-edge latch (read+clear) */
#define EXT_DI_FALL        49U   /* falling-edge latch (read+clear) */
#define EXT_DO_READ        50U   /* DO state */
#define EXT_DO_WRITE       51U   /* DO = R(OP_A) */
#define EXT_DO_SET         52U   /* DO |= R(OP_A) */
#define EXT_DO_CLEAR       53U   /* DO &= ~R(OP_A) */
#define EXT_DO_TOGGLE      54U   /* DO ^= R(OP_A) */
#define EXT_CNT0           55U   /* 55..59: edge counter of DI0..DI4 */
#define EXT_CNT_RESET      60U   /* reset counters by mask R(OP_A) */
/* Modbus RTU master (VM/src/modbus.c). Registers are the 5-bit fields A, B, C of EXTFN:
 *   EXTFN Ra Rb Rc 61  - write Rb.. registers of a remote slave
 *       Ra = slave address (bits 0..7: 0 = broadcast, 1..0xA9) | register count << 8 (1..123)
 *       Rb = first register address on the slave (0..65535)
 *       Rc = VM data address of the source data (count * 2 bytes, same byte order as Modbus slave)
 *       result in Ra: 0 sent, 1 bad argument, 2 busy, 3 bad slave address, 4 bad source range, 5 UART error
 *       count == 1 -> function 06, count > 1 -> function 16 (0x10)
 *   EXTFN Ra Rb Rc 62  - status of the last request, result in Ra:
 *       bits 0..7: 0 none, 1 waiting for reply, 2 done OK, 3 slave exception, 4 timeout, 5 bad reply
 *       bits 8..15: Modbus exception code when status == 3 */
#define EXT_MB_WRITE       61U
#define EXT_MB_STATUS      62U

/* Real-time clock (VM/src/rtc.c, port: VM/port/port_rtc.h). Register is the 5-bit field A of EXTFN (Ra, in and out):
 *   EXTFN Ra R0 R0 63  Ra = time       sec | min << 8 | hour << 16
 *   EXTFN Ra R0 R0 64  Ra = date       day | month << 8 | (year - 2000) << 16 | weekday << 24 (1 = Monday .. 7 = Sunday)
 *   EXTFN Ra R0 R0 65  set time (Ra as in 63; Ra = 0 done, 1 bad value, 2 no clock)
 *   EXTFN Ra R0 R0 66  set date (Ra as in 64, weekday is recomputed; same result codes)
 *   EXTFN Ra R0 R0 67  Ra = status: bit0 time was set since power-up, bit1 crystal (LSE), bit2 internal RC (LSI), bit3 clock fault
 *   EXTFN Ra R0 R0 68  Ra = seconds since 1970-01-01 00:00:00 (no time zone); 0 if there is no clock
 *   EXTFN Ra R0 R0 69  set date and time from seconds since 1970 (2000..2099; same result codes) */
#define EXT_RTC_TIME       63U
#define EXT_RTC_DATE       64U
#define EXT_RTC_SET_TIME   65U
#define EXT_RTC_SET_DATE   66U
#define EXT_RTC_STATUS     67U
#define EXT_RTC_UNIX       68U
#define EXT_RTC_SET_UNIX   69U

uint8_t ExtfnIo(uint8_t code);     /* 1 = done, 0 = unknown function number */
void ExtfnRtc(uint8_t code);

#endif
