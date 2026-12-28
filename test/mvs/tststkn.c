/*
 * tststkn.c - TSTSTKN: names in error messages behind long chains and
 * nested expressions, with a 128 KB C stack.
 *
 * The failing access sits behind a field chain, behind keys nested as far
 * as the compiler takes them, or behind a value copied through 200 locals.
 * The error has to name the culprit, 16 KB of the stack have to stay free,
 * and a longer chain may not need more stack than a short one.  Each case
 * runs flat, at the deepest level of a recursion and in the message handler
 * there, with debug information and without it.  A name as argument (PARM=)
 * runs that case only.
 */
#include <stdio.h>
#include <string.h>

#include <mbtcheck.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "stkpaint.h"

unsigned __stklen = 128 * 1024;

#define GROWTH 1024     /* allowed between a short and a long chain */

/* returns the function to measure and the size that was built */
static const char setup[] =
    "local shape, n, strip, place = ...\n"
    "local f, src\n"
    "if shape == 'chain' then\n"
    "  src = 'local t = {} t.a = t local x = t' .. ('.a'):rep(n)\n"
    "        .. '.z.y'\n"
    "elseif shape == 'moves' then\n"
    "  local s = {\"local a1 = 'k'\"}\n"
    "  for i = 2, n do s[i] = 'local a' .. i .. ' = a' .. (i - 1) end\n"
    "  s[#s + 1] = 'a' .. n .. '()'\n"
    "  src = table.concat(s, ' ')\n"
    "else\n"                     /* the deepest nesting that compiles */
    "  for i = 400, 1, -1 do\n"
    "    src = \"local t = {k = 'k', n = {}} local x = t.n[\"\n"
    "          .. ('t['):rep(i) .. 't.k' .. (']'):rep(i) .. '].y'\n"
    "    if load(src) then n = i break end\n"
    "  end\n"
    "end\n"
    "f = assert(load(src))\n"
    "if strip then f = assert(load(string.dump(f, true))) end\n"
    "local d, D, msg = 0, nil, 'not run'\n"
    "local function try() msg = select(2, pcall(f)) end\n"
    "if place == 'flat' then\n"
    "  return function() try() return 0, msg end, n\n"
    "elseif place == 'deep' then\n"
    "  local function rec()\n"
    "    d = d + 1\n"
    "    if d == D then f() end\n"
    "    local ok, e = pcall(rec)\n"
    "    if not ok then msg = msg or e end\n"
    "  end\n"
    "  return function()\n"
    "    pcall(rec)\n"
    "    D, d, msg = d, 0, nil\n"    /* once more, and fail at the end */
    "    pcall(rec)\n"
    "    return D, tostring(msg)\n"
    "  end, n\n"
    "else\n"                     /* in the handler of the overflow */
    "  local done = false\n"
    "  local function handler(m)\n"
    "    if not done then done = true try() end\n"
    "    return m\n"
    "  end\n"
    "  local function rec() d = d + 1; xpcall(rec, handler) end\n"
    "  return function() xpcall(rec, handler) return d, msg end, n\n"
    "end\n";

typedef struct {
    const char *name;
    const char *shape;
    int         n;
    const char *want;       /* end of the message                     */
    const char *stripped;   /* the same without debug information     */
    int         like;       /* needs no more stack than this case     */
} namecase;

static const namecase cases[] = {
    { "chain100",  "chain",  100, "(field 'z')",    "(field 'z')",    -1 },
    { "keys",      "keys",     0, "(field '?')",    "(field '?')",    -1 },
    { "moves",     "moves",  200, "(local 'a200')", "(constant 'k')", -1 },
    { "chain600",  "chain",  600, "(field 'z')",    "(field 'z')",     0 },
    { "chain3000", "chain", 3000, "(field 'z')",    "(field 'z')",     0 }
};

#define NCASES ((int)(sizeof(cases) / sizeof(cases[0])))

static const char *const places[] = { "flat", "deep", "hdl" };

static unsigned peaks[NCASES][2][3];

static void run(int i, int strip, int place)
{
    const namecase *c = &cases[i];
    const char *want = strip ? c->stripped : c->want;
    const char *msg;
    lua_State *L = luaL_newstate();
    unsigned peak, size = stk_size();
    size_t len, wlen = strlen(want);
    int status, depth = 0, n = 0;
    char name[32], what[96];

    snprintf(name, sizeof(name), "%s%s-%s", c->name, strip ? "-s" : "",
             places[place]);
    if (L == NULL) {
        CHECK(0, "luaL_newstate");
        return;
    }
    luaL_openlibs(L);
    status = luaL_loadstring(L, setup);
    if (status == LUA_OK) {
        lua_pushstring(L, c->shape);
        lua_pushinteger(L, c->n);
        lua_pushboolean(L, strip);
        lua_pushstring(L, places[place]);
        status = lua_pcall(L, 4, 2, 0);
    }
    snprintf(what, sizeof(what), "%s: set up", name);
    CHECK(status == LUA_OK, what);
    if (status != LUA_OK) {
        printf("  %s\n", lua_tostring(L, -1));
        lua_close(L);
        return;
    }
    n = (int)lua_tointeger(L, -1);
    lua_pop(L, 1);

    stk_paint();
    status = lua_pcall(L, 0, 2, 0);
    peak = stk_peak();
    if (status == LUA_OK)
        depth = (int)lua_tointeger(L, -2);
    msg = lua_tolstring(L, -1, &len);
    if (msg == NULL) {
        msg = "(no message)";
        len = strlen(msg);
    }
    peaks[i][strip][place] = peak;

    printf("CASE %-20s n=%4d peak=%6u left=%7d depth=%3d rc=%d %s\n",
           name, n, peak, (int)(size - peak), depth, status,
           len > 40 ? msg + len - 40 : msg);

    snprintf(what, sizeof(what), "%s: names %s", name, want);
    CHECK(status == LUA_OK && len >= wlen
          && strcmp(msg + len - wlen, want) == 0, what);
    snprintf(what, sizeof(what), "%s: 16 KB of the stack stay free", name);
    CHECK(peak + STK_DISTANCE <= size, what);
    if (place != 0) {
        snprintf(what, sizeof(what), "%s: ran deep down, at %d", name, depth);
        CHECK(depth >= 20, what);
    }
    if (c->like >= 0 && peaks[c->like][strip][place] != 0) {
        snprintf(what, sizeof(what), "%s: needs no more stack than %s",
                 name, cases[c->like].name);
        CHECK(peak <= peaks[c->like][strip][place] + GROWTH, what);
    }
    fflush(stdout);
    lua_close(L);
}

int main(int argc, char **argv)
{
    int i, strip, place;
    char name[32];

    printf("=== lua370 name lookup, stack area %u ===\n", stk_size());
    for (i = 0; i < NCASES; i++)
        for (strip = 0; strip < 2; strip++)
            for (place = 0; place < 3; place++) {
                snprintf(name, sizeof(name), "%s%s-%s", cases[i].name,
                         strip ? "-s" : "", places[place]);
                if (argc < 2 || strcmp(argv[1], name) == 0)
                    run(i, strip, place);
            }
    return mbt_test_summary("TSTSTKN");
}
