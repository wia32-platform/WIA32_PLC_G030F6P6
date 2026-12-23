#include "vm_verify.h"
#include "CommandsTable.h"/* opcodes and state numbers only, with no MCU dependencies */

vm_verify_err_t g_vm_verify_err;

/* Instruction fields. Bit shifts MUST match staticshiftconst.h
 * (RA4bit=20, RA5bit=19, RB5bit=14, SLDIncrement=13, SLDDecrement=12). */

#define W_OP(w)    ((uint8_t)((w) >> 24))
#define W_A4(w)    (((w) >> 20) & 0xFu)
#define W_A5(w)    (((w) >> 19) & 0x1Fu)
#define W_B5(w)    (((w) >> 14) & 0x1Fu)
#define W_IMM20(w) ((w) & 0xFFFFFu)
#define W_IMM24(w) ((w) & 0xFFFFFFu)
#define W_INC(w)   (((w) >> 13) & 1u)
#define W_DEC(w)   (((w) >> 12) & 1u)

#define PC_REG     9u           /* cpu.R[9] == PC */
#define N_REGS     32u          /* size cpu.R[] */

/* ---- relative jumps: same fields as in VirtualJump.c / CALL ---- */

static int branch_target(uint8_t op, uint32_t w, uint32_t pc, uint32_t *tgt)
{
    uint32_t neg, mag;
    switch (op) {
    case JMPI_: case CALL_:                   /* sign: bit 23, magnitude: 23 bits */

        neg = (w >> 23) & 1u; mag = w & 0x7FFFFFu; break;
    case JTRUE_: case JFLSE_:                  /* sign: bit 19, magnitude: 18 bits */
        neg = (w >> 19) & 1u; mag = w & 0x3FFFFu;  break;
    case JISBIT_: case JNOBIT_:                /* sign: bit 14, magnitude: 14 bits */
        neg = (w >> 14) & 1u; mag = w & 0x3FFFu;   break;
    case JISMSK_: case JNEQL_: case JGRE_: case JGREF_:
    case JGEQ_:   case JGEQF_: case JLEQ_: case JLEQF_:   /* sign: bit 15, magnitude: 15 bits */

        neg = (w >> 15) & 1u; mag = w & 0x7FFFu;   break;
    default:
        return 0;
    }
    *tgt = neg ? (pc - (mag << 2)) : (pc + (mag << 2));/* unsigned arithmetic: underflow wraps around to a huge value */

    return 1;
}

/* Unconditional control transfers: there is no sequential next instruction */

static int is_terminal(uint8_t op)
{
    return op == JMPI_ || op == JMP_ || op == RET_;
}

/* Registers written by the instruction (result or updated base register).
 * Returns the number of written registers (0..2), with their indices stored in r[]. */

static int written_regs(uint8_t op, uint32_t w, uint32_t r[2])
{
    switch (op) {
/* destination - 5-bit field A */

    case LDR_: case LDW_: case LDB_:
        r[0] = W_A5(w);
    if (W_INC(w) || W_DEC(w)) { r[1] = W_B5(w); return 2; }   /* post-increment of the base */
        return 1;
    case LDPHY_:
    case AND_: case ANDI_: case OR_: case ORI_: case XOR_: case XORI_: case NOT_:
    case SHL_: case SHLI_: case SHR_: case SHRI_: case SAR_: case SARI_:
    case SBIT_: case CBIT_: case RBIT_:
    case ADD_: case ADDI_: case SUB_: case SUBI_:
    case MUL_: case MULI_: case DIV_: case DIVI_:
    case ADDF_: case SUBF_: case MULF_: case DIVF_: case MOVRF_:
    case MOV_: case MOVI_: case POP_:
        r[0] = W_A5(w); return 1;
    /* destination - 4-bit field A */
    case ADDRH_: case ADDRL_: case LDRI_: case LDWI_: case LDBI_:
    case ANDM_: case NANDM_: case ORM_: case XORM_:
    case ADDM_: case SUBM_: case MULM_: case DIVM_:
    case ADDFI_: case SUBFI_: case MULFI_: case DIVFI_: case ADDFM_: case SUBFM_:
    case MULFM_: case DIVFM_: case MOVIF_: case MOVF_:
        r[0] = W_A4(w); return 1;
/* A - address register; modified on post-increment */

    case SDR_: case SDW_: case SDB_:
        if (W_INC(w) || W_DEC(w)) { r[0] = W_A5(w); return 1; }
        return 0;
    case MOVFR_:
        r[0] = W_B5(w); return 1;
    default:
        return 0;
    }
}

static uint8_t fail(vm_verify_err_t *err, uint8_t code, uint32_t pc, uint32_t w)
{
    g_vm_verify_err.code = code;
    g_vm_verify_err.pc   = pc;
    g_vm_verify_err.word = w;
    if (err) *err = g_vm_verify_err;
    return code;
}

/* range [a, a+n) is readable: data memory [0, top) */
static int rd_ok(uint32_t a, uint32_t n, uint32_t top)
{
    return a < top && n <= top - a;
}

/* range [a, a+n) is statically writable: program data only [0, data_end) */

static int wr_ok(uint32_t a, uint32_t n, uint32_t data_end)
{
    return a < data_end && n <= data_end - a;
}

uint8_t vm_verify_image(const uint8_t *code, uint32_t ro_end, uint32_t data_end, uint32_t top,
                        void (* const *handlers)(void),
                        void * const *states, uint32_t n_states,
                        vm_verify_err_t *err)
{
    g_vm_verify_err.code = VM_VERIFY_OK;
    g_vm_verify_err.pc   = 0u;
    g_vm_verify_err.word = 0u;

    if (err) *err = g_vm_verify_err;
    if (!VM_VERIFY_ENABLE)          /* verification is disabled via VM_VERIFY_ENABLE (see vm_verify.h) */
        return VM_VERIFY_OK;

    /* ro_end - code size (instruction memory), top/data_end - data memory: address spaces are independent */
    if (!code || !handlers || ro_end == 0u || (ro_end & 3u) ||
        top == 0u || data_end > top)
        return fail(err, VM_VERIFY_BAD_ARGS, 0u, 0u);

    for (uint32_t pc = 0u; pc < ro_end; pc += 4u)
    {
        /* big-endian word, same as in vm_fetch() */

        const uint32_t w = ((uint32_t)code[pc]     << 24) |
                           ((uint32_t)code[pc + 1] << 16) |
                           ((uint32_t)code[pc + 2] <<  8) |
                           ((uint32_t)code[pc + 3]);
        const uint8_t op = W_OP(w);

        if (handlers[op] == 0)
            return fail(err, VM_VERIFY_BAD_OPCODE, pc, w);
        /* ---- 1. relative branches ---- */
        uint32_t tgt;
        if (branch_target(op, w, pc, &tgt) && tgt >= ro_end)   /* tgt is a multiple of 4: pc and offset<<2 are multiples of 4 */

            return fail(err, VM_VERIFY_BAD_BRANCH, pc, w);

/* ---- 2. absolute data addresses ---- */

        {
            uint32_t n_bytes = 0u; /* 0 - instruction does not access memory via an immediate constant */

            int      is_wr   = 0;
            switch (op) {
            case LDRI_: n_bytes = 4u; break;
            case LDWI_: n_bytes = 2u; break;
            case LDBI_:
            case ANDM_: case NANDM_: case ORM_: case XORM_:
            case ADDM_: case SUBM_: case MULM_: case DIVM_:
                        n_bytes = 1u; break;
            case SDRI_: n_bytes = 4u; is_wr = 1; break;
            case SDWI_: n_bytes = 2u; is_wr = 1; break;
            case SDBI_: n_bytes = 1u; is_wr = 1; break;
            default: break;
            }
            if (n_bytes != 0u) {
                const uint32_t a = W_IMM20(w);
                const int ok = is_wr ? wr_ok(a, n_bytes, data_end) : rd_ok(a, n_bytes, top);
                if (!ok)
                    return fail(err, VM_VERIFY_BAD_DATA_ADDR, pc, w);
            }
        }

/* ---- 3. writing to PC as a general-purpose register ---- */

        uint32_t wr[2];
        const int nw = written_regs(op, w, wr);
        for (int i = 0; i < nw; i++)
            if (wr[i] == PC_REG)
                return fail(err, VM_VERIFY_WRITES_PC, pc, w);

        /* ---- 4. MODE and RWCNTX ---- */

        if (op == MODE_) {
            const uint32_t st = W_IMM24(w);
            if (st >= n_states || states == 0 || states[st] == 0 || st == MODEPREEMPTWAIT_)
                return fail(err, VM_VERIFY_BAD_MODE, pc, w);
        }
        else if (op == RWCNTX_) {
            const uint32_t kind = W_A4(w);
            const uint32_t m    = W_IMM20(w);
            switch (kind) {
            case GET_CONTEXT_FROM_MEMORY:/* m > 64 - pointer address in memory, otherwise register number */

                if (m > 64u) { if (!rd_ok(m, 4u, top)) return fail(err, VM_VERIFY_BAD_CONTEXT, pc, w); }
                else if (m >= N_REGS)                                           return fail(err, VM_VERIFY_BAD_CONTEXT, pc, w);
                break;
            case SET_CONTEXT_TO_MEMORY:/* m > 60 - address, otherwise register number */

                if (m > 60u) { if (!rd_ok(m, 4u, top)) return fail(err, VM_VERIFY_BAD_CONTEXT, pc, w); }
                else if (m >= N_REGS)                                           return fail(err, VM_VERIFY_BAD_CONTEXT, pc, w);
                break;
            case GETSTATUS:/* R[m] = CodeStatus: requires an actual register, not PC */

                if (m >= N_REGS || m == PC_REG)                                 return fail(err, VM_VERIFY_BAD_CONTEXT, pc, w);
                break;
            case SETSTATUS:
            case PSHR:
            case POPR:
                break;
            default:                                                            /* unknown sub-command */
                return fail(err, VM_VERIFY_BAD_CONTEXT, pc, w);
            }
        }

/* ---- 5. execution fallthrough must not go past the end of code ---- */

        if (!is_terminal(op) && pc + 4u >= ro_end)
            return fail(err, VM_VERIFY_FALL_OFF_END, pc, w);
    }

    g_vm_verify_err.code = VM_VERIFY_OK;
    g_vm_verify_err.pc   = 0u;
    g_vm_verify_err.word = 0u;
    if (err) *err = g_vm_verify_err;
    return VM_VERIFY_OK;
}
