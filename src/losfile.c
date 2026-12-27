/*
** $Id: losfile.c $
** 'os.remove' and 'os.rename'
** See Copyright Notice in lua.h
**
** Apart from loslib.c, which only builds for MVS, so that a host test can
** run these two.
*/

#define losfile_c
#define LUA_LIB

#include "lprefix.h"


#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "lua.h"

#include "lauxlib.h"
#include "losfile.h"


/*
** Both functions act on exactly one name. A name with a '*' in it is not
** a single name.
*/
static int issinglename (const char *name) {
  return strchr(name, '*') == NULL;
}


/* same three results as 'luaL_fileresult' for a failure */
static int notsinglename (lua_State *L, const char *name) {
  luaL_pushfail(L);
  lua_pushfstring(L, "%s: not a single name ('*' is not allowed)", name);
  lua_pushinteger(L, EINVAL);
  return 3;
}


int luai_osremove (lua_State *L) {
  const char *filename = luaL_checkstring(L, 1);
  if (!issinglename(filename))
    return notsinglename(L, filename);
  return luaL_fileresult(L, remove(filename) == 0, filename);
}


int luai_osrename (lua_State *L) {
  const char *fromname = luaL_checkstring(L, 1);
  const char *toname = luaL_checkstring(L, 2);
  if (!issinglename(fromname))
    return notsinglename(L, fromname);
  if (!issinglename(toname))
    return notsinglename(L, toname);
  return luaL_fileresult(L, rename(fromname, toname) == 0, NULL);
}
