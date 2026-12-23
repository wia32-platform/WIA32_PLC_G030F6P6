#include "wia_vm.h"
#include "vm_verify.h"
#include <stdio.h>
#include <stdint.h>

/* Memory configuration checks for the specific MCU */

 CPU cpu;
 REGISTER dec,buffer;

/* Physical allocation of virtual RAM is defined by size in CPU.h. */
 __attribute__((section(".bss._vm_ram"), aligned(4), used))
uint8_t vm_ram_storage[VM_RAM_SIZE_BYTES];

uint8_t *vm_ram    = 0;
uint32_t vm_ram_cap = 0;
uint32_t vm_ro_end = 0;
uint32_t vm_top    = 0;
uint32_t vm_data_end = 0;
uint8_t *memory    = 0;

void vm_ram_init(void)
{
    if (vm_ram != 0) return;
    vm_ram     = vm_ram_storage;
    vm_ram_cap = (uint32_t)sizeof(vm_ram_storage);
    vm_top     = vm_ram_cap;
    memory     = vm_ram;    /* data memory: memory[a] == vm_ram[a], zero-based addresses */
}

void (* const vm_instruction[256])(void) = {
    [NOP_] = NOP,
    [ADDRH_] = ADDRH,
    [ADDRL_] = ADDRL,
    [LDR_] = LDR,
    [LDW_] = LDW,
    [LDB_] = LDB,
    [LDRI_] = LDRI,
    [LDWI_] = LDWI,
    [LDBI_] = LDBI,
    [LDPHY_] = LDPHY,
    [SDR_] = SDR,
    [SDW_] = SDW,
    [SDB_] = SDB,
    [SDRI_] = SDRI,
    [SDWI_] = SDWI,
    [SDBI_] = SDBI,
    [SDPHY_] = SDPHY,
    [AND_] = AND,
    [ANDI_] = ANDI,
    [ANDM_] = ANDM,
    [NANDM_] = NANDM,
    [OR_] = OR,
    [ORI_] = ORI,
    [ORM_] = ORM,
    [XOR_] = XOR,
    [XORI_] = XORI,
    [XORM_] = XORM,
    [NOT_] = NOT,
    [SHL_] = SHL,
    [SHLI_] = SHLI,
    [SHR_] = SHR,
    [SHRI_] = SHRI,
    [SAR_] = SAR,
    [SARI_] = SARI,
    [SBIT_] = SBIT,
    [CBIT_] = CBIT,
    [RBIT_] = RBIT,
    [ADD_] = ADD,
    [ADDI_] = ADDI,
    [ADDM_] = ADDM,
    [SUB_] = SUB,
    [SUBI_] = SUBI,
    [SUBM_] = SUBM,
    [MUL_] = MUL,
    [MULI_] = MULI,
    [MULM_] = MULM,
    [DIV_] = DIV,
    [DIVI_] = DIVI,
    [DIVM_] = DIVM,
    [MOV_] = MOV,
    [MOVI_] = MOVI,
    [MOVARR_] = MOVARR,
    [JMPI_] = JMPI,
    [JMP_] = JMP,
    [JTRUE_] = JTRUE,
    [JFLSE_] = JFLSE,
    [JISBIT_] = JISBIT,
    [JNOBIT_] = JNOBIT,
    [JISMSK_] = JISMSK,
    [JNEQL_] = JNEQL,
    [JGRE_] = JGRE,
    [JGEQ_] = JGEQ,
    [JLEQ_] = JLEQ,
    [RWCNTX_] = RWCNTX,
    [PUSH_] = PUSH,
    [POP_] = POP,
    [CALL_] = CALL,
    [RET_] = RET,
    [EXTFN_] = EXTFN,
    [MODE_] = MODE,

#if VM_FLOAT_SUPPORT
    [ADDFI_] = ADDFI,
    [SUBFI_] = SUBFI,
    [MOVFR_] = MOVFR,
    [JGREF_] = JGREF,
    [JGEQF_] = JGEQF,
    [JLEQF_] = JLEQF,
#endif
    /* Every other entry is 0: an opcode without a handler is rejected by vm_verify_image(), and without
     * verification it ends in MODEERROR (vm_run.c / Modes.c). Nothing is silently skipped. */
};

void InitInstruction(void)
{
    vm_ram_init();

    SP = STACK_TOP;
    FP = STACK_TOP;

    cpu.States[MODERUN_]=(void*)MODERUN ;
    cpu.States[MODETASKMANAGER_]=(void*)MODEPREEMPT;
    cpu.States[MODEPREEMPTWAIT_]=(void*)MODEPREEMPTWAIT;
    cpu.States[MODENOTASKS_]=(void*)MODENOTASKS;
    cpu.States[UPDATE_]=(void*)UPDATE;
    cpu.States[MODEERROR_]=(void*)MODEERROR;
    cpu.States[MODEUARTRX_]=(void*)MODEUARTRX;
    cpu.States[PROGRAM_]=(void*)PROGRAM;
}

void MODE(void)
{
    const uint32_t st = IMMVAL24BIT;

#if !VM_VERIFY_ENABLE   /* with verification on, vm_verify_image() has already checked the target state */
    if (st >= 16u || cpu.States[st] == 0 || st == MODEPREEMPTWAIT_)
    {
        cpu.State = MODEERROR_;
        return;
    }
#endif
    cpu.State = (unsigned short)st;
    PC += 4;
}

/*
 * WIA32 provides a generic EXTFN instruction for PLC vendors to extend the instruction set.
 *
 * Registers3 group: EXTFN
 * | opcode | register | register | register | value |
 * |31    24|23      19|18      14| 13      9|8     0|
 *
 * register - input parameters (R0 - R31)
 * value    - sub-instruction number
 */

// In this firmware, EXTFN takes a pointer to a string for UART transmission and ADC data

void EXTFN(void)
{
    const uint32_t code = IMMVAL9BIT;
    uint8_t ok = 1u;

    switch (code)
    {
        case EXT_UART_TX:   UART_TX();           break;
        case EXT_MB_WRITE:
        case EXT_MB_STATUS: ExtfnModbus((uint8_t)code); break;
        default:            /* ADC, DI, DO, counters - see io.h */
            if (code >= EXT_RTC_TIME && code <= EXT_RTC_SET_UNIX) ExtfnRtc((uint8_t)code);
            else if (code > EXT_UART_TX && code <= 0xFFu)         ok = ExtfnIo((uint8_t)code);
            else                                                  ok = 0u;
            break;
    }

    if (!ok)                /* unknown or unsupported function number: not a silent NOP */
    {
        cpu.State = MODEERROR_;
        return;
    }
    PC += 4;
}

void NOP(void){
    PC+=4;
}

/* ram_need: size of program data in data memory in bytes (starting from address 0, including .bss).
 * Single definition, see CPU.h. Image = [code: ro_end][data: image_size - ro_end],
 * so ram_need cannot be less than image_size - ro_end; if the compiler/IDE sent a smaller value,
 * use the data size from the image. */

uint8_t vm_ram_required(uint32_t image_size, uint32_t ro_end, uint32_t ram_need, uint32_t *bytes)
{
    vm_ram_init();

    if (ro_end == 0u || (ro_end & 3u) != 0u || ro_end > image_size) return 3u;

    const uint32_t data_size = image_size - ro_end; /* initial data (.const + .data) from the image */

    uint32_t need = (ram_need > data_size) ? ram_need : data_size;

    if (need > 0xFFFFFFFFu - 3u) return 4u;
    need = (need + 3u) & ~3u;

/* data + stack reserve (VM_MIN_FREE) + 128-byte RX buffer at the end of RAM */

    if (need > vm_ram_cap || VM_MIN_FREE + 128u > vm_ram_cap - need) return 4u;

    if (bytes) *bytes = need;
    return 0u;
}

/* Load image from Flash. Address spaces are separate:
 *   - instructions remain in Flash: PC addresses Flash[IMAGE_BASE + PC], PC in [0, ro_end);
 *   - data memory is vm_ram[], data address a == vm_ram[a], region starts at 0.
 *     Before execution, it is populated: [0, data_size) is copied from the image (Flash[IMAGE_BASE + ro_end ...]),
 *     while the rest (.bss, stack, RX buffer) is zero-initialized.
 * 0 - success. 1 - no image/corrupted header, 2 - CRC error, 3 - invalid code|data boundary,
 * 4 - data does not fit in RAM, 5 (VM_LOAD_VERIFY) - static verification failed.
 * Upon error, the VM remains with empty memory (vm_top = 0): any access triggers MODEERROR. */

uint8_t vm_load_image(void)
{
    FLASH_IMG_ImageInfo info;
    uint32_t ram_bytes = 0u;

    vm_ram_init();
    vm_ro_end   = 0u;
    vm_top      = 0u;
    vm_data_end = 0u;
    memory      = vm_ram;
    memset(vm_ram, 0, vm_ram_cap);             /* entire data memory = 0: .bss, stack, RX buffer */

    const uint8_t rc = FLASH_IMG_ReadImageInfo(&info);
    if (rc != 0u) return rc;

    if (info.ro_end == 0u || (info.ro_end & 3u) != 0u ||
        info.ro_end > info.image_size) return 3u;

    const uint32_t data_size = info.image_size - info.ro_end;/* initial data from the image */

    const uint8_t mrc = vm_ram_required(info.image_size, info.ro_end, info.ram_need, &ram_bytes);
    if (mrc != 0u) return mrc;

/* Static verification (if VM_VERIFY_ENABLE is enabled): jumps in [0, ro_end),
 * absolute data addresses in data memory [0, vm_ram_cap), static writes in [0, ram_bytes).
 * The image in Flash is already verified by CRC (FLASH_IMG_ReadImageInfo) and will not change further. */

    if (vm_verify_image((const uint8_t *)VM_FLASH_IMAGE_BASE,
                        info.ro_end, ram_bytes, vm_ram_cap,
                        vm_instruction, cpu.States, 16u, 0) != VM_VERIFY_OK)
        return VM_LOAD_VERIFY;

/* Initial data memory content: image[ro_end ..) -> vm_ram[0 ..). Code is not copied,
 * and the tail (.bss) is already zeroed above. data_size <= ram_bytes <= vm_ram_cap is guaranteed by vm_ram_required(). */

    if (data_size != 0u)
        memcpy(vm_ram, (const void *)(VM_FLASH_IMAGE_BASE + info.ro_end), data_size);

    vm_ro_end   = info.ro_end;       /* instruction memory size          */
    vm_top      = vm_ram_cap;        /* data memory size                 */
    vm_data_end = ram_bytes;         /* program data: [0, ram_bytes)     */
    memory      = vm_ram;            /* data address a == vm_ram[a]      */

    return 0u;
}

void initSystem(void)
{
    cpu.State      = MODENOTASKS_;
    PC             = RESET_HANDLER_ADDRESS;
    cpu.R[29].ui   = WITHOUT_INTERRUPT_TASKS;
    cpu.CodeStatus = 0;
    cpu.Time       = 0;
    cpu.TimeOut    = 0;

    cpu.R[28].ui   = (unsigned int)(&cpu.Time);

    HW_CRC_Init();
    Port_Tick1msStart();                       /* periodic 1 ms interrupt -> VM_Tick1ms() (port) */

    /* Load image first (vm_top depends on it), then set SP/FP */

    const uint8_t rc = vm_load_image();

    SP             = STACK_TOP;
    FP             = STACK_TOP;

    cpu.State = (rc == 0) ? MODERUN_ : MODENOTASKS_;
}
