/* SPDX-License-Identifier: GPL-3.0-only */
#include <stddef.h>

void *memset(void *dest, int value, size_t n)
{
    unsigned char *p = dest;
    while (n--) *p++ = (unsigned char)value;
    return dest;
}
