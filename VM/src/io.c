#include "wia_vm.h"

/* ---- Discrete input filter state (platform-independent) ----------------------------
 *  Actual pins are read by the port: IO_ReadInputsRaw() (port_io.h). */

static volatile uint32_t di_stable, di_rise, di_fall;
static volatile uint32_t di_cnt[DI_COUNT];
static uint8_t           di_flt[DI_COUNT];

void IO_Init(void)
{
    IO_HwInit();                                        /* pin configuration is in the port */
    di_stable = IO_ReadInputsRaw();                     /* avoid false edges on startup */

    di_rise = di_fall = 0U;
}

uint32_t IO_ReadInputs(void) { return di_stable; }

uint32_t IO_TakeRise(void)
{
    const uint32_t p = Port_IrqSave();
    const uint32_t v = di_rise; di_rise = 0U;
    Port_IrqRestore(p);
    return v;
}

uint32_t IO_TakeFall(void)
{
    const uint32_t p = Port_IrqSave();
    const uint32_t v = di_fall; di_fall = 0U;
    Port_IrqRestore(p);
    return v;
}

uint32_t IO_Counter(uint8_t di) { return (di < DI_COUNT) ? di_cnt[di] : 0U; }

void IO_CountersReset(uint32_t mask)
{
    const uint32_t p = Port_IrqSave();
    for (uint32_t i = 0U; i < DI_COUNT; i++) if (mask & (1UL << i)) di_cnt[i] = 0U;
    Port_IrqRestore(p);
}

/* ---- Called every 1 ms from VM_Tick1ms() ------------------------------------------- */

void IO_Tick1ms(void)
{
    const uint32_t raw  = IO_ReadInputsRaw();
    const uint32_t diff = raw ^ di_stable;

    for (uint32_t i = 0U; i < DI_COUNT; i++)
    {
        const uint32_t bit = 1UL << i;
        if (diff & bit)
        {
            if (++di_flt[i] >= DI_FILTER_MS)
            {
                di_flt[i]  = 0U;
                di_stable ^= bit;
                if (di_stable & bit) { di_rise |= bit; di_cnt[i]++; }
                else                 { di_fall |= bit; }
            }
        }
        else
        {
            di_flt[i] = 0U;
        }
    }

    ADC_Tick1ms();
}

/* ---- EXTFN: VM program access to I/O ----------------------------------------------- */

uint8_t ExtfnIo(uint8_t code)
{
    REGISTER *a = &cpu.R[OP_A5];   /* EXTFN uses the 5-bit register fields (same as UART_TX and the Modbus/RTC calls) */

    if (code >= EXT_AI0 && code < EXT_AI0 + ADC_NUM_AI)               { a->ui = ADC_Get((uint8_t)(code - EXT_AI0)); return 1u; }
    if (code >= EXT_AI0_MV && code < EXT_AI0_MV + ADC_NUM_AI)         { a->ui = ADC_GetMilliVolts((uint8_t)(code - EXT_AI0_MV)); return 1u; }
    if (code >= EXT_CNT0 && code < EXT_CNT0 + DI_COUNT)               { a->ui = IO_Counter((uint8_t)(code - EXT_CNT0)); return 1u; }

    switch (code)
    {
        case EXT_AI_VDDA:    a->ui = ADC_GetVddaMilliVolts();  break;
        case EXT_DI:         a->ui = IO_ReadInputs();          break;
        case EXT_DI_RAW:     a->ui = IO_ReadInputsRaw();       break;
        case EXT_DI_RISE:    a->ui = IO_TakeRise();            break;
        case EXT_DI_FALL:    a->ui = IO_TakeFall();            break;
        case EXT_DO_READ:    a->ui = IO_ReadOutputs();         break;
        case EXT_DO_WRITE:   IO_WriteOutputs(a->ui);           break;
        case EXT_DO_SET:     IO_SetOutputs(a->ui);             break;
        case EXT_DO_CLEAR:   IO_ClearOutputs(a->ui);           break;
        case EXT_DO_TOGGLE:  IO_ToggleOutputs(a->ui);          break;
        case EXT_CNT_RESET:  IO_CountersReset(a->ui);          break;
        default:             return 0u;       /* includes channels the port does not have (AIn >= ADC_NUM_AI, CNTn >= DI_COUNT) */
    }
    return 1u;
}
