#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#include "lunet_db_postgres.h"

#define LUNET_POSTGRES_METATABLE "lunet.db.postgres"

static const struct luaL_Reg lunet_db_methods[] = {
    {"close",        lunet_db_close},
    {"query",        lunet_db_query},
    {"exec",         lunet_db_exec},
    {"query_params", lunet_db_query_params},
    {"exec_params",  lunet_db_exec_params},
    {"__gc",         lunet_db_close},
    {NULL, NULL}
};

static const struct luaL_Reg lunet_db_module_funcs[] = {
    {"open", lunet_db_open},
    {NULL, NULL}
};

LUALIB_API int luaopen_postgres(lua_State* L) {
    luaL_newmetatable(L, LUNET_POSTGRES_METATABLE);

    lua_pushvalue(L, -1);
    lua_setfield(L, -2, "__index");

    luaL_setfuncs(L, lunet_db_methods, 0);
    lua_pop(L, 1);

    luaL_newlib(L, lunet_db_module_funcs);
    
    return 1;
}