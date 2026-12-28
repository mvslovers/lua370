/*
 * tstnames.c - TSTNAMES: the variable names in error messages.
 *
 * Every chunk fails; the message has to name the culprit, with debug
 * information and after string.dump(f, true).
 */
#include <stdio.h>
#include <string.h>

#include <mbtcheck.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

/* more constants than fit an instruction argument: names that follow them
   are loaded into a register first */
#define MANY \
    "local s = {} for i = 1, 300 do s[i] = \"'k\" .. i .. \"'\" end\n" \
    "local many = 'local _ = {' .. table.concat(s, ',') .. '} '\n"

/* MOVE from register to register, one for every local variable */
#define MOVES \
    "local s = {\"local a1 = 'k'\"}\n" \
    "for i = 2, 200 do s[i] = 'local a' .. i .. ' = a' .. (i - 1) end\n" \
    "s[#s + 1] = 'a200()'\n" \
    "return table.concat(s, ' ')"

typedef struct {
    const char *src;        /* a chunk that fails                       */
    const char *full;       /* part of the message                      */
    const char *stripped;   /* the same without debug information       */
    int         generated;  /* src builds the chunk that fails          */
} namecase;

#define NONE "value"        /* the message ends without a name          */
#define TEXT 0              /* src is the chunk itself                  */
#define GEN  1              /* src returns the chunk                    */

static const namecase cases[] = {
    { "x.y = 1", "(global 'x')", "(field 'x')", TEXT },
    { "x()", "(global 'x')", "(field 'x')", TEXT },
    { "local a; a.x = 1", "(local 'a')", NONE, TEXT },
    { "local t = {} t.a.b = 1", "(field 'a')", "(field 'a')", TEXT },
    { "local t = {} t.a.b.c = 1", "(field 'a')", "(field 'a')", TEXT },
    { "local t = {k = 'k'} t.n = {} t.n[t[t.k]].y = 1",
      "(field '?')", "(field '?')", TEXT },
    { "local u; local function f() return u.x end f()",
      "(upvalue 'u')", "(upvalue '?')", TEXT },
    { "local t = {} t:m()", "(method 'm')", "(method 'm')", TEXT },
    { "('abc')()", "(constant 'abc')", "(constant 'abc')", TEXT },

    /* what is, and what only is called, the environment */
    { "local _ENV = {} x.y = 1", "(global 'x')", "(field 'x')", TEXT },
    { "local t = {_ENV = {}} t._ENV.x.y = 1",
      "(field 'x')", "(field 'x')", TEXT },
    { "('_ENV').x.y = 1", "(global 'x')", "(global 'x')", TEXT },

    /* names that reach the instruction through a register */
    { MANY "return many .. 'local t = {} t.zz.y = 1'",
      "(field 'zz')", "(field 'zz')", GEN },
    { MANY "return many .. 'local t = {} t:zz()'",
      "(method 'zz')", "(method 'zz')", GEN },

    { MOVES, "(local 'a200')", "(constant 'k')", GEN }
};

#define NCASES ((int)(sizeof(cases) / sizeof(cases[0])))

static void run(lua_State *L, const namecase *c, int strip)
{
    static const char load_it[] =
        "local src, gen, strip = ...\n"
        "if gen then src = assert(load(src))() end\n"
        "local f = assert(load(src))\n"
        "if strip then f = assert(load(string.dump(f, true))) end\n"
        "return select(2, pcall(f))\n";
    const char *want = strip ? c->stripped : c->full;
    const char *msg = NULL;
    size_t len, wlen = strlen(want);
    char what[160];
    int ok;

    lua_settop(L, 0);
    if (luaL_loadstring(L, load_it) == LUA_OK) {
        lua_pushstring(L, c->src);
        lua_pushboolean(L, c->generated);
        lua_pushboolean(L, strip);
        lua_pcall(L, 3, 1, 0);
    }
    msg = lua_tolstring(L, -1, &len);
    if (msg == NULL) {
        msg = "(no message)";
        len = strlen(msg);
    }
    ok = len >= wlen && strcmp(msg + len - wlen, want) == 0;
    if (!ok)
        printf("  got: %s\n", msg);
    snprintf(what, sizeof(what), "%.60s%s: %s", c->src,
             strip ? " (stripped)" : "", want);
    CHECK(ok, what);
}

int main(void)
{
    lua_State *L = luaL_newstate();
    int i;

    printf("=== lua370 names in error messages ===\n");
    CHECK(L != NULL, "luaL_newstate");
    if (L == NULL)
        return mbt_test_summary("TSTNAMES");
    /* the libraries the chunks use; loadlib.c needs MVS */
    luaL_requiref(L, LUA_GNAME, luaopen_base, 1);
    luaL_requiref(L, LUA_STRLIBNAME, luaopen_string, 1);
    luaL_requiref(L, LUA_TABLIBNAME, luaopen_table, 1);
    lua_settop(L, 0);
    for (i = 0; i < NCASES; i++) {
        run(L, &cases[i], 0);
        run(L, &cases[i], 1);
    }
    lua_close(L);
    return mbt_test_summary("TSTNAMES");
}
