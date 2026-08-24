#include "lunet_redis.h"

#include <hiredis/hiredis.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "co.h"
#include "trace.h"
#include "lunet_mem.h"
#include "uv.h"

#define LUNET_REDIS_CONN_MT "lunet.redis.conn"

typedef struct {
    redisContext* conn;
    uv_mutex_t mutex;
    int closed;
} lunet_redis_conn_t;


static void lunet_redis_conn_close(lunet_redis_conn_t* wrapper) {
    if (!wrapper) return;

    uv_mutex_lock(&wrapper->mutex);
    if (wrapper->closed) {
        uv_mutex_unlock(&wrapper->mutex);
        return;
    }
    wrapper->closed = 1;
    if (wrapper->conn) {
        redisFree(wrapper->conn);
        wrapper->conn = NULL;
    }
    uv_mutex_unlock(&wrapper->mutex);
}

static void lunet_redis_conn_destroy(lunet_redis_conn_t* wrapper) {
    if (!wrapper) return;
    lunet_redis_conn_close(wrapper);   
    uv_mutex_destroy(&wrapper->mutex);
}

static int conn_gc(lua_State* L) {
    lunet_redis_conn_t* wrapper = (lunet_redis_conn_t*)luaL_checkudata(L, 1, LUNET_REDIS_CONN_MT);
    lunet_redis_conn_destroy(wrapper);
    return 0;
}

static void register_conn_metatable(lua_State* L) {
    if (luaL_newmetatable(L, LUNET_REDIS_CONN_MT)) {
        lua_pushcfunction(L, conn_gc);
        lua_setfield(L, -2, "__gc");

        
        lua_pushvalue(L, -1);
        lua_setfield(L, -2, "__index");

        lua_pushcfunction(L, lunet_redis_command);
        lua_setfield(L, -2, "command");

        lua_pushcfunction(L, lunet_redis_close);
        lua_setfield(L, -2, "close");
    }
    lua_pop(L, 1);
}


static const char *luaL_tolstring_compat(lua_State *L, int idx, size_t *len) {
    if (lua_isstring(L, idx)) {
        lua_pushvalue(L, idx);
        return lua_tolstring(L, -1, len);
    } else if (luaL_callmeta(L, idx, "__tostring")) {
        if (!lua_isstring(L, -1)) {
            luaL_error(L, "'__tostring' must return a string");
        }
        return lua_tolstring(L, -1, len);
    } else {
        luaL_error(L, "value has no string representation");
    }
    return NULL; 
}


typedef struct {
    uv_work_t req;
    lua_State* waiter_L;
    int co_ref;

    char host[256];
    int port;
    int timeout_ms;

    redisContext* conn;
    char err[256];
} redis_open_ctx_t;

static void redis_open_work_cb(uv_work_t* req) {
    redis_open_ctx_t* ctx = (redis_open_ctx_t*)req->data;

    struct timeval timeout = { ctx->timeout_ms / 1000, (ctx->timeout_ms % 1000) * 1000 };
    ctx->conn = redisConnectWithTimeout(ctx->host, ctx->port, timeout);

    if (ctx->conn == NULL || ctx->conn->err) {
        if (ctx->conn) {
            snprintf(ctx->err, sizeof(ctx->err), "%s", ctx->conn->errstr);
            redisFree(ctx->conn);
            ctx->conn = NULL;
        } else {
            snprintf(ctx->err, sizeof(ctx->err), "Connection error: can't allocate redis context");
        }
    }
}

static void redis_open_after_cb(uv_work_t* req, int status) {
    redis_open_ctx_t* ctx = (redis_open_ctx_t*)req->data;
    lua_State* L = ctx->waiter_L;

    
    lua_rawgeti(L, LUA_REGISTRYINDEX, ctx->co_ref);
    lunet_coref_release(L, ctx->co_ref);   

    if (!lua_isthread(L, -1)) {
        lua_pop(L, 1);
        fprintf(stderr, "invalid coroutine in redis.open\n");
        if (ctx->conn) redisFree(ctx->conn);
        lunet_free_nonnull(ctx);
        return;
    }
    lua_State* co = lua_tothread(L, -1);
    lua_pop(L, 1);   

    if (ctx->conn) {
        lunet_redis_conn_t* wrapper = (lunet_redis_conn_t*)lua_newuserdata(co, sizeof(lunet_redis_conn_t));
        wrapper->conn = ctx->conn;
        wrapper->closed = 0;
        uv_mutex_init(&wrapper->mutex);
        luaL_getmetatable(co, LUNET_REDIS_CONN_MT);
        lua_setmetatable(co, -2);
        lua_pushnil(co); 
    } else {
        lua_pushnil(co);
        lua_pushstring(co, ctx->err);
    }

    int rc = lunet_co_resume(co, 2);
    if (rc != 0 && rc != LUA_YIELD) {
        const char* err = lua_tostring(co, -1);
        if (err) fprintf(stderr, "lua_resume error in redis.open: %s\n", err);
        lua_pop(co, 1);
    }

    lunet_free_nonnull(ctx);
}

int lunet_redis_open(lua_State* L) {
    if (lunet_ensure_coroutine(L, "redis.open")) return lua_error(L);

    register_conn_metatable(L);

    redis_open_ctx_t* ctx = lunet_alloc(sizeof(redis_open_ctx_t));
    if (!ctx) {
        lua_pushnil(L);
        lua_pushstring(L, "out of memory");
        return lua_error(L);
    }
    memset(ctx, 0, sizeof(*ctx));
    ctx->waiter_L = L;
    ctx->req.data = ctx;

    const char* host = luaL_optstring(L, 1, "127.0.0.1");
    ctx->port = luaL_optinteger(L, 2, 6379);
    ctx->timeout_ms = luaL_optinteger(L, 3, 1500);
    snprintf(ctx->host, sizeof(ctx->host), "%s", host);

    lunet_coref_create(L, ctx->co_ref);

    int ret = uv_queue_work(uv_default_loop(), &ctx->req, redis_open_work_cb, redis_open_after_cb);
    if (ret < 0) {
        lunet_coref_release(L, ctx->co_ref);
        lunet_free_nonnull(ctx);
        lua_pushnil(L);
        lua_pushfstring(L, "uv_queue_work failed: %s", uv_strerror(ret));
        return lua_error(L);
    }

    return lua_yield(L, 0);
}

int lunet_redis_close(lua_State* L) {
    if (lunet_ensure_coroutine(L, "redis.close")) return lua_error(L);

    lunet_redis_conn_t* wrapper = (lunet_redis_conn_t*)luaL_checkudata(L, 1, LUNET_REDIS_CONN_MT);
    if (!wrapper) return 0;

    lunet_redis_conn_close(wrapper);   

    lua_pushboolean(L, 1);
    return 1;
}


typedef struct {
    uv_work_t req;
    lua_State* waiter_L;
    int co_ref;

    lunet_redis_conn_t* wrapper;

    int argc;
    char** argv;
    size_t* argvlen;

    redisReply* reply;
    char err[256];
} redis_cmd_ctx_t;

static void redis_cmd_work_cb(uv_work_t* req) {
    redis_cmd_ctx_t* ctx = (redis_cmd_ctx_t*)req->data;

    uv_mutex_lock(&ctx->wrapper->mutex);
    if (ctx->wrapper->closed || !ctx->wrapper->conn) {
        snprintf(ctx->err, sizeof(ctx->err), "connection is closed");
        uv_mutex_unlock(&ctx->wrapper->mutex);
        return;
    }

    ctx->reply = redisCommandArgv(ctx->wrapper->conn, ctx->argc,
                                  (const char**)ctx->argv, ctx->argvlen);
    if (ctx->reply == NULL) {
        snprintf(ctx->err, sizeof(ctx->err), "%s", ctx->wrapper->conn->errstr);
    }

    uv_mutex_unlock(&ctx->wrapper->mutex);
}


static void push_redis_reply(lua_State* L, redisReply* reply) {
    if (!reply) {
        lua_pushnil(L);
        return;
    }
    switch (reply->type) {
        case REDIS_REPLY_INTEGER:
            lua_pushinteger(L, reply->integer);
            break;
        case REDIS_REPLY_STRING:
        case REDIS_REPLY_STATUS:
        case REDIS_REPLY_ERROR:
            lua_pushlstring(L, reply->str, reply->len);
            break;
        case REDIS_REPLY_ARRAY:
            lua_newtable(L);
            for (size_t i = 0; i < reply->elements; i++) {
                push_redis_reply(L, reply->element[i]);
                lua_rawseti(L, -2, i + 1);
            }
            break;
        case REDIS_REPLY_NIL:
        default:
            lua_pushnil(L);
            break;
    }
}

static void redis_cmd_after_cb(uv_work_t* req, int status) {
    redis_cmd_ctx_t* ctx = (redis_cmd_ctx_t*)req->data;
    lua_State* L = ctx->waiter_L;

    lua_rawgeti(L, LUA_REGISTRYINDEX, ctx->co_ref);
    lunet_coref_release(L, ctx->co_ref);

    if (!lua_isthread(L, -1)) {
        lua_pop(L, 1);
        fprintf(stderr, "invalid coroutine in redis.command\n");
        goto cleanup;
    }
    lua_State* co = lua_tothread(L, -1);
    lua_pop(L, 1);   

    if (ctx->err[0] != '\0') {
        lua_pushnil(co);
        lua_pushstring(co, ctx->err);
    } else if (ctx->reply && ctx->reply->type == REDIS_REPLY_ERROR) {
        lua_pushnil(co);
        lua_pushlstring(co, ctx->reply->str, ctx->reply->len);
    } else {
        push_redis_reply(co, ctx->reply);
        lua_pushnil(co);
    }

    int rc = lunet_co_resume(co, 2);
    if (rc != 0 && rc != LUA_YIELD) {
        const char* err = lua_tostring(co, -1);
        if (err) fprintf(stderr, "lua_resume error in redis.command: %s\n", err);
        lua_pop(co, 1);
    }

cleanup:
    if (ctx->reply) freeReplyObject(ctx->reply);

    for (int i = 0; i < ctx->argc; i++) {
        lunet_free_nonnull(ctx->argv[i]);
    }
    lunet_free_nonnull(ctx->argv);
    lunet_free_nonnull(ctx->argvlen);
    lunet_free_nonnull(ctx);
}

int lunet_redis_command(lua_State* L) {
    if (lunet_ensure_coroutine(L, "redis.command")) return lua_error(L);

    lunet_redis_conn_t* wrapper = (lunet_redis_conn_t*)luaL_checkudata(L, 1, LUNET_REDIS_CONN_MT);

    int argc = lua_gettop(L) - 1;
    if (argc < 1) {
        lua_pushnil(L);
        lua_pushstring(L, "redis.command requires at least one argument (command name)");
        return 2;
    }

    redis_cmd_ctx_t* ctx = lunet_alloc(sizeof(redis_cmd_ctx_t));
    if (!ctx) return luaL_error(L, "out of memory");
    memset(ctx, 0, sizeof(*ctx));

    ctx->waiter_L = L;
    ctx->req.data = ctx;
    ctx->wrapper = wrapper;
    ctx->argc = argc;

    ctx->argv = lunet_alloc(sizeof(char*) * argc);
    ctx->argvlen = lunet_alloc(sizeof(size_t) * argc);
    if (!ctx->argv || !ctx->argvlen) {
        lunet_free_nonnull(ctx->argv);
        lunet_free_nonnull(ctx->argvlen);
        lunet_free_nonnull(ctx);
        return luaL_error(L, "out of memory");
    }

    for (int i = 0; i < argc; i++) {
        size_t len;
        const char* str = luaL_tolstring_compat(L, i + 2, &len);
        ctx->argv[i] = lunet_alloc(len + 1);
        if (!ctx->argv[i]) {
            for (int j = 0; j < i; j++) lunet_free_nonnull(ctx->argv[j]);
            lunet_free_nonnull(ctx->argv);
            lunet_free_nonnull(ctx->argvlen);
            lunet_free_nonnull(ctx);
            lua_pop(L, 1);
            return luaL_error(L, "out of memory allocating arg strings");
        }
        memcpy(ctx->argv[i], str, len);
        ctx->argv[i][len] = '\0';
        ctx->argvlen[i] = len;
        lua_pop(L, 1);
    }

    lunet_coref_create(L, ctx->co_ref);

    int ret = uv_queue_work(uv_default_loop(), &ctx->req, redis_cmd_work_cb, redis_cmd_after_cb);
    if (ret < 0) {
        lunet_coref_release(L, ctx->co_ref);
        for (int i = 0; i < argc; i++) lunet_free_nonnull(ctx->argv[i]);
        lunet_free_nonnull(ctx->argv);
        lunet_free_nonnull(ctx->argvlen);
        lunet_free_nonnull(ctx);
        lua_pushnil(L);
        lua_pushfstring(L, "uv_queue_work failed: %s", uv_strerror(ret));
        return 2;
    }

    return lua_yield(L, 0);
}


static const struct luaL_Reg lunet_redis_module_funcs[] = {
    {"open",    lunet_redis_open},
    {"command", lunet_redis_command},
    {"close",   lunet_redis_close},
    {NULL, NULL}
};

LUALIB_API int luaopen_redis(lua_State* L) {
    lua_newtable(L);
    luaL_register(L, NULL, lunet_redis_module_funcs);
    return 1;
}