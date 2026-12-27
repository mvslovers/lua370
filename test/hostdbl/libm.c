/*
 * libm.c - stand-ins for the libm functions the Lua core refers to.
 *
 * mbt puts [build.host] cflags in front of the sources, where a linker that
 * runs with --as-needed drops -lm.  The host tests do no floating point, so
 * none of these is ever called.
 */
#include <math.h>
#include <stdlib.h>

double floor(double x)
{
    (void)x;
    abort();
}

double fmod(double x, double y)
{
    (void)x;
    (void)y;
    abort();
}

double pow(double x, double y)
{
    (void)x;
    (void)y;
    abort();
}
