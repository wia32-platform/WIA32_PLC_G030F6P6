# WIA32G030 - PLC virtual machine

A virtual machine for PLC programs, split into a **platform-independent core** and
**ports** for specific microcontrollers. The reference port targets the STM32G030F6P6 (TSSOP20, 32 KB flash, 8 KB RAM)
(Cortex-M0+ at 64 MHz).

```
VM/                    CORE (contains no MCU registers or vendor headers)
  inc/, src/             virtual machine, WIA protocol, Modbus RTU (slave + master), real-time clock calls, input filters
  port/                  PORT CONTRACT - what a platform must implement
    vm_port.h              start here: porting steps, parameters, what the port calls in the core
    port_flash.h           Flash for the program image
    port_uart.h            sending a byte over UART
    port_io.h              digital inputs / outputs
    port_adc.h             analog inputs
    port_sys.h             interrupts, 1 ms timer, LED, watchdog
    port_rtc.h             real-time clock (optional, PORT_HAS_RTC)
Platform/
  STM32G030F6P6/         reference port: STM32G030F6P6 (flash.c, uart.c, gpio.c, adc.c, system.c, WDT.c, rtc.c, vm_port_cfg.h)
  Template/              skeleton of a new port: stubs for every contract function + an example main()
Core/, Drivers/, ...     part of the STM32G0 port: main, interrupts, clocks, startup, CMSIS (no HAL/LL)
cmake/                   arm-none-eabi-gcc toolchain file
tools/check_portable.sh  checks that the core builds without MCU headers
tools/host_sim/          the real VM core on a PC (x86) with a stub port
tools/tests/             regression tests that run on the host (tools/tests/run_tests.sh)
```

## Porting to another MCU
1. Copy `Platform/Template` to `Platform/<your_mcu>`.
2. Fill in `vm_port_cfg.h` (address/size of the Flash area for the image, number of inputs/outputs).
3. Implement the functions - each one is declared in `VM/port/port_*.h` with a description of what it does, what it returns and what guarantees the core provides.
4. In `main()` and the interrupt handlers, make the calls from `VM/port/vm_port.h` (`IO_Init`, `InitInstruction`, `initSystem`, `VM_Run`; `VM_Tick1ms` from the 1 ms timer; `Uart_RxByte` / `Uart_RxError` from the UART interrupt). See `Platform/Template/main_template.c` for an example.
5. Include paths: `VM/inc`, `VM/port`, `Platform/<your_mcu>`; sources: `VM/src`, `Platform/<your_mcu>`.

Core assumptions: 32-bit little-endian CPU; the image resides in memory-mapped Flash; GCC/Clang. Verified only on Cortex-M0+.

## Building (CMake)
Requirements: `arm-none-eabi-gcc` (GNU Arm Embedded Toolchain), `cmake` >= 3.22, `ninja`.

```
cmake --preset debug        # or release
cmake --build --preset debug
```
Output: `build/<preset>/WIA32G030.elf`, `.hex`, `.bin`, `.map`.
If the compiler is not in `PATH`: `cmake --preset debug -DARM_TOOLCHAIN_PATH=/path/to/bin`.

| CMake option | Default | Meaning |
|---|---|---|
| `WIA_FLOAT_SUPPORT` | OFF | implement the float VM instructions (adds the soft-float library, about 4 KB of Flash). The firmware then needs about 20.6 KB and does not fit the default 20 KB: move the image boundary one page up (see "Flash budget" below) |
| `WIA_LTO` | ON | link-time optimization in Release/MinSizeRel |
| `WIA_WERROR` | OFF | treat compiler warnings as errors |

Example: `cmake --preset release -DWIA_FLOAT_SUPPORT=ON`.

Flashing, for example: `openocd -f interface/stlink.cfg -f target/stm32g0x.cfg -c "program build/debug/WIA32G030.hex verify reset exit"`.

Check that the core is platform-independent: `tools/check_portable.sh`.
Run the regression tests (need only `gcc` and `python3`): `tools/tests/run_tests.sh`.

## Errors are never silent
An instruction that is not available ends in `MODEERROR` (the PLC outputs go to the safe state and the LED blinks) instead of
being skipped:

* an opcode without a handler - float instructions when `VM_FLOAT_SUPPORT` is 0, the float opcodes that are not implemented at all
  (`ADDF`, `SUBF`, `MULF`, `DIVF`, `MULFI`, `DIVFI`, `ADDFM`, `SUBFM`, `MULFM`, `DIVFM`, `MOVF`, `MOVIF`, `MOVRF`) and unassigned opcodes;
* `RWCNTX` with an unknown sub-command (valid: 0..5, see `VM/inc/CommandsTable.h`);
* `MODE n` with a state number that does not exist (valid: 0..4, 8, 13; 7 is internal);
* `EXTFN` with an unknown function number or a channel the port does not have (for example `AI3` on a port with 3 analog inputs).

With `VM_VERIFY_ENABLE=1` (see `VM/inc/vm_verify.h`) such an image is rejected at load time instead and does not start.
Integer division by zero is the exception: it leaves the destination register unchanged (PLC convention).

## EXTFN calls (from the ladder / assembler)
`EXTFN Ra Rb Rc <code>` - the registers are the 5-bit fields A, B, C. Full descriptions are in `VM/inc/io.h`.

| Code | Function |
|---|---|
| 32 | send a string over UART |
| 33..60 | analog / digital inputs and outputs, counters |
| 61 | **Modbus RTU master**: write registers of a remote slave (FC06 for 1 register, FC16 for 2..123) |
| 62 | Modbus master: status of the last request (waiting / ok / exception code / timeout / bad reply) |
| 63..69 | **real-time clock**: time, date, set time, set date, status, Unix time, set Unix time |

Modbus RTU shares USART2 with the WIA protocol. The first byte of a frame decides: `< 0xAA` is Modbus, `>= 0xAA` is the WIA
protocol (firmware load, debug). The slave address is `MODBUS_SLAVE_ADDR` (1 by default, must be 1..0xA9). The master refuses
slave addresses `>= 0xAA` and its own address. Registers are VM data memory: register N is bytes `[2N]`, `[2N+1]`.

## Real-time clock (STM32G030F6P6)
32.768 kHz crystal on **PC14-OSC32_IN (pin 2, shared with PB9)** and **PC15-OSC32_OUT (pin 3)** of the TSSOP20 package,
no resistors. The pins are supplied through the RTC power switch (max 3 mA): do not use them as outputs. The package has no
VBAT pin, so the time survives resets but not a power loss (status bit 0 tells whether it was set since power-up).
`Port_RtcInit()` (called from `main()`) can block for up to ~1.3 s on the first start while the crystal starts; if it does
not start, the internal LSI is used (status bit 2, the time drifts). The source is chosen once per power-up. Details: `Platform/STM32G030F6P6/rtc.c`.

## Flash budget
The firmware region is 20 KB (`STM32G030F6PX_FLASH.ld`), the VM image takes the last 12 KB (at most 12256 bytes of program: code + initial data; the header takes 32). The float VM instructions
(`ADDFI`, `SUBFI`, `MOVFR`, `JGREF`, `JGEQF`, `JLEQF`) are compiled out by default (`VM_FLOAT_SUPPORT 0`): the soft-float library
(about 4 KB) is not linked, and a program that contains such an instruction is rejected or stops with `MODEERROR`.
The IDE does not generate them. Build with `-DWIA_FLOAT_SUPPORT=ON` if a program needs them.

### What takes the memory (Release build, `arm-none-eabi-gcc` 13.2)
| | Flash | RAM |
|---|---|---|
| before the clean-up | 19260 B | 6816 B |
| no HAL (it was not linked, only built), no syscalls/sysmem, no `__libc_init_array`/crt files, no heap reserve | -1012 B | -160 B |
| CRC-16/MODBUS in the hardware CRC unit (the 512-byte table is gone) | included above | |
| `-flto` (`WIA_LTO`, default ON for Release/MinSizeRel) | -1644 B | |
| **now** | **16436 B** | **6640 B** |

* **No malloc, no libc start-up.** The firmware is linked with `-nostartfiles` and newlib-nano *without* nosys: a stray `malloc`,
  `printf` or `_write` is an undefined `_sbrk`/`_write` at link time, not silent kilobytes. The heap size in the linker script is 0.
  There are no static constructors; the linker script asserts that `.init_array` is empty.
* **memcpy/memset** are the 18 and 16 byte versions in `Core/Src/tinylibc.c` (newlib-nano's were about 310 bytes).
* **CRC.** `Platform/STM32G030F6P6/crc.c` sets the CRC unit up for CRC-16/MODBUS (polynomial 0x8005, start 0xFFFF, reverse by byte, reverse
  output) and feeds it byte by byte. The unit is not reentrant: call it from the VM context only, not from an interrupt handler.
  `VM/src/CRC.c` keeps the portable table version for ports without a CRC unit (`PORT_HAS_HW_CRC` selects the hardware one).
  Debug builds define `WIA_CRC_SELFTEST`: `HW_CRC_Init()` checks the unit against the known value 0x4B37 (CRC of "123456789") and stops in
  `Error_Handler()` if it does not match.
* **Host simulator.** `tools/host_sim/*.sh` define `WIA_HOST_SIM` so that the simulator keeps using the software CRC.
* **Left on the table** (not done: each has a cost): the `__divsi3`/`__udivsi3` helpers of libgcc (about 730 bytes; a compact version
  would be slower for the VM `DIV` instructions), the 1 KB table `vm_instruction` (could be 16-bit offsets, 512 bytes).

## Design notes
* The core contains no hardware accesses: no GPIO/USART/SysTick/Flash registers, no `__disable_irq`, no `#include "stm32g030xx.h"`.
* Port contract functions include `Port_IrqSave/Restore`, `Port_Tick1msStart`, `IO_HwInit`, `FLASH_IMG_AreaPresent`, and the `PORT_WDG_FEED()` macro for the watchdog.
* Entry points the port calls into the core: `VM_Run()` (main loop), `VM_Tick1ms()` (from the 1 ms timer), `Uart_RxByte()` / `Uart_RxError()` (from the UART interrupt). All of them live in the core, `VM/src`.
* The window of addresses the SDPHY instruction may write to, and the ban on Flash controller registers, are port parameters (`PORT_PHY_*`).
* `FLASH_IMG_ALIGN8` / `FLASH_IMG_CRC_ADDR` are defined in `flash_img.h` (the core uses them in `FlashInterface.c`).

## Third-party code
`Drivers/` contains the STMicroelectronics CMSIS-Device header of the STM32G0 and the Arm CMSIS core headers (only the ones that are used; there is no HAL/LL driver). Both are distributed under Apache-2.0 and are kept unmodified with their notices; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The start-up code, the clock code and the linker script are written for this project.

## License

Apache License 2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE). The third-party headers in `Drivers/` are listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
