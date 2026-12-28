/*
 * stkpaint.h - high-water mark of the C stack.
 *
 * The mark is found by filling the free part of the stack with a pattern
 * before a case and looking for the highest changed byte after it.  A large
 * buffer that is never written is not counted.
 */
#ifndef STKPAINT_H
#define STKPAINT_H

#include <mvs/crt.h>

#define STK_PATTERN   0xA5
#define STK_DISTANCE  (16 * 1024)   /* must stay untouched at the top */

static unsigned char *stk_end(void)
{
    CLIBPPA *ppa = __ppaget();
    return (unsigned char *)ppa + ppa->ppastkln;
}

static unsigned stk_size(void)
{
    return __ppaget()->ppastkln;
}

static void stk_paint(void)
{
    unsigned char *end = stk_end();
    unsigned char *nab;
    volatile unsigned char *w;

    __asm__("L %0,76(,13)" : "=r"(nab));
    for (w = nab; w < end; w++)
        *w = STK_PATTERN;
}

/* bytes used, counted from the start of the stack area */
static unsigned stk_peak(void)
{
    unsigned char *base = (unsigned char *)__ppaget();
    unsigned char *end = stk_end();
    unsigned char *nab;
    volatile unsigned char *w;

    __asm__("L %0,76(,13)" : "=r"(nab));
    for (w = end - 1; w >= nab && *w == STK_PATTERN; w--)
        ;
    return (unsigned)((unsigned char *)w + 1 - base);
}

#endif /* STKPAINT_H */
