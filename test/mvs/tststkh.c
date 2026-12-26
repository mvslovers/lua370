/*
 * tststkh.c - TSTSTKH: the same chains with a 1 MB C stack.
 *
 * With that much stack the count limit (LUAI_MAXCCALLS) is what stops the
 * recursion, at the depths it always did.  The variants with extra work on
 * each level add nothing here and are left out to save CPU time.
 */
#include "stkcases.h"

unsigned __stklen = 1024 * 1024;

int main(int argc, char **argv)
{
    int i;

    printf("=== lua370 recursion, stack area %u ===\n", stk_size());
    for (i = 0; i < STK_NCASES; i++)
        if (argc < 2 ? strstr(stkcases[i].name, "-leaf") == NULL
                     : strcmp(argv[1], stkcases[i].name) == 0)
            stk_run(&stkcases[i], 1);
    return mbt_test_summary("TSTSTKH");
}
