/*
 * loslib.c - stand-in for src/loslib.c in the host tests.
 *
 * The real one contains S/370 instructions and MVS services.  This one
 * registers only what comes from src/losfile.c.
 */
#define LUA_LIB

#include "lprefix.h"

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "losfile.h"

static const luaL_Reg syslib[] = {
    {"remove", luai_osremove},
    {"rename", luai_osrename},
    {NULL, NULL}
};

LUAMOD_API int luaopen_os(lua_State *L)
{
    luaL_newlib(L, syslib);
    return 1;
}
