#include "wia_vm.h"
#include "vm_verify.h"
#include "connectinterface.h"

extern uint16_t HW_CRC16_Modbus(const uint8_t *, uint32_t);
extern void initSystem(void);

/* ---------------------------------------------------------------
 *  Operation codes (must match PacketService.java)
 * --------------------------------------------------------------- */
#ifndef OP_PROGRAM
#define OP_PROGRAM      0xFFu   /* firmware flashing */
#endif
#ifndef OP_PROGRAM_META
#define OP_PROGRAM_META 0xFEu    /* firmware metadata (image size), first frame of the session */
#endif
#ifndef OP_REQ_VAR
#define OP_REQ_VAR      0xDDu   /* VM memory range read request (online mode) */
#endif
#ifndef OP_SET_VAR
#define OP_SET_VAR      0xEEu  /* write bytes to VM memory by address (online mode) */
#endif
#ifndef OP_ERASE
#define OP_ERASE        0xF0u   /* erase the program image from Flash (virtual firmware wipe) */
#endif
#define RSP_DATA        0xDDu   /* code after ACK: followed by a 64-byte data frame */
#ifndef OP_DEBUG
#define OP_DEBUG        0xAAu  /* symbol map / debug data */
#endif
/* OP_STEP = 0xBB, OP_BREAKPOINT = 0xCC, OP_REQ_VAR = 0xDD - VM messages */

/* ---------------------------------------------------------------
 *  Response and error codes
 * --------------------------------------------------------------- */
#ifndef RSP_ACK
#define RSP_ACK         0x06u
#endif
#ifndef RSP_NACK
#define RSP_NACK        0x15u
#endif

#ifndef ERR_NONE
#define ERR_NONE        0x00u
#endif
#ifndef ERR_CRC
#define ERR_CRC         0x01u
#endif
#ifndef ERR_RANGE
#define ERR_RANGE       0x02u
#endif
#ifndef ERR_OPCODE
#define ERR_OPCODE      0x03u
#endif
#ifndef ERR_FLASH
#define ERR_FLASH       0x04u
#endif
#ifndef ERR_SESSION
#define ERR_SESSION     0x05u
#endif

/* ================================================================
 *  Frame reception state
 * ================================================================ */
#define RX_BUF_SIZE       256u
/* Inter-frame gap considered the end of a Modbus frame. 3.5 chars at 19200 ~ 2 ms;
 * tick is 1 ms, so we use 3 (actual gap 2..3 ms). Recalculate for other baud rates. */
#ifndef MODBUS_FRAME_GAP_MS
#define MODBUS_FRAME_GAP_MS 3u
#endif
#define PROTO_VM_MIN_OP   0xAAu  /* Everything >= 0xAA is custom protocol, < 0xAA is Modbus */
#ifndef MODBUS_SLAVE_ADDR
#define MODBUS_SLAVE_ADDR 1u    /* Modbus device address (1..169; 0 - broadcast) */
#endif
#if (MODBUS_SLAVE_ADDR == 0u) || (MODBUS_SLAVE_ADDR >= PROTO_VM_MIN_OP)
#error "MODBUS_SLAVE_ADDR must be in 1..0xA9: addresses >= 0xAA are reserved by the WIA protocol"
#endif

 uint8_t           rx_work[RX_BUF_SIZE];
volatile uint16_t rx_index;
volatile uint16_t rx_len;
volatile uint8_t  frame_ready;
volatile uint32_t rx_last_tick;
volatile uint32_t rx_errors;
volatile uint16_t rx_prev_state = MODERUN_;  /* VM state prior to frame reception */

/* Streaming upload buffer size. 512 bytes is a trade-off
 * between the number of Flash flushes and RAM usage. Must be a multiple of 8. */

#ifndef PROG_BUF_SIZE
#define PROG_BUF_SIZE 512u
#endif
#if (PROG_BUF_SIZE & 7u)
#error "PROG_BUF_SIZE must be a multiple of 8"
#endif

static uint8_t  prog_active;
static uint32_t prog_last_tick;
static uint32_t prog_image_size;  /* image size from META (0 = META not received) */
static uint32_t prog_ro_end;
static uint32_t prog_ram_need;

/* --- streaming upload state --- */
static uint8_t  prog_buf[PROG_BUF_SIZE]; /* partial image buffer */
static uint32_t prog_buf_len;            /* current number of bytes in the buffer */
static uint32_t prog_write_pos;          /* total bytes received so far (for sequence check) */
static uint32_t prog_flash_pos;          /* total bytes written to Flash so far (multiple of 8) */

/* ================================================================
 *  Symbol map upload state (OP_DEBUG)
 * ================================================================ */
static uint8_t  dbg_active;
static uint32_t dbg_last_tick;

int uart_send_buf(const char *buf, int len)
{
    for (int i = 0; i < len; i++)
        if (uart_send_byte((uint8_t)buf[i])) return -1;
    return 0;
}

/* ================================================================
 *  UART: reception. Called by the PORT from the RX interrupt (vm_port.h):
 *  the port reads the byte from the data register and passes it here;
 *  this layer handles platform-independent frame assembly only.
 * ================================================================ */

/* Reception error (framing / noise / overrun): incomplete frame is discarded */
void Uart_RxError(void)
{
    rx_index = 0;
    rx_errors++;
}

/* Byte d received */
void Uart_RxByte(uint8_t d)
{
    if (frame_ready)
    {
        rx_errors++;
        return;
    }

    if (rx_index < RX_BUF_SIZE)
    {
        rx_work[rx_index++] = d;
        rx_last_tick = cpu.Time;
        if (rx_work[0] >= PROTO_VM_MIN_OP && rx_index >= FRAME_SIZE)
        {
            rx_len      = rx_index;
            rx_index    = 0;
            frame_ready = 1;

            if (cpu.State != MODEUARTRX_)
                rx_prev_state = cpu.State;
            cpu.State = MODEUARTRX_;
        }
    }
    else
    {
        rx_index = 0;
        rx_errors++;
    }
}

static void reply(uint8_t type, uint8_t code)
{
    uart_send_byte(type);
    uart_send_byte(code);
}

/* ================================================================
 *  Flash operations and streaming upload
 * ================================================================ */
static void abort_session(void)
{
    prog_active     = 0;
    prog_image_size = 0;
    prog_buf_len    = 0;
    prog_write_pos  = 0;
    prog_flash_pos  = 0;

    const uint8_t rc = vm_load_image();   /* restore previous program from Flash */
    PC = RESET_HANDLER_ADDRESS;
    SP = STACK_TOP;
    FP = STACK_TOP;
    cpu.Time = 0;
    cpu.State = (rc == 0) ? MODERUN_ : MODENOTASKS_;
}

/* Flush buffer to Flash.
 * pad_to_dword = 1: pad tail to a multiple of 8 (for the final flush).
 * pad_to_dword = 0: prog_buf_len must be a multiple of 8 (streaming flush).
 * Tail is padded with 0xFF - matches erased Flash state, write is permitted. */
uint8_t prog_flush(uint8_t pad_to_dword)
{
    uint32_t n = prog_buf_len;
    if (n == 0) return 0;

    if (pad_to_dword) {
        while (n & 7u) prog_buf[n++] = 0xFFu;
    } else if (n & 7u) {
        return 1; /* internal error - protection */
    }

    FLASH_IMG_Unlock();
    uint8_t rc = FLASH_IMG_WriteBytes(FLASH_IMG_START_ADDRESS + prog_flash_pos, prog_buf, n);
    FLASH_IMG_Lock();
    if (rc != 0) return 1;

    prog_flash_pos += n;
    prog_buf_len    = 0;
    return 0;
}

/* Finalize streaming upload:
 *   1) flush buffer tail with 0xFF padding;
 *   2) calculate CRC over the image in Flash (memory-mapped);
 *   3) write image header;
 *   4) verify by loading. */
static uint8_t commit_streaming(void)
{
    if (prog_flush(1) != 0) return ERR_FLASH;

    const uint16_t crc = HW_CRC16_Modbus((const uint8_t *)FLASH_IMG_START_ADDRESS,
                                         prog_image_size);

    if (FLASH_IMG_WriteImageHeader(prog_image_size, prog_ro_end, prog_ram_need, crc) != 0)
        return ERR_FLASH;

    const uint8_t lrc = vm_load_image();
    if (lrc == VM_LOAD_VERIFY)  /* static check of jumps/addresses failed - details in g_vm_verify_err */
        return (g_vm_verify_err.code == VM_VERIFY_BAD_OPCODE) ? ERR_OPCODE : ERR_RANGE;
    if (lrc == 3u || lrc == 4u) return ERR_RANGE;  /* code|data boundary / insufficient data RAM */
    if (lrc != 0) return ERR_FLASH;
    return ERR_NONE;
}

/* ================================================================
 *  Protocol command handlers
 * ================================================================ */
static void handle_program_meta(const uint8_t *f)
{
    uint32_t size = ((uint32_t)f[9]  << 24) | ((uint32_t)f[10] << 16) |
                    ((uint32_t)f[11] << 8)  |  (uint32_t)f[12];

    const uint32_t ro_end   = ((uint32_t)f[13] << 24) | ((uint32_t)f[14] << 16) |
                              ((uint32_t)f[15] << 8)  |  (uint32_t)f[16];
    const uint32_t ram_need = ((uint32_t)f[17] << 24) | ((uint32_t)f[18] << 16) |
                              ((uint32_t)f[19] << 8)  |  (uint32_t)f[20];

    if (!VM_FLASH_PRESENT())                          { reply(RSP_NACK, ERR_FLASH); return; }
    if (size == 0 || size > FLASH_IMG_IMAGE_MAX)         { reply(RSP_NACK, ERR_RANGE); return; }
    if (ro_end == 0 || (ro_end & 3u) || ro_end > size){ reply(RSP_NACK, ERR_RANGE); return; }

/* ram_need - size of program data in data memory in bytes (starting from address 0, including .bss), see CPU.h.
     * Check BEFORE erasing Flash: an image that definitely won't fit in RAM must not
     * destroy a working program. Store the normalized value in the header
     * (multiple of 4, at least the size of image data); vm_ram_required() will yield the same value. */
    uint32_t ram_bytes = 0u;
    if (vm_ram_required(size, ro_end, ram_need, &ram_bytes) != 0u)
    {
        reply(RSP_NACK, ERR_RANGE);
        return;
    }

    FLASH_IMG_Unlock();
    uint8_t erc = FLASH_IMG_EraseSector();
    FLASH_IMG_Lock();
    if (erc != 0) {
        reply(RSP_NACK, ERR_FLASH);
        return;
    }

    prog_active     = 1;
    prog_image_size = size;
    prog_ro_end     = ro_end;
    prog_ram_need   = ram_bytes;
    prog_last_tick  = cpu.Time;
    prog_write_pos  = 0;
    prog_flash_pos  = 0;
    prog_buf_len    = 0;
    cpu.State       = MODENOTASKS_;

    reply(RSP_ACK, 0);
}

static void handle_program(const uint8_t *f)
{
    uint32_t start = ((uint32_t)f[1] << 24) | ((uint32_t)f[2] << 16) |
                     ((uint32_t)f[3] << 8)  |  (uint32_t)f[4];
    uint32_t end   = ((uint32_t)f[5] << 24) | ((uint32_t)f[6] << 16) |
                     ((uint32_t)f[7] << 8)  |  (uint32_t)f[8];
    int      last  = (end == 0xFFFFFFFFu);

    if (!prog_active || prog_image_size == 0) { reply(RSP_NACK, ERR_SESSION); return; }
    if (start != prog_write_pos)              { reply(RSP_NACK, ERR_RANGE);   return; }

    uint32_t len;
    if (last) {
        len = prog_image_size - start;
    } else {
        if (end <= start) { reply(RSP_NACK, ERR_RANGE); return; }
        len = end - start;
    }
    if (len > PAYLOAD_SIZE)            { reply(RSP_NACK, ERR_RANGE); return; }
    if (len > prog_image_size - start) { reply(RSP_NACK, ERR_RANGE); return; }

    prog_last_tick = cpu.Time;

      /* Copy payload to buffer; flush to Flash when buffer is full */
    for (uint32_t i = 0; i < len; i++) {
        if (prog_buf_len >= PROG_BUF_SIZE) {
            if (prog_flush(0) != 0) {
                abort_session();
                reply(RSP_NACK, ERR_FLASH);
                return;
            }
        }
        prog_buf[prog_buf_len++] = f[9 + i];
    }
    prog_write_pos += len;

    /* Indication: toggle LED (port, port_sys.h) */
    indicate();

    if (last) {
        uint8_t e = commit_streaming();
        if (e != ERR_NONE) {
            prog_active     = 0;
            prog_image_size = 0;
            prog_buf_len    = 0;
            reply(RSP_NACK, e);
            return;
        }
        prog_active     = 0;
        prog_image_size = 0;
        prog_buf_len    = 0;

        initSystem();
    }
    reply(RSP_ACK, 0);
}

/* ================================================================
 *  OP_ERASE (0xF0) - erase the program (bytecode image) from Flash.
 *
 *  Erases the whole image area, including the 32-byte header at its end, so after
 *  this FLASH_IMG_ReadImageInfo() reports "no image" (bad magic) and the VM stays in
 *  MODENOTASKS_ until a new program is uploaded (also after a power cycle).
 *  The frame carries no parameters (only opcode + CRC are checked).
 * ================================================================ */
static void handle_erase(void)
{
    if (!VM_FLASH_PRESENT()) { reply(RSP_NACK, ERR_FLASH); return; }

    /* Stop the VM BEFORE erasing: on single-bank Flash the CPU stalls during erase,
     * and the program being executed must not be running when its code disappears. */
    cpu.State = MODENOTASKS_;
    IO_OutputsOff();                      /* the program is gone - outputs to a safe state */

    FLASH_IMG_Unlock();
    const uint8_t erc = FLASH_IMG_EraseSector();
    FLASH_IMG_Lock();

    /* Reset the VM to the "no image" state in any case (vm_load_image() clears RAM and sets
     * vm_top = 0). On an erase error the old image may be partially erased; the load result
     * (header/CRC check) decides whether anything can still run. */
    initSystem();

    if (erc != 0u) { reply(RSP_NACK, ERR_FLASH); return; }
    reply(RSP_ACK, 0);
}

/* ================================================================
 *  OP_REQ_VAR (0xDD) - read VM memory range for online mode
 * ================================================================ */
static void handle_req_var(const uint8_t *f)
{
    uint32_t start = ((uint32_t)f[1] << 24) | ((uint32_t)f[2] << 16) |
                     ((uint32_t)f[3] << 8)  |  (uint32_t)f[4];
    uint32_t end   = ((uint32_t)f[5] << 24) | ((uint32_t)f[6] << 16) |
                     ((uint32_t)f[7] << 8)  |  (uint32_t)f[8];

     /* Addresses are in data memory (zero-based), matching the compiler symbol map */
    if (end <= start || end > SIZE_MEMORY) { reply(RSP_NACK, ERR_RANGE); return; }

    for (uint32_t addr = start; addr < end; addr += PAYLOAD_SIZE)
    {
        uint8_t  tx[FRAME_SIZE];
        uint32_t cend = addr + PAYLOAD_SIZE;
        if (cend > end) cend = end;

        for (uint32_t i = 0; i < FRAME_SIZE; i++) tx[i] = 0;

        tx[0] = OP_REQ_VAR;
        tx[1] = (uint8_t)(addr >> 24); tx[2] = (uint8_t)(addr >> 16);
        tx[3] = (uint8_t)(addr >> 8);  tx[4] = (uint8_t)(addr);
        tx[5] = (uint8_t)(cend >> 24); tx[6] = (uint8_t)(cend >> 16);
        tx[7] = (uint8_t)(cend >> 8);  tx[8] = (uint8_t)(cend);

        for (uint32_t i = 0; i < cend - addr; i++)
            tx[9 + i] = mem_rd8(addr + i);

        uint16_t crc = HW_CRC16_Modbus(tx, FRAME_CRC_OFFSET);
        tx[FRAME_CRC_OFFSET]     = (uint8_t)(crc & 0xFFu);
        tx[FRAME_CRC_OFFSET + 1] = (uint8_t)(crc >> 8);

        if (uart_send_byte(RSP_ACK) || uart_send_byte(RSP_DATA)) return;
        for (uint32_t i = 0; i < FRAME_SIZE; i++)
            if (uart_send_byte(tx[i])) return;
    }
}

/* ================================================================
 *  OP_SET_VAR (0xEE) - write bytes to VM memory by address
 * ================================================================ */
static void handle_set_var(const uint8_t *f)
{
    uint32_t addr  = ((uint32_t)f[1] << 24) | ((uint32_t)f[2] << 16) |
                     ((uint32_t)f[3] << 8)  |  (uint32_t)f[4];
    uint32_t count = ((uint32_t)f[5] << 24) | ((uint32_t)f[6] << 16) |
                     ((uint32_t)f[7] << 8)  |  (uint32_t)f[8];
  /* Addresses are in data memory (zero-based). Code in Flash is not mapped to data memory,
     * and the tail (RX buffer) is protected from writes by the PROG_SIZE boundary */

    if (vm_top <= 128u || count == 0 || count > PAYLOAD_SIZE ||
        addr >= PROG_SIZE || count > PROG_SIZE - addr)
    {
        reply(RSP_NACK, ERR_RANGE);
        return;
    }

    for (uint32_t i = 0; i < count; i++)
    {
        memory[addr + i] = f[9 + i];
    }

    reply(RSP_ACK, 0);
}

static uint32_t msg_seq;

static void publish_to_vm(const uint8_t *f)
{
    if (vm_top <= 128u) return;   /* no image loaded - nowhere to write */

    for (uint32_t i = 0; i < FRAME_SIZE; i++)
        memory[RX_BUFFER_ADDR + i] = f[i];

    msg_seq++;
    memory[RX_STATUS_ADDR + 0] = (uint8_t)(msg_seq >> 24);
    memory[RX_STATUS_ADDR + 1] = (uint8_t)(msg_seq >> 16);
    memory[RX_STATUS_ADDR + 2] = (uint8_t)(msg_seq >> 8);
    memory[RX_STATUS_ADDR + 3] = (uint8_t)(msg_seq);
}

static int is_vm_message(uint8_t op)
{
    return op == 0xBB || op == 0xCC;
}

/* ================================================================
 *  Called from VM_Tick1ms() (1 ms): detects end of Modbus frame by gap
 *  and resets incomplete WIA frame on timeout. Uart_Service() runs only
 *  when a frame is already received, so it cannot do this itself.
 * ================================================================ */
int Uart_RxBusy(void)
{
    return frame_ready || rx_index != 0u;
}

void Uart_Tick1ms(void)
{
    mb_master_tick();
    if (frame_ready || rx_index == 0u) return;

    const uint32_t gap = (uint32_t)(cpu.Time - rx_last_tick);
    const uint8_t  op  = rx_work[0];

    if (op >= PROTO_VM_MIN_OP)
    {
        if (gap <= RX_FRAME_TIMEOUT_MS) return;
    }
    else
    {
        if (gap < MODBUS_FRAME_GAP_MS) return;
    }

    const uint32_t irq_state = Port_IrqSave();
    if (!frame_ready && rx_index > 0u)
    {
        if (rx_work[0] >= PROTO_VM_MIN_OP)
        {
            /* incomplete WIA frame: reset */
            if ((uint32_t)(cpu.Time - rx_last_tick) > RX_FRAME_TIMEOUT_MS)
            {
                rx_index = 0u;
                rx_errors++;
            }
        }
        else if ((uint32_t)(cpu.Time - rx_last_tick) >= MODBUS_FRAME_GAP_MS)
        {
            /* Modbus RTU: frame completed by inter-frame gap. A reply to our own master request is consumed here;
             * otherwise accept own address and broadcast only */
            if (mb_master_on_frame(rx_work, rx_index))
            {
                /* consumed by the master */
            }
            else if (rx_work[0] == MODBUS_SLAVE_ADDR || rx_work[0] == 0u)
            {
                rx_len      = rx_index;
                frame_ready = 1;

                if (cpu.State != MODEUARTRX_)
                    rx_prev_state = cpu.State;
                cpu.State = MODEUARTRX_;
            }
            rx_index = 0u;
        }
    }
    Port_IrqRestore(irq_state);
}

/* ================================================================
 *  Main UART processing service
 * ================================================================ */
void Uart_Service(void)
{
    if (prog_active && (uint32_t)(cpu.Time - prog_last_tick) > PROG_SESSION_MS) {
        abort_session();
        return;
    }

    if (dbg_active && (uint32_t)(cpu.Time - dbg_last_tick) > PROG_SESSION_MS) {
        dbg_active = 0;
        reply(RSP_NACK, ERR_SESSION);
        return;
    }

    if (!frame_ready) return;

    const uint8_t *f   = rx_work;
    const uint16_t len = rx_len;

    if (f[0] >= PROTO_VM_MIN_OP)
    {
        /* --- Custom protocol (exactly FRAME_SIZE bytes) --- */
        uint16_t rx_crc = ((uint16_t)f[FRAME_CRC_OFFSET + 1] << 8) | f[FRAME_CRC_OFFSET];

        if (len != FRAME_SIZE || rx_crc != HW_CRC16_Modbus(f, FRAME_CRC_OFFSET)) {
            reply(RSP_NACK, ERR_CRC);
        } else if (f[0] == OP_PROGRAM_META) {
            handle_program_meta(f);
        } else if (f[0] == OP_PROGRAM) {
            handle_program(f);
        } else if (f[0] == OP_ERASE) {
            if (prog_active) reply(RSP_NACK, ERR_SESSION);
            else handle_erase();
        } else if (f[0] == OP_DEBUG) {
            if (prog_active) reply(RSP_NACK, ERR_SESSION);
        } else if (f[0] == OP_REQ_VAR) {
            if (prog_active) reply(RSP_NACK, ERR_SESSION);
            else handle_req_var(f);
        } else if (f[0] == OP_SET_VAR) {
            if (prog_active) reply(RSP_NACK, ERR_SESSION);
            else handle_set_var(f);
        } else if (is_vm_message(f[0])) {
            if (prog_active) reply(RSP_NACK, ERR_SESSION);
            else {
                publish_to_vm(f);
                reply(RSP_ACK, 0);
            }
        } else {
            reply(RSP_NACK, ERR_OPCODE);
        }
    }
    else
    {
        /* --- Modbus RTU protocol (f[0] < 0xAA) --- */
        /* Minimum valid Modbus frame: Address(1) + Function(1) + CRC(2) = 4 bytes */
        if (!prog_active && len >= 4u)
        {
            uint16_t rx_crc = ((uint16_t)f[len - 1] << 8) | f[len - 2];
            if (rx_crc == HW_CRC16_Modbus(f, len - 2))
            {
                handle_modbus_rtu(f, len);
            }
    /* On CRC mismatch, Modbus RTU requires silence (do not send NACK) */
        }
    }

    frame_ready = 0;

    if (!prog_active && cpu.State == MODEUARTRX_)
        cpu.State = rx_prev_state;
}
