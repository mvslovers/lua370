/*
 * tststk.c - TSTSTK: deep recursion with a 128 KB C stack.
 *
 * Every chain has to end in a catchable Lua error and leave at least 16 KB
 * of the stack untouched.  A name as argument (PARM=) runs that case only.
 */
#include "stkcases.h"

unsigned __stklen = 128 * 1024;

int main(int argc, char **argv)
{
    int i;

    printf("=== lua370 recursion, stack area %u ===\n", stk_size());
    for (i = 0; i < STK_NCASES; i++)
        if (argc < 2 || strcmp(argv[1], stkcases[i].name) == 0)
            stk_run(&stkcases[i], 0);
    return mbt_test_summary("TSTSTK");
}
