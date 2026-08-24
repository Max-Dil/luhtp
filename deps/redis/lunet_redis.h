#ifndef LUNET_REDIS_H
#define LUNET_REDIS_H

#include "lunet_lua.h"

LUALIB_API int luaopen_redis(lua_State* L);

int lunet_redis_open(lua_State* L);
int lunet_redis_command(lua_State* L);
int lunet_redis_close(lua_State* L);

#endif /* LUNET_REDIS_H */