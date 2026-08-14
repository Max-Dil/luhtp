#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#include "lunet_db_sqlite3.h"

#define LUNET_SQLITE3_METATABLE "lunet.db.sqlite3"

static const struct luaL_Reg lunet_db_methods[] = {
    {"close", lunet_db_close},
    {"query", lunet_db_query},
    {"exec",  lunet_db_exec},
    {"__gc",  lunet_db_close},
    {NULL, NULL}
};

static const struct luaL_Reg lunet_db_module_funcs[] = {
    {"open",  lunet_db_open},
    {"query", lunet_db_query},
    {"exec",  lunet_db_exec},
    {"close", lunet_db_close},
    {NULL, NULL}
};

LUALIB_API int luaopen_sqlite3(lua_State* L) {
    luaL_newmetatable(L, LUNET_SQLITE3_METATABLE);

    lua_pushvalue(L, -1);
    lua_setfield(L, -2, "__index");

    luaL_setfuncs(L, lunet_db_methods, 0);
    lua_pop(L, 1);

    luaL_newlib(L, lunet_db_module_funcs);
    
    return 1;
}