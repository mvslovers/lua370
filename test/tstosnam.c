/*
 * tstosnam.c - TSTOSNAM: os.remove() and os.rename() act on one name.
 *
 * remove() and rename() are defined here and take the place of the ones in
 * the C library, so the test sees every call.
 * On the host test/hostdbl/loslib.c stands in for src/loslib.c.
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <mbtcheck.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

static int  nremove;            /* calls since the last run() */
static int  nrename;
static int  fail;               /* let the next call fail with ENOENT */
static char arg1[80];
static char arg2[80];

static void keep(char *to, const char *from)
{
    strncpy(to, from, sizeof(arg1) - 1);
    to[sizeof(arg1) - 1] = 0;
}

static int result(void)
{
    if (!fail) return 0;
    errno = ENOENT;
    return -1;
}

int remove(const char *name)
{
    nremove++;
    keep(arg1, name);
    return result();
}

int rename(const char *from, const char *to)
{
    nrename++;
    keep(arg1, from);
    keep(arg2, to);
    return result();
}

/* Run an expression; its results are on the stack afterwards. */
static int run(lua_State *L, const char *expr)
{
    char chunk[160];

    nremove = nrename = 0;
    arg1[0] = arg2[0] = 0;
    lua_settop(L, 0);
    snprintf(chunk, sizeof(chunk), "return %s", expr);
    if (luaL_dostring(L, chunk) != LUA_OK) {
        printf("  %s: %s\n", expr, lua_tostring(L, -1));
        return 0;
    }
    return 1;
}

/* nil, a text that names the culprit, an error number, and no call */
static void rejected(lua_State *L, const char *expr, const char *name)
{
    const char *msg;

    printf("%s\n", expr);
    CHECK(run(L, expr), "runs without raising an error");
    CHECK_EQ(lua_gettop(L), 3, "three results");
    CHECK(lua_isnil(L, 1), "the first is nil");
    msg = lua_type(L, 2) == LUA_TSTRING ? lua_tostring(L, 2) : "";
    CHECK(strncmp(msg, name, strlen(name)) == 0 && strlen(msg) > strlen(name),
          "the second is a text that starts with the name");
    CHECK(lua_tointeger(L, 3) == EINVAL, "the third is EINVAL");
    CHECK_EQ(nremove, 0, "remove() not called");
    CHECK_EQ(nrename, 0, "rename() not called");
}

static void removed(lua_State *L, const char *expr, const char *name)
{
    printf("%s\n", expr);
    CHECK(run(L, expr), "runs without raising an error");
    CHECK(lua_gettop(L) == 1 && lua_toboolean(L, 1), "returns true");
    CHECK(nremove == 1 && nrename == 0, "remove() called once");
    CHECK(strcmp(arg1, name) == 0, "with the name unchanged");
}

int main(void)
{
    lua_State *L = luaL_newstate();

    printf("=== os.remove() and os.rename() ===\n");
    CHECK(L != NULL, "a Lua state");
    if (L == NULL) return mbt_test_summary("TSTOSNAM");
    luaL_requiref(L, LUA_OSLIBNAME, luaopen_os, 1);

    rejected(L, "os.remove('A.B.*')", "A.B.*");
    rejected(L, "os.remove('*')", "*");
    rejected(L, "os.remove('*.B')", "*.B");
    rejected(L, "os.remove('A.*.C')", "A.*.C");
    rejected(L, "os.remove('A.B(M*)')", "A.B(M*)");
    rejected(L, "os.rename('A.*', 'A.C')", "A.*");
    rejected(L, "os.rename('A.B', 'A.*')", "A.*");
    rejected(L, "os.rename('A.*', 'C.*')", "A.*");

    removed(L, "os.remove('A.B.C')", "A.B.C");
    removed(L, "os.remove('A.B(MEM)')", "A.B(MEM)");
    removed(L, "os.remove('')", "");

    printf("os.rename('A.B', 'A.C')\n");
    CHECK(run(L, "os.rename('A.B', 'A.C')"), "runs without raising an error");
    CHECK(lua_gettop(L) == 1 && lua_toboolean(L, 1), "returns true");
    CHECK(nrename == 1 && nremove == 0, "rename() called once");
    CHECK(strcmp(arg1, "A.B") == 0 && strcmp(arg2, "A.C") == 0,
          "with both names unchanged");

    printf("an error of the C library\n");
    fail = 1;
    CHECK(run(L, "os.remove('A.B')"), "remove: runs");
    CHECK(lua_gettop(L) == 3 && lua_isnil(L, 1), "remove: nil");
    CHECK(strncmp(luaL_optstring(L, 2, ""), "A.B: ", 5) == 0,
          "remove: the text starts with the name");
    CHECK(lua_tointeger(L, 3) == ENOENT, "remove: its error number");
    CHECK(run(L, "os.rename('A.B', 'A.C')"), "rename: runs");
    CHECK(lua_gettop(L) == 3 && lua_isnil(L, 1), "rename: nil");
    CHECK(lua_tointeger(L, 3) == ENOENT, "rename: its error number");

    lua_close(L);
    return mbt_test_summary("TSTOSNAM");
}
