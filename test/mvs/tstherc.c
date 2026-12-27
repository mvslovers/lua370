/*
 * tstherc.c - TSTHERC: os.herc, console commands and their replies.
 *
 * Without APF authorization os.herc answers with a message.  With it,
 * repeated calls return the same complete reply, and a command that is too
 * long returns a message.
 */
#include <stdio.h>
#include <string.h>

#include <mvs/apf.h>
#include <mbtcheck.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

static const char noauth[] =
    "return os.herc('version') == 'ABEND S047 - Not APF Authorized'\n";

static const char repeated[] =
    "local first, more = os.herc('help')\n"
    "if #first < 3000 or more < 1 then return false end\n"
    "for i = 1, 100 do\n"
    "  local text, n = os.herc('help')\n"
    "  if text ~= first or n ~= more then return false end\n"
    "end\n"
    "return true\n";

static const char complete[] =
    "local text, more = os.herc('version')\n"
    "return #text > 255 and more == nil\n";

static const char toolong[] =
    "local ok = os.herc('* ' .. ('x'):rep(253))\n"
    "local a = os.herc('* ' .. ('x'):rep(254))\n"
    "local b = os.herc('* ' .. ('x'):rep(5000))\n"
    "return not (ok or ''):find('too long')\n"
    "   and a:find('too long') ~= nil and b:find('too long') ~= nil\n";

static const char nothing[] =
    "return os.herc() == nil and os.herc('') == nil\n";

static int run(lua_State *L, const char *chunk)
{
    int r = 0;

    if (luaL_loadstring(L, chunk) == LUA_OK
        && lua_pcall(L, 0, 1, 0) == LUA_OK)
        r = lua_toboolean(L, -1);
    else
        printf("  %s\n", lua_tostring(L, -1));
    lua_settop(L, 0);
    return r;
}

int main(int argc, char **argv)
{
    lua_State *L = luaL_newstate();

    (void)argc;
    printf("=== lua370 os.herc ===\n");
    CHECK(L != NULL, "luaL_newstate");
    if (L == NULL)
        return mbt_test_summary("TSTHERC");
    luaL_openlibs(L);

    CHECK(run(L, nothing), "no command, no reply");
    if (!__isauth())
        CHECK(run(L, noauth), "message without APF authorization");

    clib_apf_setup(argv[0]);
    CHECK(__isauth(), "APF authorized");
    if (__isauth()) {
        CHECK(run(L, complete), "complete reply");
        CHECK(run(L, repeated), "100 calls with the same reply");
        CHECK(run(L, toolong), "command too long");
    }

    lua_close(L);
    return mbt_test_summary("TSTHERC");
}
