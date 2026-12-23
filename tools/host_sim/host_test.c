/* Deterministic single-image runner for the tests (tools/tests/run_tests.sh).
 * Loads a .wia image, runs the REAL VM core with a stub port and prints one result line:
 *   RESULT state=<cpu.State> pc=<PC> r0=<R0> r1=<R1> sp=<SP> steps=<n>
 * The run ends when the VM reaches an error, parks on a one-instruction loop (JMPI to itself)
 * or does nothing useful (not loaded). */
#include "host_stubs.h"

extern uint8_t *memory;
static uint32_t last_pc = 0xFFFFFFFFu;
static int same, steps;

static void result(void)
{
    printf("RESULT state=%u pc=%u r0=%u r1=%u sp=%u steps=%d\n",
           (unsigned)cpu.State, PC, cpu.R[0].ui, cpu.R[1].ui, SP, steps);
    fflush(stdout);
    _exit(0);
}

void host_step(void)
{
    steps++;
    if (cpu.State == MODEERROR_ || cpu.State == MODENOTASKS_ || steps > 10000) result();
    if (PC == last_pc && cpu.State == MODERUN_) { if (++same > 2) result(); } else same = 0;
    last_pc = PC;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: host_test image.wia\n"); return 2; }
    if (!host_map_flash()) return 1;

    FILE *fp = fopen(argv[1], "rb");
    if (!fp) { perror("open"); return 1; }
    static uint8_t b[65536];
    size_t n = fread(b, 1, sizeof b, fp);
    fclose(fp);
    if (n < 32) return 2;

    if (FLASH_IMG_SaveImage(b + 32, *(uint32_t *)(b + 8), *(uint32_t *)(b + 12), *(uint32_t *)(b + 16)))
    { printf("RESULT save_failed\n"); return 3; }

    IO_Init();
    InitInstruction();
    initSystem();
    VM_Run();
    return 0;
}
