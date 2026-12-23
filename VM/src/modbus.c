#include "wia_vm.h"
#include "connectinterface.h"

extern uint16_t HW_CRC16_Modbus(const uint8_t *, uint32_t);
extern int      uart_send_buf(const char *buf, int len);

/* Register byte order on the wire.
 * The VM stores multi-byte values with the most significant byte at the lowest address
 * (big-endian, see LDR/LDW/SDR/SDW), so by default memory bytes
 * are sent on the wire as-is: register = mem[2N]<<8 | mem[2N+1], and a dword
 * is read as two registers, high word first (standard Modbus order).
 * 1: register = little-endian value from memory (for data written
 *    directly from C rather than by the VM). */

#ifndef MODBUS_REG_LE
#define MODBUS_REG_LE 0
#endif

/* Upper write boundary: the tail of RAM (WIA RX buffer) is protected.
 * Computed without overflow: when the VM is empty (vm_top == 0), nothing can be written. */

static inline uint32_t modbus_wr_limit(void)
{
    return (vm_top > 128u) ? (vm_top - 128u) : 0u;
}

/* Range [a, a+n) is writable: data memory (zero-based addresses), excluding the RX buffer tail.
 * Code in Flash is not mapped to data memory, so it does not need separate protection. */

static inline int modbus_wr_ok(uint32_t a, uint32_t n)
{
    const uint32_t lim = modbus_wr_limit();
    return a < lim && n <= lim - a;
}

/* TX buffer shared by the slave replies and the master requests (saves 256 bytes of RAM) */
static uint8_t mb_buf[256];

/* ================================================================
 *  Modbus RTU handler (03/04 - read, 06/16 - write)
 *  Register address N -> VM memory bytes [N*2] and [N*2 + 1].
 *  On the wire, registers are transmitted high byte first (Modbus standard);
 *  in-memory byte order is defined by MODBUS_REG_LE (see above; defaults to big-endian as in the VM).
 *  Writing is permitted only to VM data RAM.
 * ================================================================ */

void handle_modbus_rtu(const uint8_t *f, uint16_t len)
{
    uint8_t  addr = *(f + 0);
    uint8_t  func = *(f + 1);
    uint8_t *const tx = mb_buf;   /* shared with the master (both run in the VM context, never at once) */
    uint16_t tx_len = 0;

/* Process broadcast requests (address 0) for writes only and do not reply */

    uint8_t is_broadcast = (addr == 0u);

    switch (func)
    {
        /* 0x03: Read Holding Registers / 0x04: Read Input Registers */
        case 0x03u:
        case 0x04u:
        {
            if (is_broadcast || len != 8u) return;

            uint16_t reg_addr  = ((uint16_t)(*(f + 2)) << 8) | *(f + 3);
            uint16_t reg_cnt   = ((uint16_t)(*(f + 4)) << 8) | *(f + 5);
            uint32_t byte_addr = (uint32_t)reg_addr * 2u;

            if (reg_cnt == 0u || reg_cnt > 125u || !mem_rd_ok(byte_addr, reg_cnt * 2u)) {
                *(tx + 0) = addr;
                *(tx + 1) = func | 0x80u;
                *(tx + 2) = 0x02u; /* Exception: Illegal Data Address */
                tx_len = 3u;
            } else {
                *(tx + 0) = addr;
                *(tx + 1) = func;
                *(tx + 2) = (uint8_t)(reg_cnt * 2u);
                for (uint16_t i = 0; i < reg_cnt; i++) {
                    const uint8_t b0 = mem_rd8(byte_addr + i * 2u);
                    const uint8_t b1 = mem_rd8(byte_addr + i * 2u + 1u);
#if MODBUS_REG_LE
                    *(tx + 3u + i * 2u) = b1;   /* register high byte */
                    *(tx + 4u + i * 2u) = b0;   /* register low byte */

#else
                    *(tx + 3u + i * 2u) = b0;
                    *(tx + 4u + i * 2u) = b1;
#endif
                }
                tx_len = 3u + reg_cnt * 2u;
            }
            break;
        }

        /* 0x06: Write Single Register */
        case 0x06u:
        {
            if (len != 8u) return;

            uint16_t reg_addr  = ((uint16_t)(*(f + 2)) << 8) | *(f + 3);
            uint32_t byte_addr = (uint32_t)reg_addr * 2u;

/* Protect data memory tail (PROG_SIZE); code in Flash is inaccessible by design */

            if (!modbus_wr_ok(byte_addr, 2u)) {
                if (is_broadcast) return;
                *(tx + 0) = addr;
                *(tx + 1) = func | 0x80u;
                *(tx + 2) = 0x02u;/* Exception: Illegal Data Address */

                tx_len = 3u;
            } else {
#if MODBUS_REG_LE
                *(memory + byte_addr)      = *(f + 5); /* low byte -> lower address */

                *(memory + byte_addr + 1u) = *(f + 4);
#else
                *(memory + byte_addr)      = *(f + 4);
                *(memory + byte_addr + 1u) = *(f + 5);
#endif

                if (is_broadcast) return;
                /* Response to 0x06 is an echo of the first 6 bytes of the request */

                for (uint16_t i = 0; i < 6u; i++) *(tx + i) = *(f + i);
                tx_len = 6u;
            }
            break;
        }

        /* 0x10: Write Multiple Registers */
        case 0x10u:
        {
            if (len < 9u) return;

            uint16_t reg_addr  = ((uint16_t)(*(f + 2)) << 8) | *(f + 3);
            uint16_t reg_cnt   = ((uint16_t)(*(f + 4)) << 8) | *(f + 5);
            uint8_t  byte_cnt  = *(f + 6);
            uint32_t byte_addr = (uint32_t)reg_addr * 2u;

            if (reg_cnt == 0u || reg_cnt > 123u || byte_cnt != reg_cnt * 2u || len != (9u + byte_cnt)) {
                if (is_broadcast) return;
                *(tx + 0) = addr;
                *(tx + 1) = func | 0x80u;
                *(tx + 2) = 0x03u; /* Exception: Illegal Data Value */
                tx_len = 3u;
            } else if (!modbus_wr_ok(byte_addr, byte_cnt)) {
                if (is_broadcast) return;
                *(tx + 0) = addr;
                *(tx + 1) = func | 0x80u;
                *(tx + 2) = 0x02u; /* Exception: Illegal Data Address */
                tx_len = 3u;
            } else {
                for (uint16_t i = 0; i < reg_cnt; i++) {
                    const uint8_t hi = *(f + 7u + i * 2u);
                    const uint8_t lo = *(f + 8u + i * 2u);
#if MODBUS_REG_LE
                    *(memory + byte_addr + i * 2u)      = lo;
                    *(memory + byte_addr + i * 2u + 1u) = hi;
#else
                    *(memory + byte_addr + i * 2u)      = hi;
                    *(memory + byte_addr + i * 2u + 1u) = lo;
#endif
                }
                if (is_broadcast) return;
                for (uint16_t i = 0; i < 6u; i++) *(tx + i) = *(f + i);
                tx_len = 6u;
            }
            break;
        }

        default:
        {
            if (is_broadcast) return;
            *(tx + 0) = addr;
            *(tx + 1) = func | 0x80u;
            *(tx + 2) = 0x01u; /* Exception: Illegal Function */
            tx_len = 3u;
            break;
        }
    }
/* Append Modbus CRC16 and transmit */

    uint16_t crc = HW_CRC16_Modbus(tx, tx_len);
    *(tx + tx_len) = (uint8_t)(crc & 0xFFu);
    tx_len++;
    *(tx + tx_len) = (uint8_t)(crc >> 8);
    tx_len++;

    uart_send_buf((const char *)tx, tx_len);
}

/* ================================================================
 *  Modbus RTU MASTER: EXTFN 61 (write registers of a remote slave) and 62 (status)
 *  Uses the same UART. Replies are recognised in Uart_Tick1ms() by the slave address
 *  of the pending request, so the slave part never sees them. A request to our own
 *  address is refused: the echo of a write reply would look like a write request to us.
 *  Slave addresses >= 0xAA are refused too (that range belongs to the WIA protocol).
 * ================================================================ */

#ifndef MB_MASTER_TIMEOUT_MS
#define MB_MASTER_TIMEOUT_MS 500u
#endif

enum { MBM_IDLE = 0, MBM_WAIT = 1, MBM_OK = 2, MBM_EXC = 3, MBM_TIMEOUT = 4, MBM_BADRSP = 5 };

static volatile uint8_t  mbm_state;
static volatile uint8_t  mbm_exc;
static volatile uint32_t mbm_t0;
static uint8_t  mbm_slave, mbm_func;
static uint16_t mbm_reg, mbm_arg;     /* arg: register count (FC16) or written value (FC06) */

static uint32_t mb_master_write(uint32_t pack, uint32_t reg, uint32_t ptr)
{
    const uint32_t slave = pack & 0xFFu;
    const uint32_t cnt   = (pack >> 8) & 0xFFFFu;

    if (reg > 0xFFFFu || cnt == 0u || cnt > 123u || (pack >> 24) != 0u) return 1u;
    if (slave >= PROTO_VM_MIN_OP || slave == MODBUS_SLAVE_ADDR) return 3u;
    if (mbm_state == MBM_WAIT || Uart_RxBusy()) return 2u;
    if (!mem_rd_ok(ptr, cnt * 2u)) return 4u;

    uint16_t n = 0;
    mb_buf[n++] = (uint8_t)slave;
    mb_buf[n++] = (cnt == 1u) ? 0x06u : 0x10u;
    mb_buf[n++] = (uint8_t)(reg >> 8);
    mb_buf[n++] = (uint8_t)reg;
    if (cnt > 1u) {
        mb_buf[n++] = (uint8_t)(cnt >> 8);
        mb_buf[n++] = (uint8_t)cnt;
        mb_buf[n++] = (uint8_t)(cnt * 2u);
    }
    for (uint32_t i = 0; i < cnt; i++) {
        const uint8_t b0 = mem_rd8(ptr + i * 2u);
        const uint8_t b1 = mem_rd8(ptr + i * 2u + 1u);
#if MODBUS_REG_LE
        mb_buf[n++] = b1; mb_buf[n++] = b0;
#else
        mb_buf[n++] = b0; mb_buf[n++] = b1;
#endif
    }
    const uint16_t crc = HW_CRC16_Modbus(mb_buf, n);
    mb_buf[n++] = (uint8_t)(crc & 0xFFu);
    mb_buf[n++] = (uint8_t)(crc >> 8);

    mbm_slave = (uint8_t)slave;
    mbm_func  = mb_buf[1];
    mbm_reg   = (uint16_t)reg;
    mbm_arg   = (cnt == 1u) ? (uint16_t)(((uint16_t)mb_buf[4] << 8) | mb_buf[5]) : (uint16_t)cnt;
    mbm_exc   = 0;

    const uint32_t irq = Port_IrqSave();
    mbm_t0    = cpu.Time;
    mbm_state = (slave == 0u) ? MBM_OK : MBM_WAIT;      /* broadcast: no reply */
    Port_IrqRestore(irq);

    if (uart_send_buf((const char *)mb_buf, (int)n) != 0) {
        mbm_state = MBM_IDLE;
        return 5u;
    }
    mbm_t0 = cpu.Time;                                   /* the timeout counts from the end of transmission */
    return 0u;
}

void ExtfnModbus(uint8_t code)
{
    REGISTER *a = &cpu.R[OP_A5];
    if (code == EXT_MB_WRITE)
        a->ui = mb_master_write(a->ui, cpu.R[OP_B5].ui, cpu.R[OP_C5].ui);
    else
        a->ui = (uint32_t)mbm_state | ((uint32_t)mbm_exc << 8);
}

/* Called from Uart_Tick1ms (tick context) when a frame with first byte < 0xAA ended by the gap */
int mb_master_on_frame(const uint8_t *f, uint16_t len)
{
    if (mbm_state != MBM_WAIT || len < 5u || f[0] != mbm_slave) return 0;

    if (HW_CRC16_Modbus(f, (uint32_t)len - 2u) != (uint16_t)(((uint16_t)f[len - 1u] << 8) | f[len - 2u])) {
        mbm_state = MBM_BADRSP;
    } else if (f[1] == mbm_func && len == 8u && f[2] == (uint8_t)(mbm_reg >> 8) && f[3] == (uint8_t)mbm_reg &&
               f[4] == (uint8_t)(mbm_arg >> 8) && f[5] == (uint8_t)mbm_arg) {
        mbm_state = MBM_OK;
    } else if (f[1] == (uint8_t)(mbm_func | 0x80u) && len == 5u) {
        mbm_exc = f[2];
        mbm_state = MBM_EXC;
    } else {
        mbm_state = MBM_BADRSP;
    }
    return 1;
}

void mb_master_tick(void)
{
    if (mbm_state == MBM_WAIT && (uint32_t)(cpu.Time - mbm_t0) >= MB_MASTER_TIMEOUT_MS)
        mbm_state = MBM_TIMEOUT;
}
