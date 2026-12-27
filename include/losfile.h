/*
** $Id: losfile.h $
** 'os.remove' and 'os.rename'
** See Copyright Notice in lua.h
*/

#ifndef losfile_h
#define losfile_h

#include "lua.h"

LUAI_FUNC int luai_osremove (lua_State *L)								asm("LUAOS001");
LUAI_FUNC int luai_osrename (lua_State *L)								asm("LUAOS002");

#endif
