#include "wia_vm.h"
#include <stdint.h>

static inline int32_t read_be32_signed(uint32_t addr)
{
    if (!mem_rd_ok(addr, 4u)) return 0;
    return (int32_t)(((uint32_t)mem_rd8(addr + 0) << 24) |
                     ((uint32_t)mem_rd8(addr + 1) << 16) |
                     ((uint32_t)mem_rd8(addr + 2) <<  8) |
                     ((uint32_t)mem_rd8(addr + 3) <<  0));
}

/* ---------------------------------------------------------------
 *  Convert numbers to string (without printf).
 *  Signature: (buffer, buffer size, value).
 *  Returns the string length (excluding '\0') or 0 if the buffer is too small.
 *  The string in buf is NOT necessarily null-terminated - get the length from the return value.
 * --------------------------------------------------------------- */

static int u32_to_str(char *buf, int size, uint32_t val)
{
    char tmp[10];   /* maximum 10 digits for uint32_t */

    int i = 0;

    if (val == 0u)
    {
        if (size < 1) return 0;
        buf[0] = '0';
        return 1;
    }

    while (val > 0u)
    {
        tmp[i++] = (char)((val % 10u) + '0');
        val /= 10u;
    }

    if (i > size) return 0;

    int len = i;
    while (i > 0)
    {
        *buf++ = tmp[--i];
    }
    return len;
}

static int i32_to_str(char *buf, int size, int32_t val)
{
    uint32_t uval;
    int len = 0;

    if (val < 0)
    {
        if (size < 2) return 0;
        *buf++ = '-';
        size--;
        len = 1;

        uval = (uint32_t)(-(val + 1)) + 1u;
    }
    else
    {
        uval = (uint32_t)val;
    }

    int n = u32_to_str(buf, size, uval);
    return (n > 0) ? (len + n) : 0;
}

void UART_TX(void)
{
    uint32_t pos = cpu.R[OP_A5].ui;

    while (pos < SIZE_MEMORY && mem_rd8(pos) != 0)
    {
        if ((pos + 6) < SIZE_MEMORY &&
            mem_rd8(pos + 0) == '%' &&
            (mem_rd8(pos + 1) == 'd' || mem_rd8(pos + 1) == 'b') &&
            mem_rd8(pos + 2) == '(')
        {
            char fmt = (char)mem_rd8(pos + 1);   /* 'd' or 'b' */
            uint32_t target =
                ((uint32_t)mem_rd8(pos + 3) << 24) |
                ((uint32_t)mem_rd8(pos + 4) << 16) |
                ((uint32_t)mem_rd8(pos + 5) <<  8) |
                ((uint32_t)mem_rd8(pos + 6) <<  0);
            pos += 7;
            if (pos < SIZE_MEMORY && mem_rd8(pos) == ')') pos++;

            char nb[16];
            int  nl = 0;

            if (fmt == 'd')
            {
                int32_t value = 0;
                if (target <= 124u)
                {
                    value = (int32_t)(cpu.R[target >> 2].ui);
                }
                else
                {
                    value = read_be32_signed(target);
                }
                nl = i32_to_str(nb, (int)sizeof(nb), value);
            }
            else
            {
                unsigned int value = 0;
                if (target < SIZE_MEMORY)
                {
                    value = (unsigned)(mem_rd8(target) & 0xFF);
                }
                nl = u32_to_str(nb, (int)sizeof(nb), value);
            }

            if (nl > 0 && nl <= (int)sizeof(nb))
            {
                if (uart_send_buf(nb, nl) != 0) break;
            }
        }
        else
        {
            if (uart_send_byte(mem_rd8(pos)) != 0) break;
            pos++;
        }
    }
}
