#include "wia_vm.h"

/*
 * RegisterWideImmediate
 * | opcode | register | immediate value |
 * |31    24|23      20|19              0|
 */

void ADDRH(void)
{
    cpu.R[OP_A].ui = IMMVAL20BIT;
    PC += 4;
}

void ADDRL(void)
{
    cpu.R[OP_A].ui = IMMVAL20BIT;
    PC += 4;
}

/*
 * RR5bitImmediate group
 * LDR LDW LDB
 * SDR SDW SDB
 *
 * | opcode | register | register  | SLIncrement | SLDecrement | immediate value |
 * |31    24|23      19|18       14|      13     |      12     |11              0|
 */

void LDR(void)
{
    uint32_t offset = (SLIncrement || SLDecrement) ? 0 : IMMVAL12BIT;
    uint32_t addr = offset + cpu.R[OP_B5].ui;

    if (mem_rd_ok(addr, 4u))
    {
        cpu.R[OP_A5].b[3] = mem_rd8(addr);
        cpu.R[OP_A5].b[2] = mem_rd8(addr + 1);
        cpu.R[OP_A5].b[1] = mem_rd8(addr + 2);
        cpu.R[OP_A5].b[0] = mem_rd8(addr + 3);

        if (SLIncrement)       { cpu.R[OP_B5].ui += IMMVAL12BIT; }
        else if (SLDecrement)  { cpu.R[OP_B5].ui -= IMMVAL12BIT; }
        PC += 4;
    }
    else
    {
        cpu.State = MODEERROR_;
    }
}

void LDW(void)
{
    uint32_t offset = (SLIncrement || SLDecrement) ? 0 : IMMVAL12BIT;
    uint32_t addr = offset + cpu.R[OP_B5].ui;

    if (mem_rd_ok(addr, 2u))
    {
        cpu.R[OP_A5].b[3] = 0;
        cpu.R[OP_A5].b[2] = 0;
        cpu.R[OP_A5].b[1] = mem_rd8(addr);
        cpu.R[OP_A5].b[0] = mem_rd8(addr + 1);

        if (SLIncrement)       { cpu.R[OP_B5].ui += IMMVAL12BIT; }
        else if (SLDecrement)  { cpu.R[OP_B5].ui -= IMMVAL12BIT; }
        PC += 4;
    }
    else
    {
        cpu.State = MODEERROR_;
    }
}

void LDB(void)
{
    uint32_t offset = (SLIncrement || SLDecrement) ? 0 : IMMVAL12BIT;
    uint32_t addr = offset + cpu.R[OP_B5].ui;

    if (mem_rd_ok(addr, 1u))
    {
        cpu.R[OP_A5].b[3] = 0;
        cpu.R[OP_A5].b[2] = 0;
        cpu.R[OP_A5].b[1] = 0;
        cpu.R[OP_A5].b[0] = mem_rd8(addr);

        if (SLIncrement)       { cpu.R[OP_B5].ui += IMMVAL12BIT; }
        else if (SLDecrement)  { cpu.R[OP_B5].ui -= IMMVAL12BIT; }
        PC += 4;
    }
    else
    {
        cpu.State = MODEERROR_;
    }
}

void SDR(void)
{
    if(PC==324)
    {
        cpu.mask=PC;
    }
    uint32_t offset = (SLIncrement || SLDecrement) ? 0 : IMMVAL12BIT;
    uint32_t addr = offset + cpu.R[OP_A5].ui;

    if (mem_wr_ok(addr, 4u))
    {
        memory[addr]     = cpu.R[OP_B5].b[3];
        memory[addr + 1] = cpu.R[OP_B5].b[2];
        memory[addr + 2] = cpu.R[OP_B5].b[1];
        memory[addr + 3] = cpu.R[OP_B5].b[0];

        if (SLIncrement)       { cpu.R[OP_A5].ui += IMMVAL12BIT; }
        else if (SLDecrement)  { cpu.R[OP_A5].ui -= IMMVAL12BIT; }
        PC += 4;
    }
    else
    {
        cpu.State = MODEERROR_;
    }
}

void SDW(void)
{
    uint32_t offset = (SLIncrement || SLDecrement) ? 0 : IMMVAL12BIT;
    uint32_t addr = offset + cpu.R[OP_A5].ui;

    if (mem_wr_ok(addr, 2u))
    {
        memory[addr]     = cpu.R[OP_B5].b[1];
        memory[addr + 1] = cpu.R[OP_B5].b[0];

        if (SLIncrement)       { cpu.R[OP_A5].ui += IMMVAL12BIT; }
        else if (SLDecrement)  { cpu.R[OP_A5].ui -= IMMVAL12BIT; }
        PC += 4;
    }
    else
    {
        cpu.State = MODEERROR_;
    }
}

void SDB(void)
{
    uint32_t offset = (SLIncrement || SLDecrement) ? 0 : IMMVAL12BIT;
    uint32_t addr = offset + cpu.R[OP_A5].ui;

    if (mem_wr_ok(addr, 1u))
    {
        memory[addr] = cpu.R[OP_B5].b[0];

        if (SLIncrement)       { cpu.R[OP_A5].ui += IMMVAL12BIT; }
        else if (SLDecrement)  { cpu.R[OP_A5].ui -= IMMVAL12BIT; }
        PC += 4;
    }
    else
    {
        cpu.State = MODEERROR_;
    }
}

/* SDPHY: writes are permitted only within the peripheral window [PORT_PHY_WR_BEGIN .. PORT_PHY_WR_END]
 * (defaults to 0x4000_0000..0x5FFF_FFFC - Cortex-M peripheral region), excluding the port's restricted
 * window [PORT_PHY_DENY_BEGIN, PORT_PHY_DENY_END) - on STM32G0, these are the Flash interface registers.
 * This prevents user code from corrupting the VM's own RAM (cpu, vm_ram), the image in Flash,
 * or the Flash controller. Windows are configured in the port's vm_port_cfg.h. Disabled via: -DVM_PHY_GUARD=0.
 * Reads (LDPHY) are permitted anywhere: R28 points to cpu.Time in RAM. */

#ifndef VM_PHY_GUARD
#define VM_PHY_GUARD 1
#endif
#ifndef PORT_PHY_WR_BEGIN
#define PORT_PHY_WR_BEGIN 0x40000000u
#endif
#ifndef PORT_PHY_WR_END
#define PORT_PHY_WR_END   0x5FFFFFFCu
#endif
static inline int phy_wr_ok(uint32_t a)
{
#if VM_PHY_GUARD
    if (a & 3u) return 0;
    if (a < PORT_PHY_WR_BEGIN || a > PORT_PHY_WR_END) return 0;
#if defined(PORT_PHY_DENY_BEGIN) && defined(PORT_PHY_DENY_END)
    if (a >= PORT_PHY_DENY_BEGIN && a < PORT_PHY_DENY_END) return 0;
#endif
    return 1;
#else
    (void)a; return 1;
#endif
}

void LDPHY(void)
{
    cpu.R[OP_A5].ui = (*(volatile uint32_t *)cpu.R[OP_B5].ui);
    PC += 4;
}

void SDPHY(void)
{
    const uint32_t a = cpu.R[OP_A5].ui;
    if (!phy_wr_ok(a)) { cpu.State = MODEERROR_; return; }
    (*(volatile uint32_t *)a) = cpu.R[OP_B5].ui;
    PC += 4;
}

/*
 * RegisterWideImmediate (Absolute addressing)
 * | opcode | register | immediate value |
 * |31    24|23      20|19              0|
 */

/* LDRI/LDWI/LDBI/SDRI/SDWI/SDBI: the address in DATA MEMORY is specified as an immediate constant in the instruction.
 * With VM_VERIFY_ENABLE=1, bounds are checked once in vm_verify_image() (reads: [0, vm_top),
 * writes: [0, vm_data_end)) and no runtime checks are performed. With VM_VERIFY_ENABLE=0, the address is checked
 * right here via VM_IMM_RD_OK/VM_IMM_WR_OK - going out of data memory bounds triggers MODEERROR. */

void LDRI(void)
{
    const uint32_t address20 = IMMVAL20BIT;
    const uint32_t rA = OP_A;

    if (!VM_IMM_RD_OK(address20, 4u)) { cpu.State = MODEERROR_; return; }

    cpu.R[rA].b[3] = mem_rd8(address20);
    cpu.R[rA].b[2] = mem_rd8(address20 + 1);
    cpu.R[rA].b[1] = mem_rd8(address20 + 2);
    cpu.R[rA].b[0] = mem_rd8(address20 + 3);
    PC += 4;
}

void LDWI(void)
{
    const uint32_t address20 = IMMVAL20BIT;
    const uint32_t rA = OP_A;

    if (!VM_IMM_RD_OK(address20, 2u)) { cpu.State = MODEERROR_; return; }

    cpu.R[rA].b[3] = 0;
    cpu.R[rA].b[2] = 0;
    cpu.R[rA].b[1] = mem_rd8(address20);
    cpu.R[rA].b[0] = mem_rd8(address20 + 1);
    PC += 4;
}

void LDBI(void)
{
    const uint32_t address20 = IMMVAL20BIT;
    const uint32_t rA = OP_A;

    if (!VM_IMM_RD_OK(address20, 1u)) { cpu.State = MODEERROR_; return; }

    cpu.R[rA].b[3] = 0;
    cpu.R[rA].b[2] = 0;
    cpu.R[rA].b[1] = 0;
    cpu.R[rA].b[0] = mem_rd8(address20);
    PC += 4;
}

void SDRI(void)
{
    const uint32_t address20 = IMMVAL20BIT;
    const uint32_t rA = OP_A;

    if (!VM_IMM_WR_OK(address20, 4u)) { cpu.State = MODEERROR_; return; }

    memory[address20]     = cpu.R[rA].b[3];
    memory[address20 + 1] = cpu.R[rA].b[2];
    memory[address20 + 2] = cpu.R[rA].b[1];
    memory[address20 + 3] = cpu.R[rA].b[0];
    PC += 4;
}

void SDWI(void)
{
    const uint32_t address20 = IMMVAL20BIT;
    const uint32_t rA = OP_A;

    if (!VM_IMM_WR_OK(address20, 2u)) { cpu.State = MODEERROR_; return; }

    memory[address20]     = cpu.R[rA].b[1];
    memory[address20 + 1] = cpu.R[rA].b[0];
    PC += 4;
}

void SDBI(void)
{
    const uint32_t address20 = IMMVAL20BIT;

    if (!VM_IMM_WR_OK(address20, 1u)) { cpu.State = MODEERROR_; return; }

    memory[address20] = cpu.R[OP_A].b[0];
    PC += 4;
}
