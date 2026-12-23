#pragma once
#include <stdint.h>
#include "vm_port.h"   /* uart_send_byte() is implemented by the port; Uart_RxByte()/Uart_RxError() are called by the port */

#define FRAME_SIZE          64u
#define PAYLOAD_SIZE        53u
#define FRAME_CRC_OFFSET    62u
#define RX_FRAME_TIMEOUT_MS 50u
#define PROG_SESSION_MS     3000u

#define RX_BUFFER_ADDR      (SIZE_MEMORY - 128u)
#define RX_STATUS_ADDR      (SIZE_MEMORY - 64u)
/* PROG_SIZE: upper bound for writes from the IDE (SET_VAR) - do not touch the receive buffer at the end of RAM */
#define PROG_SIZE           RX_BUFFER_ADDR
#define STACK_TOP           RX_BUFFER_ADDR

#define OP_PROGRAM          0xFFu
#define OP_PROGRAM_META     0xFEu
#define OP_SET_VAR          0xEEu
#define OP_ERASE            0xF0u   /* erase the program (image) from Flash */
#define RSP_ACK             0x06u
#define RSP_NACK            0x15u

enum { ERR_NONE = 0, ERR_CRC = 1, ERR_RANGE = 2, ERR_OPCODE = 3,
       ERR_FLASH = 4, ERR_SESSION = 5 };

#define RX_BUF_SIZE         256u
#define PROTO_VM_MIN_OP     0xAAu   /* Anything >= 0xAA is your protocol, < 0xAA is Modbus */

extern uint8_t           rx_work[RX_BUF_SIZE];
extern volatile uint16_t rx_index;
extern volatile uint16_t rx_len;
extern volatile uint8_t  frame_ready;
extern volatile uint32_t rx_last_tick;
extern volatile uint32_t rx_errors;
extern volatile uint16_t rx_prev_state;

void Uart_Service(void);
void Uart_Tick1ms(void);
void handle_modbus_rtu(const uint8_t *f, uint16_t len);

/* Modbus master (EXTFN 61/62, see modbus.c). Addresses >= PROTO_VM_MIN_OP are never used. */
#ifndef MODBUS_SLAVE_ADDR
#define MODBUS_SLAVE_ADDR 1u    /* own slave address (1..169); must match ConnectInterface.c */
#endif
int  Uart_RxBusy(void);                                  /* a frame is being received / waiting for processing */
int  mb_master_on_frame(const uint8_t *f, uint16_t len); /* called from Uart_Tick1ms: 1 = reply consumed */
void mb_master_tick(void);                               /* called from Uart_Tick1ms: reply timeout */
void ExtfnModbus(uint8_t code);                          /* EXTFN dispatcher for EXT_MB_* */
int uart_send_buf(const char *buf, int len);   /* built on the port's uart_send_byte() */
