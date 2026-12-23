#ifndef MAIN_H
#define MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32g0xx.h"
#include "platform_stm32g0.h"   /* internal functions of the STM32G0 port */
#include "wia_vm.h"             /* VM core + port contract */
#include <stdbool.h>

/* Called when the firmware itself detects a fault (for example a failed self-test): stops with the outputs off. */
void Error_Handler(void);

/* VM data memory access checks: mem_rd_ok / mem_wr_ok / mem_rd8 - in CPU.h.
 * PC check on every step: with VM_VERIFY_ENABLE=1 the image is verified
 * once at load time (vm_verify_image), and JMP/RET/RWCNTX check PC themselves (vm_pc_ok);
 * with VM_VERIFY_ENABLE=0, PC and the opcode are checked by the execution loop (VM/src/vm_run.c). */

#ifdef __cplusplus
}
#endif

#endif /* MAIN_H */
