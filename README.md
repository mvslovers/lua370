# Lua370

**Lua370** is a port of the Lua 5.4 scripting engine for IBM MVS 3.8j, originally created by Michael Dean Rayborn. It provides both a **standalone interpreter** (`LUA`) and **bytecode compiler** (`LUAC`) as MVS load modules, and an **embeddable C library** (`liblua370.a`) for building Lua into other MVS programs (e.g. an HTTPD CGI). It runs on Hercules-emulated systems.

This project is maintained as part of the [mvslovers](https://github.com/mvslovers) community.

## Features

- Standalone `LUA` interpreter and `LUAC` bytecode compiler (load modules)
- Embeddable C library (`liblua370.a`) for other MVS C applications (e.g. HTTPD CGI)
- Full Lua 5.4 language support (C89 mode)
- Standard libraries: base, coroutine, debug, I/O, math, OS, string, table, UTF-8
- Dynamic module loading
- EBCDIC-compatible (the lexer uses `LUA_USE_CTYPE=1` for EBCDIC source)

## Console commands with `os.herc`

`os.herc(cmd)` issues a Hercules command and returns its reply as a string.
The program must be APF authorized. Without a reply it returns nil.

- A command can be up to 255 characters long. A longer one is not issued;
  the function returns a message instead.
- A reply can be up to 3807 characters long. If it is longer, the function
  returns the first 3807 characters and, as a second result, the number of
  characters that did not fit.

## Recursion and the C stack

Calls that nest on the C stack (`pcall`, metamethods, `string.gsub` callbacks,
`coroutine.resume`, `table.sort` comparators, the parser and the like) are
limited twice: by their number (`LUAI_MAXCCALLS`, 200) and by the C stack the
program actually has. Whichever is reached first ends the recursion with a
catchable Lua error, "C stack overflow" (a deeply recursing pattern: "pattern
too complex"; with `xpcall` the message handler then sees "C stack overflow").

The second limit reads the size of the stack at run time, so a program chooses
its depth with the size of its stack (`unsigned __stklen = 128 * 1024;`; the
default of the C library is 256 KB). The last 32 KB of the stack are kept back
for the work done on the deepest level and for the message handler; a program
with less than 64 KB keeps back half of its stack.

`lua_dump` walks nested functions and can therefore raise "C stack overflow",
although the Lua manual says it raises no errors: a C program should call it
in protected mode.

**Restriction:** code running in a `cthread`, or in a module started through
`@@crtm`, is on a stack of its own, whose bounds are not available. There only
the count limit applies, so give it enough stack for 200 nested calls.

The tests in `test/mvs/` measure this on MVS (`mbt test --mvs`).

## File names in `os.remove` and `os.rename`

Both functions act on exactly one name. If a name contains `*`, they return
nil, an error message and an error number, and nothing is done; `os.rename`
checks both names. All other names are passed to the C library. It refuses,
with error number 22, a name with a character that no data set name has, such as
a blank (also one in front of the name) or a comma, and a name of more than 44
characters. A name that passes this check can still fail, for example because
the data set does not exist or a qualifier has more than 8 characters. There is
no error number of its own then: the message and the number are left over from
an earlier call.

## Building

Lua370 builds with [mbt](https://github.com/mvslovers/mbt) **3** (MVS Build
Tools). The whole build runs **on the host** with the **cc370** toolchain and
produces the `LUA`/`LUAC` load modules and the static library — nothing needs to
run on MVS to build it.

### Prerequisites

- The **cc370** host toolchain, 1.6.5 or later (a GCC 3.4.6 fork: `cc370`,
  `as370`, `ar370`, `ld370`), with the **libc370** 2.30.3 or later sysroot
  installed into it (the C runtime plus `mvs/racf.h` / `ibm/mvs/ihaacee.h`).
- **mbt** 3.0 on your `PATH` (a single binary from the
  [mbt releases](https://github.com/mvslovers/mbt/releases)). `mbt doctor`
  checks the toolchain, the sysroot and the MVS connection (it logs on).

### Clone

```bash
git clone https://github.com/mvslovers/lua370.git
cd lua370
```

### Build

```bash
mbt build         # build the LUA + LUAC load modules (on the host)
mbt build --all   # the modules + the liblua370.a library archive
mbt deploy        # XMIT + upload + RECEIVE the modules into LUA370.DEV.LINKLIB (touches MVS)
mbt package       # dist/: <ver>-load (modules) + <ver>-lib (archive + headers)
mbt test          # host tests; mbt test --mvs runs all tests on MVS
mbt clean         # remove build/ and dist/
```

Everything compiles on the host with `cc370`/`ar370`/`ld370`; only `mbt deploy`
needs an MVS connection. mbt finds the MVS system in `~/.mbt/targets.toml`,
set up once per machine with `mbt target import` (see mbt's
`docs/MIGRATION.md`, section 5).

### Using lua370 as a dependency

lua370 also ships an embeddable **library** — link it from another mbt
project (e.g. **httplua**) by declaring it in that project's `mbt.toml`
(`project.toml` under mbt 2):

```toml
[dependencies]
"mvslovers/lua370" = ">=1.2.0-dev"
```

`mbt deps` then stages `liblua370.a` plus the public headers (`lua.h`,
`luaconf.h`, `lualib.h`, `lauxlib.h`, `lua.hpp`, `lprefix.h`) under `.mbt/deps/lua370/`, and
the consuming build links the archive by autocall.

## Project Structure

```
app/          Standalone mains (lua.c -> LUA, luac.c -> LUAC)
src/          Lua 5.4 core + standard libraries (the shared core + the library)
include/      Header files (public Lua API + internals)
mbt.toml      mbt project definition (kind = application; modules + [internal] + [lib])
```

## Acknowledgments

This project was created by Michael Dean Rayborn, who has contributed several tools used within the MVS 3.8j open-source ecosystem.

Lua is originally developed by Roberto Ierusalimschy, Waldemar Celes, and Luiz Henrique de Figueiredo at PUC-Rio.

## License

This project is licensed under the [MIT License](LICENSE).
