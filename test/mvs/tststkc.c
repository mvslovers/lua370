/*
 * tststkc.c - TSTSTKC: a Lua state used on a thread's stack.
 *
 * In a cthread __ppaget() answers with the owner's program area, while the
 * thread runs on a stack of its own.  The byte limit cannot be applied
 * there; scripts must run as before, under the count limit alone.  The same
 * state is then used on the program's stack again.
 */
#include <stdio.h>

#include <mvs/thread.h>
#include <mbtcheck.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

static const char script[] =
    "local d = 0\n"
    "local function rec()\n"
    "  d = d + 1\n"
    "  if d < 20 then assert(pcall(rec)) end\n"
    "end\n"
    "rec()\n"
    "local s = ('x'):rep(3, ',')\n"
    "local t = {3, 1, 2}\n"
    "table.sort(t, function(a, b) return a < b end)\n"
    "local co = coroutine.wrap(function(a) coroutine.yield(a + 1) end)\n"
    "return d + t[1] + co(1) + #s\n";

static const char deep[] =
    "local d = 0\n"
    "local function rec() d = d + 1; rec_ok = pcall(rec) end\n"
    "rec()\n"
    "return d\n";

static int run(lua_State *L, const char *chunk)
{
    int r = -1;

    if (luaL_loadstring(L, chunk) == LUA_OK
        && lua_pcall(L, 0, 1, 0) == LUA_OK)
        r = (int)lua_tointeger(L, -1);
    else
        printf("  %s\n", lua_tostring(L, -1));
    lua_settop(L, 0);
    return r;
}

static int in_thread(void *arg1, void *arg2)
{
    (void)arg2;
    return run((lua_State *)arg1, script);
}

int main(void)
{
    lua_State *L = luaL_newstate();
    CTHDTASK *t;

    printf("=== lua370 recursion, thread stack ===\n");
    CHECK(L != NULL, "luaL_newstate");
    if (L == NULL)
        return mbt_test_summary("TSTSTKC");
    luaL_openlibs(L);

    CHECK_EQ(run(L, script), 28, "flat script on the program's stack");

    t = cthread_create_ex(in_thread, L, NULL, 128 * 1024);
    CHECK(t != NULL, "thread created");
    if (t != NULL) {
        cthread_wait(&t->termecb);
        CHECK_EQ(t->rc, 28, "flat script on a thread's stack");
        cthread_detach(t);
        cthread_delete(&t);
    }

    CHECK_EQ(run(L, script), 28, "and on the program's stack again");
    CHECK(run(L, deep) > 30, "deep recursion still ends in an error");
    lua_close(L);
    return mbt_test_summary("TSTSTKC");
}
