# Third-party components

The firmware uses only the register-definition headers of the chip vendor and of Arm. They are kept unmodified,
together with their license notices, in `Drivers/`:

| Component | Path | Copyright | License |
|---|---|---|---|
| CMSIS-Core (Cortex-M0+) headers | `Drivers/CMSIS/Include/` | Arm Limited | Apache-2.0, full text in `Drivers/CMSIS/LICENSE.txt` |
| CMSIS Device header for the STM32G0 | `Drivers/CMSIS/Device/ST/STM32G0xx/` | STMicroelectronics | Apache-2.0, see `Drivers/CMSIS/Device/ST/STM32G0xx/LICENSE.txt` |

Apache-2.0 allows redistribution and use in open-source and commercial projects. The conditions are: keep the license text
and the copyright notices in these files, and keep this notice when you redistribute them.

Everything outside `Drivers/` is written for this project: the start-up code (`Core/Src/startup.c`), the clock bookkeeping
(`Core/Src/system_clock.c`), the interrupt handlers, the linker script and the VM. They do not contain text from the
STMicroelectronics CubeMX/CubeIDE templates; the vector table follows the hardware (interrupt numbers from the device header).

The toolchain (Arm GNU Toolchain / GCC) is not part of this repository and is not linked as library code:
the linker script discards the contents of `libc.a`, `libm.a` and `libgcc.a`.
