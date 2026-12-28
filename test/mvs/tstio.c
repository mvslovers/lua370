/*
 * tstio.c - TSTIO: what a script sees of the C library's data set I/O.
 *
 * The data sets are <userid>.LUATEST.*; they are created at the start and
 * deleted at the end.  "S" is FB 80, "V" is VB 84, "FULL" is one track
 * without secondary space, "P" is a library with the member A.
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <mbtcheck.h>
#include <mvs/dynalloc.h>
#include <mvs/racf.h>
#include <ibm/mvs/ihaacee.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#define DSNSIZE 60              /* quoted name, or DD:name */

#define FB80 "w,recfm=fb,lrecl=80,blksize=800,space=trk(1,1)"

static char hlq[24];            /* 'USERID.LUATEST without the final quote */
static char baddd[9];           /* the DD of BAD */

static const char helpers[] =
    "function dsn(n) return HLQ .. '.' .. n .. \"'\" end\n"
    "function put(n, mode, ...)\n"
    "  local f = assert(io.open(dsn(n), mode))\n"
    "  assert(f:write(...)); assert(f:close())\n"
    "end\n"
    "function get(n)\n"
    "  local t = {}\n"
    "  for l in io.lines(dsn(n)) do t[#t + 1] = l:gsub(' +$', '') end\n"
    "  return table.concat(t, '|')\n"
    "end\n"
    "function is(what, got, want)\n"
    "  if got == want then return true end\n"
    "  print('  ' .. what .. ': ' .. tostring(got)\n"
    "        .. ', expected ' .. tostring(want))\n"
    "  return false\n"
    "end\n";

/* A full data set is an error of write(), and the stream stays refused. */
static const char full[] =
    "local f = assert(io.open(dsn('FULL'), 'w'))\n"
    "local rec, n, ok, msg, code = ('x'):rep(79) .. '\\n', 0\n"
    "repeat ok, msg, code = f:write(rec); n = n + 1\n"
    "until not ok or n > 5000\n"
    "print('  ' .. n .. ' writes: ' .. tostring(msg))\n"
    "local again = 0\n"
    "for i = 1, 50 do\n"
    "  local o, _, c = f:write(rec)\n"
    "  if o == nil and c == 28 then again = again + 1 end\n"
    "end\n"
    "f:close()\n"
    "return is('errno', code, 28) and is('refused', again, 50)\n";

static const char append[] =
    "put('S', 'w', 'L1\\n'); put('S', 'a', 'L2\\n')\n"
    "return is('records', get('S'), 'L1|L2')\n";

static const char member[] =
    "local f, _, code = io.open(dsn('P(A)'), 'a')\n"
    "if f then f:close() end\n"
    "put('P(B)', 'a', 'NEW\\n')\n"
    "return is('open', f, nil) and is('errno', code, 45)\n"
    "   and is('A', get('P(A)'), 'OLD') and is('B', get('P(B)'), 'NEW')\n";

static const char empty[] =
    "put('S', 'w', 'a\\n\\nb\\n'); put('V', 'w', 'a\\n\\nb\\n')\n"
    "return is('FB', get('S'), 'a||b') and is('VB', get('V'), 'a||b')\n";

static const char seek[] =
    "local function pos(n)\n"
    "  local f = assert(io.open(dsn(n), 'w'))\n"
    "  f:write('L1\\n')\n"
    "  local cur, fin = f:seek('cur'), f:seek('end')\n"
    "  local back, _, code = f:seek('set', 0)\n"
    "  f:write('L2\\n'); f:close()\n"
    "  return table.concat({cur, fin, tostring(back), tostring(code)}, ' ')\n"
    "end\n"
    "return is('FB', pos('S'), '81 81 nil 29') and is('S', get('S'), 'L1|L2')\n"
    "   and is('VB', pos('V'), '3 3 nil 29') and is('V', get('V'), 'L1|L2')\n";

static const char direction[] =
    "local f = assert(io.open(dsn('S'), 'w'))\n"
    "f:write('L1\\n')\n"
    "local r = f:read(); f:write('L2\\n'); f:close()\n"
    "f = assert(io.open(dsn('S'), 'r'))\n"
    "local w, _, code = f:write('X')\n"
    "local l = (f:read() or ''):gsub(' +$', ''); f:close()\n"
    "return is('read', r, nil) and is('write', w, nil)\n"
    "   and is('errno', code, 9) and is('line', l, 'L1')\n"
    "   and is('records', get('S'), 'L1|L2')\n";

static const char update[] =
    "put('S', 'w', 'L1\\nL2\\nL3\\n')\n"
    "local f = assert(io.open(dsn('S'), 'r+'))\n"
    "f:seek('set', 81); local ok = f:write('XX\\n'); f:close()\n"
    "return is('write', ok ~= nil, true)\n"
    "   and is('records', get('S'), 'L1|XX|L3')\n";

/* BAD has three blocks, all longer than the block size it is open with.
   A read fails with EIO and the next one goes on behind the bad block, so
   the first block is for read(), the second for lines(), the third for
   read() again, and then the file ends. */
static const char badread[] =
    "local n, r, _, code = 0, BAD:read()\n"
    "local ok, msg = pcall(function()\n"
    "  for l in BAD:lines() do\n"
    "    n = n + 1; if n > 100 then error('does not end') end\n"
    "  end\n"
    "end)\n"
    "print('  ' .. n .. ' lines, ' .. tostring(msg))\n"
    "local r3, _, code3 = BAD:read()\n"
    "local r4, _, code4 = BAD:read()\n"
    "return is('read 1', r, nil) and is('errno 1', code, 5)\n"
    "   and is('lines ok', ok, false) and is('lines', n, 0)\n"
    "   and is('read 3', r3, nil) and is('errno 3', code3, 5)\n"
    "   and is('read 4', r4, nil) and is('errno 4', code4, nil)\n";

static const struct {
    const char *chunk;
    const char *what;
} cases[] = {
    { full,      "write to a full data set: ENOSPC, then refused" },
    { append,    "mode a appends to a sequential data set" },
    { member,    "mode a: existing member refused, new one created" },
    { empty,     "an empty line is a record" },
    { seek,      "seek on a file opened for writing" },
    { direction, "read on w and write on r are refused" },
    { update,    "mode r+ overwrites in place" },
    { badread,   "a read error is reported and ends lines()" }
};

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

/* buf has DSNSIZE bytes */
static char *dsname(char *buf, const char *name)
{
    snprintf(buf, DSNSIZE, "%s.%s'", hlq, name);
    return buf;
}

/* create a data set, with one line of text if there is any */
static int make(const char *name, const char *mode, const char *text)
{
    char  dsn[DSNSIZE];
    FILE *f = fopen(dsname(dsn, name), mode);
    int   ok;

    if (f == NULL) {
        printf("  %s: %s\n", dsn, strerror(errno));
        return 0;
    }
    ok = text == NULL || fputs(text, f) >= 0;
    return fclose(f) == 0 && ok;
}

static int close_bad(lua_State *L)
{
    fclose(((luaL_Stream *)lua_touserdata(L, 1))->f);
    lua_pushboolean(L, 1);
    return 1;
}

/* the global BAD: blocks of 800 and 400 read as blocks of 80.  A block size
   in the mode counts for a DD only. */
static int open_bad(lua_State *L)
{
    char         dsn[DSNSIZE];
    luaL_Stream *p = (luaL_Stream *)lua_newuserdata(L, sizeof(*p));

    p->closef = NULL;
    luaL_setmetatable(L, LUA_FILEHANDLE);
    dsname(dsn, "BAD");
    dsn[strlen(dsn) - 1] = 0;                   /* no quotes here */
    if (__dsalcf(baddd, "DSN=%s;DISP=SHR", dsn + 1) != 0) {
        printf("  %s: not allocated\n", dsn + 1);
        return 0;
    }
    snprintf(dsn, sizeof(dsn), "DD:%s", baddd);
    p->f = fopen(dsn, "r,recfm=fb,lrecl=80,blksize=80");
    if (p->f == NULL) {
        printf("  %s: %s\n", dsn, strerror(errno));
        return 0;
    }
    p->closef = close_bad;
    lua_setglobal(L, "BAD");
    return 1;
}

int main(int argc, char **argv)
{
    static const char bad[] =                   /* 25 records, 3 blocks */
        "1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n13\n14\n15\n16\n17\n"
        "18\n19\n20\n21\n22\n23\n24\n25\n";
    static const char *const names[] = { "S", "V", "FULL", "P", "BAD" };
    lua_State *L = luaL_newstate();
    ACEE      *acee = racf_get_acee();
    char       dsn[DSNSIZE];
    unsigned   i;

    (void)argc;
    (void)argv;
    printf("=== lua370 data set I/O ===\n");
    CHECK(L != NULL && acee != NULL, "Lua state and userid");
    if (L == NULL || acee == NULL)
        return mbt_test_summary("TSTIO");
    luaL_openlibs(L);
    snprintf(dsn, sizeof(dsn), "%.*s", acee->aceeuser[0], acee->aceeuser + 1);
    snprintf(hlq, sizeof(hlq), "'%.*s.LUATEST", (int)strcspn(dsn, " "), dsn);
    lua_pushstring(L, hlq);
    lua_setglobal(L, "HLQ");
    CHECK(luaL_dostring(L, helpers) == LUA_OK, "helpers");

    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        remove(dsname(dsn, names[i]));          /* left over from a run */

    CHECK(make("S", FB80, NULL), "create S");
    CHECK(make("V", "w,recfm=vb,lrecl=84,blksize=840,space=trk(1,1)", NULL),
          "create V");
    CHECK(make("FULL", "w,recfm=fb,lrecl=80,blksize=800,space=trk(1,0)",
               NULL), "create FULL");
    CHECK(make("P(A)", "w,recfm=fb,lrecl=80,blksize=800,space=trk(1,1,5)",
               "OLD\n"), "create P(A)");
    CHECK(make("BAD", FB80, bad), "create BAD");
    CHECK(open_bad(L), "open BAD with a short block size");

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
        CHECK(run(L, cases[i].chunk), cases[i].what);

    lua_close(L);                               /* closes BAD */
    if (baddd[0])
        CHECK(__dsfree(baddd) == 0, "free the DD of BAD");
    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        CHECK(remove(dsname(dsn, names[i])) == 0, "delete");
    return mbt_test_summary("TSTIO");
}
