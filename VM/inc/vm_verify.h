#ifndef VM_VERIFY_H
#define VM_VERIFY_H

#include <stdint.h>

/* Whether static verification is enabled when an image is loaded.
 *   1 - vm_verify_image() verifies the image; there are no runtime checks of absolute
 *       addresses or PC (fast).
 *   0 - verification is skipped (return VM_VERIFY_OK), and safety is provided by runtime
 *       checks inside the instructions and in the execution loop (slower, but any error
 *       -> MODEERROR rather than a HardFault).
 * Can be overridden with a compiler flag: -DVM_VERIFY_ENABLE=1 */
#ifndef VM_VERIFY_ENABLE
#define VM_VERIFY_ENABLE 0
#endif

/* ------------------------------------------------------------------
 *  Static verification of a VM program image (once, at load time).
 *
 *  The address spaces are SEPARATE (Harvard scheme):
 *    instruction memory - Flash, bytes [0, ro_end); addressed only by PC;
 *    data memory        - virtual RAM, addresses [0, top); program data starts at address 0.
 *
 *  Idea: the code resides in Flash, [0, ro_end) contains only instructions, and the
 *  image is protected by a CRC and does not change while running. So everything that is
 *  hard-coded as a constant in an instruction (jump targets, absolute data addresses)
 *  can be checked once before startup instead of on every execution.
 *
 *  What is checked statically (no runtime checks are needed for these afterwards):
 *    - the opcode is known (a handler exists);
 *    - the targets of JMPI/CALL/JTRUE/JFLSE/JISBIT/JNOBIT/JISMSK/JNEQL/JGRE/JGEQ/JLEQ
 *      fall within [0, ro_end);
 *    - an instruction after which execution continues (PC += 4) is not the last one in
 *      the image: PC cannot "run off" the end of the code;
 *    - the absolute addresses of LDRI/LDWI/LDBI, ANDM/NANDM/ORM/XORM/ADDM/SUBM/MULM/DIVM
 *      lie in data memory [0, top); SDRI/SDWI/SDBI write only to program data [0, data_end);
 *    - no instruction writes to R9 (PC) as to an ordinary register: otherwise PC could be
 *      corrupted bypassing the jump checks;
 *    - MODE: the state number exists in the state table;
 *    - RWCNTX: register indices and addresses given as constants.
 *
 *  What cannot be checked statically (the address comes from a register/stack) and
 *  remains a check inside the instruction itself: JMP, RET, RWCNTX(GET),
 *  LDR/LDW/LDB, SDR/SDW/SDB, MOVARR, as well as PUSH/POP/CALL (stack).
 * ------------------------------------------------------------------ */

enum {
    VM_VERIFY_OK            = 0,
    VM_VERIFY_BAD_ARGS      = 1,  /* ro_end == 0 / not a multiple of 4 / data_end,top out of order */
    VM_VERIFY_BAD_OPCODE    = 2,  /* no handler for the opcode                                     */
    VM_VERIFY_BAD_BRANCH    = 3,  /* jump target outside [0, ro_end)                               */
    VM_VERIFY_FALL_OFF_END  = 4,  /* after the instruction, execution runs past the end of code    */
    VM_VERIFY_BAD_DATA_ADDR = 5,  /* absolute data address outside the allowed area                */
    VM_VERIFY_WRITES_PC     = 6,  /* the instruction writes to R9 (PC)                             */
    VM_VERIFY_BAD_MODE      = 7,  /* MODE: no such state                                           */
    VM_VERIFY_BAD_CONTEXT   = 8   /* RWCNTX: bad register index or address                         */
};

typedef struct {
    uint8_t  code;   /* VM_VERIFY_*                           */
    uint32_t pc;     /* address of the first bad instruction  */
    uint32_t word;   /* its 32-bit word                       */
} vm_verify_err_t;

/* code      - start of the image in Flash (instruction address a <-> code[a]), big-endian words
 * ro_end    - size of the code (instruction memory) in bytes, a multiple of 4
 * data_end  - size of program data in data memory = ram_need (.const+.data+.bss), addresses [0, data_end).
 *             Static WRITES are allowed only there: the stack and the receive buffer are not
 *             accessible to SDRI/SDWI/SDBI
 * top       - size of the virtual RAM (vm_top), the first inaccessible data address; reads - [0, top)
 * handlers  - handler table with 256 entries (NULL = opcode forbidden)
 * states    - VM state table, n_states - its size (for MODE)
 * err       - may be NULL
 * Returns: VM_VERIFY_OK or an error code. The verification is not allowed to "pass silently":
 * any parameter or code error returns a non-zero code. */
uint8_t vm_verify_image(const uint8_t *code, uint32_t ro_end, uint32_t data_end, uint32_t top,
                        void (* const *handlers)(void),
                        void * const *states, uint32_t n_states,
                        vm_verify_err_t *err);

/* Last verification error (for the debugger/diagnostics, like g_flash_stage) */
extern vm_verify_err_t g_vm_verify_err;

#endif
