/*
 * stkcases.h - nested C calls against the size of the C stack.
 *
 * Every case drives one kind of C recursion until Lua stops it, then checks
 * how it ended and how far up the stack it got.  The same cases are built
 * into TSTSTK (128 KB stack) and TSTSTKH (1 MB stack, where the count limit
 * of LUAI_MAXCCALLS is what stops them).
 *
 * The high-water mark is found by filling the free part of the stack with a
 * pattern before a case and looking for the highest changed byte after it.
 * A large buffer that is never written is not counted.
 */
#ifndef STKCASES_H
#define STKCASES_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mvs/crt.h>
#include <mbtcheck.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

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

/* ------------------------------------------------------------------ */
/* Lua side.  Every chunk returns  depth, message.                     */

#define HEAD "local d, first = 0, nil\n"

#define NOLEAF "local function leaf() end\n"

/* stack-hungry work on every level.  A number written to a file takes
   another path than a string; the file is a dummy, so the test output
   stays readable. */
#define LEAF \
    "io.output((assert(io.open(\"'NULLFILE'\", 'w'))))\n" \
    "local function leaf()\n" \
    "  io.write(1.5)\n" \
    "  pcall(string.format, '%10.3f|%s|%q', 1.5, 'x', 'y\\n')\n" \
    "  pcall(os.date, '%c')\n" \
    "  pcall(string.find, ('a'):rep(300), ('a?'):rep(199))\n" \
    "  pcall(loadfile, 'DD:LUAFIX(SMALL)')\n" \
    "  pcall(io.open, 'DD:NOSUCHDD')\n" \
    "  pcall(load, 'return ((((1))))')\n" \
    "end\n"

/* run rec() and report */
#define GO \
    "do local ok, e = pcall(rec)\n" \
    "  if not ok then first = first or e end end\n" \
    "return d, tostring(first)\n"

#define C_PCALL \
    "local function rec()\n" \
    "  d = d + 1; leaf()\n" \
    "  local ok, e = pcall(rec)\n" \
    "  if not ok then first = first or e end\n" \
    "end\n"

#define C_XPCALL \
    "local function rec()\n" \
    "  d = d + 1; leaf()\n" \
    "  local ok, e = xpcall(rec, function(m) return m end)\n" \
    "  if not ok then first = first or e end\n" \
    "end\n"

#define C_GSUB \
    "local function rec()\n" \
    "  d = d + 1; leaf()\n" \
    "  local x = string.gsub('x', 'x', rec)\n" \
    "end\n"

#define C_GSUBIDX \
    "local t = setmetatable({}, {__index = function(t, k)\n" \
    "  d = d + 1\n" \
    "  local x = string.gsub('x', 'x', t)\n" \
    "  return x\n" \
    "end})\n" \
    "local function rec() leaf(); return t.x end\n"

#define C_INDEX \
    "local t = setmetatable({}, {__index = function(t, k)\n" \
    "  d = d + 1; leaf(); return t[k]\n" \
    "end})\n" \
    "local function rec() return t.x end\n"

#define C_NEWINDEX \
    "local t = setmetatable({}, {__newindex = function(t, k, v)\n" \
    "  d = d + 1; leaf(); t[k] = v\n" \
    "end})\n" \
    "local function rec() t.x = 1 end\n"

#define C_ADD \
    "local t = setmetatable({}, {__add = function(a, b)\n" \
    "  d = d + 1; leaf(); return a + b\n" \
    "end})\n" \
    "local function rec() return t + 1 end\n"

#define C_CONCAT \
    "local t = setmetatable({}, {__concat = function(a, b)\n" \
    "  d = d + 1; leaf(); return a .. b\n" \
    "end})\n" \
    "local function rec() return t .. 'x' end\n"

#define C_EQ \
    "local mt = {}\n" \
    "mt.__eq = function(a, b) d = d + 1; leaf(); return a == b end\n" \
    "local a, b = setmetatable({}, mt), setmetatable({}, mt)\n" \
    "local function rec() return a == b end\n"

#define C_LT \
    "local mt = {}\n" \
    "mt.__lt = function(a, b) d = d + 1; leaf(); return a < b end\n" \
    "local a, b = setmetatable({}, mt), setmetatable({}, mt)\n" \
    "local function rec() return a < b end\n"

#define C_LEN \
    "local t = setmetatable({}, {__len = function(a)\n" \
    "  d = d + 1; leaf(); return #a\n" \
    "end})\n" \
    "local function rec() return #t end\n"

#define C_CLOSE \
    "local function rec()\n" \
    "  d = d + 1; leaf()\n" \
    "  local x <close> = setmetatable({}, {__close = rec})\n" \
    "end\n"

#define C_TOSTRING \
    "local t = setmetatable({}, {__tostring = function(o)\n" \
    "  d = d + 1; leaf(); return tostring(o)\n" \
    "end})\n" \
    "local function rec() return tostring(t) end\n"

#define C_FORMAT \
    "local t = setmetatable({}, {__tostring = function(o)\n" \
    "  d = d + 1; leaf(); return string.format('%s', o)\n" \
    "end})\n" \
    "local function rec() return string.format('%s', t) end\n"

#define C_TCONCAT \
    "local t\n" \
    "t = setmetatable({}, {__index = function()\n" \
    "  d = d + 1; leaf(); return table.concat(t, ',', 1, 1)\n" \
    "end})\n" \
    "local function rec() return table.concat(t, ',', 1, 1) end\n"

#define C_OSTIME \
    "local t\n" \
    "t = setmetatable({}, {__index = function()\n" \
    "  d = d + 1; leaf(); return os.time(t)\n" \
    "end})\n" \
    "local function rec() return os.time(t) end\n"

#define C_SORT \
    "local function rec()\n" \
    "  d = d + 1; leaf()\n" \
    "  table.sort({3, 2, 1}, function(a, b) rec() return a < b end)\n" \
    "end\n"

/* a large table on every level: the next level is entered from a
   comparison of two small elements, deep inside the sort */
#define C_SORTBIG \
    "local function rec()\n" \
    "  d = d + 1; leaf()\n" \
    "  local t, done = {}, false\n" \
    "  for i = 1, 600 do t[i] = (i * 7919) % 601 end\n" \
    "  table.sort(t, function(a, b)\n" \
    "    if not done and a + b < 8 then done = true rec() end\n" \
    "    return a < b end)\n" \
    "end\n"

#define C_RESUME \
    "local function rec()\n" \
    "  d = d + 1; leaf()\n" \
    "  local ok, e = coroutine.resume(coroutine.create(rec))\n" \
    "  if not ok then first = first or e end\n" \
    "end\n"

#define C_WRAP \
    "local function rec()\n" \
    "  d = d + 1; leaf()\n" \
    "  coroutine.wrap(rec)()\n" \
    "end\n"

#define C_FORIN \
    "local function rec()\n" \
    "  d = d + 1; leaf()\n" \
    "  for k in rec do end\n" \
    "end\n"

#define C_REQUIRE \
    "local function rec() require('again') end\n" \
    "package.preload.again = function()\n" \
    "  d = d + 1; leaf(); package.loaded.again = nil; rec()\n" \
    "end\n"

#define C_READER \
    "local function rec()\n" \
    "  d = d + 1; leaf()\n" \
    "  local f, e = load(function() rec() end)\n" \
    "  if not f then first = first or e end\n" \
    "end\n"

/* the message handler goes on recursing, at the deepest level */
#define HANDLER \
    "local n = 0\n" \
    "local function again() n = n + 1; leaf()\n" \
    "  local x = string.gsub('x', 'x', again) end\n" \
    "local function handler(m)\n" \
    "  first = first or m; local o, e2 = pcall(again)\n" \
    "  return tostring(e2) end\n"

#define GO_HANDLER \
    "do local ok, e = xpcall(rec, handler)\n" \
    "  if not ok then first = first or e end end\n" \
    "return d, tostring(first)\n"

/* chains that catch their own errors: the handler sits on every level */
#define C_PCALL_H \
    "local function rec()\n" \
    "  d = d + 1; leaf()\n" \
    "  xpcall(rec, handler)\n" \
    "end\n"

#define C_RESUME_H \
    "local function rec()\n" \
    "  d = d + 1; leaf()\n" \
    "  coroutine.resume(coroutine.create(function()\n" \
    "    local o, m = xpcall(rec, handler) end))\n" \
    "end\n"

/* source nested n levels deep, for the parser */
#define PARSE(expr) \
    "local deepest, msg = 0, nil\n" \
    "for _, n in ipairs({10, 25, 50, 100, 150, 190, 199, 400}) do\n" \
    "  local f, e = load(" expr ")\n" \
    "  if f then deepest = n else msg = msg or e end\n" \
    "end\n" \
    "return deepest, tostring(msg)\n"

/* ------------------------------------------------------------------ */

typedef struct {
    const char *name;
    const char *chunk;
    const char *want;       /* part of the message; "nil": no error      */
    int         mindepth;   /* at least this deep with a 128 KB stack    */
    int         fulldepth;  /* at least this deep when the count stops   */
} stkcase;

#define OVF "stack overflow"

/* plain, with work on the deepest levels */
#define CHAIN(nm, body, min, full) \
    { nm,         HEAD NOLEAF body GO, OVF, min, full }, \
    { nm "-leaf", HEAD LEAF body GO,   OVF, min, full }

/* recursion inside the message handler */
#define HDL(nm, body) \
    { nm "-hdl",      HEAD NOLEAF body HANDLER GO_HANDLER, OVF, 5, 0 }, \
    { nm "-hdl-leaf", HEAD LEAF body HANDLER GO_HANDLER,   OVF, 5, 0 }

static const stkcase stkcases[] = {
    CHAIN("pcall", C_PCALL, 30, 196),
    CHAIN("xpcall", C_XPCALL, 30, 196),
    CHAIN("gsub", C_GSUB, 20, 196),
    CHAIN("gsubidx", C_GSUBIDX, 15, 196),
    CHAIN("index", C_INDEX, 20, 196),
    CHAIN("newindex", C_NEWINDEX, 20, 196),
    CHAIN("add", C_ADD, 20, 196),
    CHAIN("concat", C_CONCAT, 20, 196),
    CHAIN("eq", C_EQ, 20, 196),
    CHAIN("lt", C_LT, 20, 196),
    CHAIN("len", C_LEN, 20, 196),
    CHAIN("close", C_CLOSE, 20, 196),
    CHAIN("tostring", C_TOSTRING, 20, 196),
    CHAIN("format", C_FORMAT, 20, 196),
    CHAIN("tconcat", C_TCONCAT, 20, 196),
    CHAIN("ostime", C_OSTIME, 20, 196),
    CHAIN("sort", C_SORT, 20, 196),
    CHAIN("sortbig", C_SORTBIG, 15, 196),
    CHAIN("resume", C_RESUME, 20, 196),
    CHAIN("wrap", C_WRAP, 20, 196),
    CHAIN("forin", C_FORIN, 20, 196),
    CHAIN("require", C_REQUIRE, 15, 98),
    CHAIN("reader", C_READER, 15, 196),

    { "pcall-hdl",      HEAD NOLEAF HANDLER C_PCALL_H GO_HANDLER, OVF, 30, 0 },
    { "pcall-hdl-leaf", HEAD LEAF HANDLER C_PCALL_H GO_HANDLER,   OVF, 30, 0 },
    HDL("gsub", C_GSUB),
    HDL("gsubidx", C_GSUBIDX),
    HDL("format", C_FORMAT),
    { "resume-hdl",      HEAD NOLEAF HANDLER C_RESUME_H GO_HANDLER, OVF, 5, 0 },
    { "resume-hdl-leaf", HEAD LEAF HANDLER C_RESUME_H GO_HANDLER,   OVF, 5, 0 },

    /* a handler that fails itself ends in LUA_ERRERR, not in a crash */
    { "hdl-error", HEAD NOLEAF C_GSUB
      "local ok, e = xpcall(rec, function(m) error(m) end)\n"
      "return d, tostring(e)\n", "error", 20, 0 },
    /* the handler gets to see the overflow */
    { "hdl-traceback", HEAD NOLEAF C_GSUB
      "local ok, e = xpcall(rec, debug.traceback)\n"
      "return d, tostring(e)\n", OVF, 20, 196 },
    { "hdl-trace-pc", HEAD NOLEAF
      "local msg\n"
      "local function rec() d = d + 1\n"
      "  local ok, e = xpcall(rec, debug.traceback)\n"
      "  if not ok then msg = msg or e end end\n"
      "rec()\n"
      "return d, tostring(msg)\n", OVF, 30, 196 },

    /* depths that have to keep working */
    { "min-pcall", HEAD
      "local function rec()\n"
      "  d = d + 1\n"
      "  if d < 30 then assert(pcall(rec)) end\n"
      "end\n"
      "local ok, e = pcall(rec)\n"
      "if not ok then first = e end\n"
      "return d, tostring(first)\n", "nil", 30, 30 },
    { "min-gsub", HEAD
      "local function rec()\n"
      "  d = d + 1\n"
      "  if d < 20 then string.gsub('x', 'x', rec) end\n"
      "end\n"
      "local ok, e = pcall(string.gsub, 'x', 'x', rec)\n"
      "if not ok then first = e end\n"
      "return d, tostring(first)\n", "nil", 20, 20 },
    { "min-dotdot", HEAD
      "local f, e = load('local x = ... return ' .. ('x'):rep(50, ' .. '))\n"
      "if f then d = #f('a') else first = e end\n"
      "return d, tostring(first)\n", "nil", 50, 50 },
    /* every element of this pattern takes one character and nests the
       matcher once more: about 200 levels */
    { "pattern-flat", HEAD
      "d = #string.match(('ab'):rep(150), ('a*b*'):rep(99))\n"
      "return d, tostring(first)\n", "nil", 198, 198 },

    /* uncounted recursion at depth: the matcher has to refuse on its own */
    { "pattern-deep", HEAD
      "local pat, s = ('a*b*'):rep(99), ('ab'):rep(150)\n"
      "local function rec()\n"
      "  d = d + 1\n"
      "  local ok, e = pcall(string.find, s, pat)\n"
      "  if not ok then first = first or e end\n"
      "  pcall(rec)\n"
      "end\n"
      "pcall(rec)\n"
      "return d, tostring(first)\n", "pattern too complex", 30, 0 },
    { "pattern-hdl", HEAD
      "local pat, s = ('a*b*'):rep(99), ('ab'):rep(150)\n"
      "local msg\n"
      "local function rec()\n"
      "  d = d + 1\n"
      "  local ok, e = xpcall(string.find, debug.traceback, s, pat)\n"
      "  if not ok then msg = msg or e end\n"
      "  pcall(rec)\n"
      "end\n"
      "pcall(rec)\n"
      "return d, tostring(msg)\n", OVF "|pattern too complex", 30, 0 },

    /* a file loaded on every level: d counts the loads that worked */
    { "loadfile-deep", HEAD
      "local function rec()\n"
      "  local f, e = loadfile('DD:LUAFIX(SMALL)')\n"
      "  if f and f() == 1 then d = d + 1 else first = first or e end\n"
      "  pcall(rec)\n"
      "end\n"
      "pcall(rec)\n"
      "return d, tostring(first)\n", "nil|" OVF, 30, 190 },

    /* deeply nested source, loaded from deep inside */
    { "src-at-depth", HEAD
      "local src = 'return ' .. ('{'):rep(400) .. ('}'):rep(400)\n"
      "local function rec()\n"
      "  d = d + 1\n"
      "  if d < 30 then assert(pcall(rec))\n"
      "  else local f, e = load(src); first = e end\n"
      "end\n"
      "assert(pcall(rec))\n"
      "return d, tostring(first)\n", OVF, 30, 30 },

    /* 99 nested functions, dumped and loaded again */
    { "dump99", HEAD
      "local src = ('return function() '):rep(99) .. ('end '):rep(99)\n"
      "local f, e = load(src)\n"
      "if f then\n"
      "  local ok, s = pcall(string.dump, f)\n"
      "  if ok then\n"
      "    local g, e2 = load(s)\n"
      "    if g then d = 99 else first = e2 end\n"
      "  else first = s end\n"
      "else first = e end\n"
      "return d, tostring(first)\n", "nil|" OVF, 0, 99 },
    /* dump and load at depth */
    { "dump-deep", HEAD
      "local f = assert(load(('return function() '):rep(20)\n"
      "               .. ('end '):rep(20)))\n"
      "local bin = string.dump(f)\n"
      "local function rec()\n"
      "  d = d + 1\n"
      "  local ok, e = pcall(string.dump, f)\n"
      "  if not ok then first = first or e end\n"
      "  local g, e2 = load(bin)\n"
      "  if not g then first = first or e2 end\n"
      "  pcall(rec)\n"
      "end\n"
      "pcall(rec)\n"
      "return d, tostring(first)\n", OVF, 20, 0 },

    { "src-paren", PARSE("'return ' .. ('('):rep(n) .. '1' .. (')'):rep(n)"),
      OVF, 25, 190 },
    { "src-table", PARSE("'return ' .. ('{'):rep(n) .. ('}'):rep(n)"),
      OVF, 25, 190 },
    { "src-func", PARSE("('return function() '):rep(n) .. ('end '):rep(n)"),
      OVF, 25, 50 },
    { "src-do", PARSE("('do '):rep(n) .. ('end '):rep(n)"), OVF, 50, 190 },
    { "src-if", PARSE("('if x then '):rep(n) .. ('end '):rep(n)"),
      OVF, 50, 190 },
    { "src-unary", PARSE("'return ' .. ('- '):rep(n) .. '1'"), OVF, 50, 190 },
    { "src-not", PARSE("'return ' .. ('not '):rep(n) .. 'x'"), OVF, 50, 190 },
    { "src-pow", PARSE("'return ' .. ('x^'):rep(n) .. 'x'"), OVF, 50, 190 },
    { "src-call", PARSE("'return ' .. ('f('):rep(n) .. (')'):rep(n)"),
      OVF, 25, 100 },
    { "src-index",
      PARSE("'return ' .. ('a['):rep(n) .. '1' .. (']'):rep(n)"),
      OVF, 25, 100 },
    { "src-field",
      PARSE("'return ' .. ('{a='):rep(n) .. '1' .. ('}'):rep(n)"),
      OVF, 25, 190 }
};

#define STK_NCASES ((int)(sizeof(stkcases) / sizeof(stkcases[0])))

/* does msg match one of the '|' separated alternatives in want? */
static int stk_matches(const char *msg, const char *want)
{
    char alt[64];

    while (*want) {
        const char *bar = strchr(want, '|');
        size_t n = bar ? (size_t)(bar - want) : strlen(want);

        memcpy(alt, want, n);
        alt[n] = '\0';
        if (strcmp(alt, "nil") == 0 ? strcmp(msg, "nil") == 0
                                    : strstr(msg, alt) != NULL)
            return 1;
        want += n + (bar ? 1 : 0);
    }
    return 0;
}

/* Run one case in a fresh state.  full: the stack is large enough for the
   count limit to be what stops the recursion. */
static void stk_run(const stkcase *c, int full)
{
    lua_State *L = luaL_newstate();
    const char *msg, *want;
    unsigned peak, size = stk_size();
    int status, depth = 0, mindepth;
    char what[96];

    if (L == NULL) {
        CHECK(0, "luaL_newstate");
        return;
    }
    luaL_openlibs(L);
    stk_paint();
    status = luaL_loadstring(L, c->chunk);
    if (status == LUA_OK)
        status = lua_pcall(L, 0, 2, 0);
    peak = stk_peak();
    if (status == LUA_OK) {
        depth = (int)lua_tointeger(L, -2);
        msg = lua_tostring(L, -1);
    } else
        msg = lua_tostring(L, -1);
    if (msg == NULL)
        msg = "(no message)";

    printf("CASE %-20s peak=%6u left=%7d depth=%3d rc=%d %.60s\n",
           c->name, peak, (int)(size - peak), depth, status, msg);

    mindepth = full ? c->fulldepth : c->mindepth;
    snprintf(what, sizeof(what), "%s: ends as expected", c->name);
    want = c->want;
    if (full && strcmp(c->name, "pattern-deep") == 0)
        want = OVF;         /* room enough: only the count stops it */
    if (full && strcmp(c->name, "dump99") == 0)
        want = "nil";       /* room enough to compile it */
    CHECK(status == LUA_OK && stk_matches(msg, want), what);
    snprintf(what, sizeof(what), "%s: depth %d, at least %d",
             c->name, depth, mindepth);
    CHECK(depth >= mindepth, what);
    snprintf(what, sizeof(what), "%s: 16 KB of the stack stay free", c->name);
    CHECK(peak + STK_DISTANCE <= size, what);
    lua_close(L);
}

#endif /* STKCASES_H */
