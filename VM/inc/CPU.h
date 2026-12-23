#ifndef CPU_H
#define CPU_H
#include <stdint.h>
#include "vm_port.h"        /* port parameters (VM_RAM_SIZE_BYTES etc.) */
#include "vm_verify.h"      /* VM_VERIFY_ENABLE */
#include "wia_vm.h"

static const float SCALES_DIVIDERS[] = {1.0f, 16.0f, 256.0f, 4096.0f};

#define RESET_HANDLER_ADDRESS  0
#define START_PROGRAM_ADDRESS  4

#define CNXT  cpu.R[8].ui
#define PC cpu.R[9].ui
#define LP cpu.R[11].ui
#define GETINSTRUCTION cpu.memory[PC]
#define FP   cpu.R[10].ui
#define SP   cpu.R[11].ui

#define IS_JISBIT_SIGNED(dec_ui) (((dec_ui) >> 14) & 1U)
#define GET_JISBIT_OFFSET(dec_ui) \
    (IS_JISBIT_SIGNED(dec_ui) ? \
    ((((~(dec_ui) & 0x3FE0UL) + 32) & 0x3FE0UL) >> 3) : \
    (((dec_ui) & 0x3FE0UL) >> 3))

#define IS_JTRUE_SIGNED(dec_ui) (((dec_ui) >> 19) & 1U)
#define GET_JTRUE_OFFSET(dec_ui) \
    (IS_JTRUE_SIGNED(dec_ui) ? \
    ((((~(dec_ui) & 0x7C000UL) + 64) & 0x7C000UL) >> 4) : \
    (((dec_ui) & 0x7C000UL) >> 4))

#define SIGN_VALUE(signedBit)((int32_t)((dec.ui) << (32 - ((signedBit) + 1))) >> (32 - ((signedBit) + 1)))

#define IS_JMPI_SIGNED(dec_ui) (((dec_ui) >> 23) & 1U)

/* VM_FLOAT_SUPPORT (set in vm_port_cfg.h, default 0)
 *   1 - float instructions ADDFI, SUBFI, MOVFR, JGREF, JGEQF, JLEQF are implemented (soft-float library, about 4 KB);
 *   0 - they have no handler: vm_verify_image() rejects an image that contains them, and without verification
 *       the opcode is MODEERROR at run time.
 * The other float opcodes (ADDF, SUBF, MULF, DIVF, MULFI, DIVFI, ADDFM, SUBFM, MULFM, DIVFM, MOVF, MOVIF, MOVRF)
 * are reserved and not implemented in either mode: always an error. */
#ifndef VM_FLOAT_SUPPORT
#define VM_FLOAT_SUPPORT 0
#endif

#define CHECK_BIT(val, bit_pos) (((val) >> (bit_pos)) & 1U)

#define TYPEPRINT (((dec.ui) >> 21) & 0x7)
#define ARRAYTYPE (((dec.ui) >> 18) & 0x7)
#define ARRAYREGISTERADDRESS (((dec.ui) >> 14) & 0xF)
#define ARRAYSIZE (dec.ui & 0x3FF)
#define MEMDWORD(index) (*(uint32_t*)((uint8_t*)(cpu.memory) + (index)))

#define SLDInnerNegative (1 << 13)
#define CodeOperation    (1 << 20)
#define BinnerShift      (1 << 16)
#define BitNum           (1 << 15)

#define JMPInnerNegative (1 << 15)
#define JMP_OFFSET_MASK  0x7FFF
#define VAL_LDSDMASK      0xFFF

#define RWCNTX_GET_CODE 2
#define RWCNTX_SET_CODE 3

#define CONTEXT_REGISTERS_SIZE 64
#define CONTEXT_REGISTERS 16

#define PROGRAM_CONTINUE     1
#define STARTTUP            0

#define WITHOUT_INTERRUPT_TASKS     0xFFFFFFFF

/* ------------------------------------------------------------------
 *  VM memory model: TWO INDEPENDENT address spaces (Harvard architecture).
 *
 *    Instruction memory - Flash, image bytes [0, vm_ro_end). Addressed only by PC
 *                    (fetch via vm_fetch, jumps, CALL/RET). It is not accessible to the
 *                    data load/store instructions.
 *    Data memory   - the vm_ram_storage array in SRAM. Virtual data address a == vm_ram[a];
 *                    the area starts at address 0. Before startup (vm_load_image) the array
 *                    is filled from Flash: vm_ram[0 .. image_size - ro_end) = initialized
 *                    data and constants from the image, the rest (.bss, stack, receive buffer) = 0.
 *    The stack and the WIA receive buffer live in the same array above the program data:
 *                    STACK_TOP = vm_top - 128.
 *
 *  Image format (what the compiler produces):  [ code: ro_end bytes ][ data: image_size - ro_end bytes ].
 *  ram_need - size of the program data in data memory (from address 0), including .bss.
 *
 *  VM_RAM_SIZE_BYTES sets the size of the virtual RAM explicitly (4096 bytes by default;
 *  a port may override it in vm_port_cfg.h to match the RAM size of its MCU).
 * ------------------------------------------------------------------ */
#ifndef VM_RAM_SIZE_BYTES
#define VM_RAM_SIZE_BYTES 4096
#endif

#ifndef VM_MIN_FREE
#define VM_MIN_FREE        128u
#endif

#define SIZE_MEMORY (vm_top)

#define ADDRMUL4 ((MASK24&0x7FFFFF)<<2)

#define SIGN_EXTEND_24(val) (((int32_t)(val) <<  8) >>  8)
#define SIGN_EXTEND_20(val) (((int32_t)(val) << 12) >> 12)
#define SIGN_EXTEND_19(val) (((int32_t)(val) << 13) >> 13)
#define SIGN_EXTEND_16(val) (((int32_t)(val) << 16) >> 16)
#define SIGN_EXTEND_14(val) (((int32_t)(val) << 18) >> 18)

#define SIGN_EXTEND_17(val) (((int32_t)(val) << 15) >> 15)

#define REGISTERS3INIT

//-----------------------------CPU----------------------------
typedef union REGISTER{
unsigned int   ui;
int             i;
float           f;
uint8_t            b[4];
}REGISTER;

typedef struct
{
    REGISTER      R[16];
    int shiftaddr;
    int sizepack;
    uint32_t Start;
    uint32_t End;

} ExecutionContext;

/* @R31 - System timer interrupt time.
 * @R31 - Used to set the quantum time duration for tasks in preemptive multitasking mode.
 * @R30 - Debug Buffer
 * @R29 - The address of the interrupt-protected region boundary.
 * Below this address is the task scheduler code and critical tasks that cannot be interrupted.
 *
 * R0 R1  R2   R3    R4   R5    R6    R7    CNXT    PC    FP     SP    LP    R13     R14      R15
 * */

typedef struct CPU
{
volatile ExecutionContext            executioncontext;
REGISTER                                         R[32];//29-OSBorder; 30-WSequre, 31-Cycle;

  void*                                     States[16];
  volatile unsigned short                        State;

uint8_t*                                 BufferPointer;

unsigned short                              CodeStatus;
volatile uint32_t                                 Time;
volatile uint32_t                              TimeOut;
volatile uint32_t                          StartSystem;

volatile uint32_t mask;

volatile uint16_t poly;

}CPU;

extern               CPU cpu;
extern   REGISTER dec,buffer;

extern uint8_t vm_ram_storage[VM_RAM_SIZE_BYTES]; /* explicit SRAM allocation for the virtual RAM */
extern uint8_t *vm_ram;               /* = vm_ram_storage */

extern uint32_t vm_ram_cap;            /* VM RAM size, bytes                                  */
extern uint8_t *memory;                /* = vm_ram: memory[a] - data memory byte at address a */
extern uint32_t vm_ro_end;             /* size of code (instruction memory) in Flash, bytes; PC < vm_ro_end */
extern uint32_t vm_top;                /* data memory size: first inaccessible data address */
extern uint32_t vm_data_end;           /* program data size = ram_need (.const+.data+.bss), multiple of 4 */

/* The instruction table lives in Flash (const), not in RAM. 256 entries: the opcode is 8 bits. */
extern void (* const vm_instruction[256])(void);

void InitInstruction(void);
void initSystem(void);
void HW_CRC_Init(void);
uint16_t HW_CRC16_Modbus(const uint8_t *pBuffer, uint32_t BufferLength);

//-------------------------------Instructions--------------------

//-------------------------- VM memory access -----------------------------
#include "flash_img.h"

/* The program image in Flash is located at FLASH_IMG_START_ADDRESS: [0, ro_end) - instructions,
 * followed by the initial contents of data memory (copied to vm_ram on load). */
#define VM_FLASH_IMAGE_BASE  FLASH_IMG_START_ADDRESS

/* ---- DATA MEMORY: virtual RAM, address a == vm_ram[a], the area starts at 0 ---- */

/* Read a data byte. The caller must check a < vm_top (see mem_rd_ok). */
static inline uint8_t mem_rd8(uint32_t a)
{
    return memory[a];
}

/* The data range [a, a+n) is readable */
static inline int mem_rd_ok(uint32_t a, uint32_t n)
{
    return a < vm_top && n <= vm_top - a;
}

/* The data range [a, a+n) is writable. Code in Flash is not mapped into data memory,
 * so it cannot be corrupted by store instructions in principle. */
static inline int mem_wr_ok(uint32_t a, uint32_t n)
{
    return a < vm_top && n <= vm_top - a;
}

#include "connectinterface.h"   /* STACK_TOP = vm_top - 128 */

/* The range [a, a+n) is valid for the stack: data memory only, the stack must not reach above STACK_TOP (receive buffer).
 * The address comes from SP/FP, which the program can corrupt or load via RWCNTX -
 * it cannot be checked statically, so PUSH/POP/CALL/RET check it themselves.
 * The lower bound is 0: RTOS task stacks may reside in the data area. */
static inline int vm_stack_ok(uint32_t a, uint32_t n)
{
    return vm_top > 128u && a <= STACK_TOP && n <= STACK_TOP - a;
}

/* ---- INSTRUCTION MEMORY: Flash, instruction address pc == Flash[VM_FLASH_IMAGE_BASE + pc] ---- */

/* 32-bit instruction fetch (big-endian in the image).
 * There are intentionally no checks here: the invariant "PC is 4-aligned and PC < vm_ro_end"
 * is established in advance rather than on every step:
 *   - with VM_VERIFY_ENABLE=1, vm_verify_image() checks at load time all targets of relative
 *     jumps and that execution cannot run past the end of the code;
 *   - with VM_VERIFY_ENABLE=0, the execution loop checks PC and the opcode itself (VM/src/vm_run.c);
 *   - instructions where PC is taken from a register/memory (JMP, RET, RWCNTX) check
 *     the new value themselves via vm_pc_ok(). */
static inline uint32_t vm_fetch(uint32_t pc)
{
    return __builtin_bswap32(
        *(const uint32_t *)(VM_FLASH_IMAGE_BASE + pc));
}

/* Opcode (high byte of the word) of the instruction at address pc. It must be read from INSTRUCTION MEMORY,
 * not through memory[]: memory[] is data. Call only after vm_pc_ok(pc). */
static inline uint8_t vm_code_opcode(uint32_t pc)
{
    return *(const uint8_t *)(VM_FLASH_IMAGE_BASE + pc);
}

/* Valid PC value: 4-aligned and inside the code (Flash, [0, vm_ro_end)).
 * Used ONLY where PC cannot be checked statically. */
static inline int vm_pc_ok(uint32_t pc)
{
    return (pc & 3u) == 0u && pc < vm_ro_end;
}

/* Absolute data address hard-coded in an instruction (LDRI/SDRI/ANDM/...): with VM_VERIFY_ENABLE=1
 * it is verified statically and no runtime check is needed; with 0 it is checked here. */
#if VM_VERIFY_ENABLE
#define VM_IMM_RD_OK(a, n)   (1)
#define VM_IMM_WR_OK(a, n)   (1)
#else
#define VM_IMM_RD_OK(a, n)   mem_rd_ok((a), (n))
#define VM_IMM_WR_OK(a, n)   mem_wr_ok((a), (n))
#endif

/* Bind the RAM window to linker symbols (idempotent) */
void vm_ram_init(void);

/* Image fields (META / header), single definition:
 *   image_size = ro_end + data_size: code + initial data contents (.const/.data), as stored in Flash;
 *   ro_end     = size of the code (instruction memory), multiple of 4; the image data starts at this offset;
 *   ram_need   = size of the program data in data memory in BYTES (from address 0), including .bss.
 *                This is a size, not an address. Compiler: App.java (ram_need = dataregion.EndAddress()).
 * Data memory: vm_ram[0 .. data_size) = image[ro_end .. image_size), vm_ram[data_size .. ram_need) = 0
 * (.bss), and above that is free space for the stack. data_size = image_size - ro_end.
 * vm_ram_required() validates ram_need and returns the resulting data size (multiple of 4, not less than
 * data_size) in *bytes. 0 - ok; 3 - inconsistent parameters; 4 - does not fit in the VM RAM
 * (taking into account VM_MIN_FREE for the stack and the 128-byte receive buffer). */
uint8_t vm_ram_required(uint32_t image_size, uint32_t ro_end, uint32_t ram_need, uint32_t *bytes);

/* Load the image from Flash: returns 0 on success (see CPU.c). The code stays in Flash,
 * data memory (vm_ram) is filled from the image and zeroed.
 * Codes: 1 no image/header, 2 CRC, 3 code|data boundary, 4 not enough RAM,
 *       5 (VM_LOAD_VERIFY) the image failed static verification, details in g_vm_verify_err. */
#define VM_LOAD_VERIFY 5u
uint8_t vm_load_image(void);

#endif
