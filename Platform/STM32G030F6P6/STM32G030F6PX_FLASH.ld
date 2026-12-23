/*
 * Linker script for the STM32G030F6P6: 32 KB Flash, 8 KB RAM.
 *
 *   Flash 0x08000000..0x08004FFF  firmware (20 KB, this script)
 *   Flash 0x08005000..0x08007FFF  VM program image (12 KB, written by the loader, see vm_port_cfg.h)
 *   RAM   0x20000000..0x20001FFF
 *
 * The firmware length must equal FLASH_IMG_START_ADDRESS - 0x08000000, otherwise the firmware could overlap the image.
 */

ENTRY(Reset_Handler)

MEMORY
{
    RAM   (xrw) : ORIGIN = 0x20000000, LENGTH = 8K
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 20K
}

_estack         = ORIGIN(RAM) + LENGTH(RAM);    /* the stack grows down from the end of RAM */
_Min_Heap_Size  = 0x0;      /* no heap: the firmware has no malloc (newlib is linked without nosys, so a malloc is a link error) */
_Min_Stack_Size = 0x400;    /* the link fails if less than this is left for the stack */

SECTIONS
{
    .isr_vector :
    {
        . = ALIGN(4);
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } > FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text)
        *(.text*)
        *(.glue_7)              /* ARM <-> Thumb veneers */
        *(.glue_7t)
        *(.eh_frame)
        KEEP(*(.init))
        KEEP(*(.fini))
        . = ALIGN(4);
        _etext = .;
    } > FLASH

    .rodata :
    {
        . = ALIGN(4);
        *(.rodata)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    .ARM.extab (READONLY) :     /* READONLY needs GCC 11 or newer, remove it for older linkers */
    {
        . = ALIGN(4);
        *(.ARM.extab* .gnu.linkonce.armextab.*)
        . = ALIGN(4);
    } > FLASH

    .ARM (READONLY) :
    {
        . = ALIGN(4);
        __exidx_start = .;
        *(.ARM.exidx*)
        __exidx_end = .;
        . = ALIGN(4);
    } > FLASH

    .preinit_array (READONLY) :
    {
        . = ALIGN(4);
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array*))
        PROVIDE_HIDDEN(__preinit_array_end = .);
        . = ALIGN(4);
    } > FLASH

    .init_array (READONLY) :
    {
        . = ALIGN(4);
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT(.init_array.*)))
        KEEP(*(.init_array*))
        PROVIDE_HIDDEN(__init_array_end = .);
        . = ALIGN(4);
    } > FLASH

    .fini_array (READONLY) :
    {
        . = ALIGN(4);
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(SORT(.fini_array.*)))
        KEEP(*(.fini_array*))
        PROVIDE_HIDDEN(__fini_array_end = .);
        . = ALIGN(4);
    } > FLASH

    /* Initial values of .data are stored in Flash and copied to RAM by Reset_Handler (startup.c) */
    _sidata = LOADADDR(.data);

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data)
        *(.data*)
        *(.RamFunc)
        *(.RamFunc*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT> FLASH

    . = ALIGN(4);
    .bss :
    {
        _sbss = .;
        __bss_start__ = _sbss;
        *(.bss)
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
        __bss_end__ = _ebss;
    } > RAM

    /* Reserves RAM for the heap and the stack: the link fails if it does not fit */
    ._user_heap_stack :
    {
        . = ALIGN(8);
        PROVIDE(end = .);
        PROVIDE(_end = .);
        . = . + _Min_Heap_Size;
        . = . + _Min_Stack_Size;
        . = ALIGN(8);
    } > RAM

    /* Nothing runs static constructors (Reset_Handler does not call __libc_init_array):
       a global with a constructor or a function with __attribute__((constructor)) would silently never run. */
    ASSERT(SIZEOF(.init_array) == 0 && SIZEOF(.preinit_array) == 0, "static constructors are not run by the startup code")

    /* Library code is not used by the firmware: keep it out of the image */
    /DISCARD/ :
    {
        libc.a(*)
        libm.a(*)
        libgcc.a(*)
    }

    .ARM.attributes 0 : { *(.ARM.attributes) }
}
