/*  lua-zdb -- Lua wrapper for libzdb

    Copyright (C) 2026 Предраг Јовановић
    SPDX-FileCopyrightText: 2026 Предраг Јовановић
    SPDX-License-Identifier: GPL-3.0-or-later

    Look at the COPYING file for more information.
*/

#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>

#include <zdb/zdb.h>

#include <string.h>

#define POOL_MT "zdb.ConnectionPool"
#define CONN_MT "zdb.Connection"
#define URL_MT "zdb.URL"

typedef struct {
    void *handle;
} LuaHandle;

static ConnectionPool_T check_pool(lua_State *L, int idx) {
    LuaHandle *ud = luaL_checkudata(L, idx, POOL_MT);
    if (!ud->handle)
        luaL_error(L, "ConnectionPool is already freed.");
    return ud->handle;
}

static Connection_T check_conn(lua_State *L, int idx) {
    LuaHandle *ud = luaL_checkudata(L, idx, CONN_MT);
    if (!ud->handle)
        luaL_error(L, "Connection is already returned.");
    return ud->handle;
}

static void push_handle(lua_State *L, void *handle, const char *meta) {
    LuaHandle *ud = lua_newuserdata(L, sizeof(*ud));
    ud->handle = handle;
    luaL_getmetatable(L, meta);
    lua_setmetatable(L, -2);
}

static int l_version(lua_State *L) {
    lua_pushstring(L, ConnectionPool_version());
    return 1;
}

/*
--------------
ConnectionPool
--------------
*/

/* zdb.ConnectionPool(url) -> pool */
static int l_pool_new(lua_State *L) {
    const char *url_str = luaL_checkstring(L, 1);
    ConnectionPool_T pool;
    URL_T url;

    if (!(url = URL_new(url_str)))
        return luaL_error(L, "Failed to parse URL: %s", url_str);

    if (!(pool = ConnectionPool_new(url))) {
        URL_free(&url);
        return luaL_error(L, "Failed to create ConnectionPool");
    }

    push_handle(L, pool, POOL_MT);
    return 1;
}

/* pool:free() */
static int l_pool_free(lua_State *L) {
    LuaHandle *ud = luaL_checkudata(L, 1, POOL_MT);

    if (ud->handle) {
        ConnectionPool_free((ConnectionPool_T *)&ud->handle);
        ud->handle = NULL;
    }

    return 0;
}

static int l_pool__gc(lua_State *L) { return l_pool_free(L); }

/* pool.type -> string */
static int l_pool_getType(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);

    switch (ConnectionPool_getType(pool)) {
        /* clang-format off */
    case MYSQL_TYPE:      lua_pushliteral(L, "mysql");      break;
    case POSTGRESQL_TYPE: lua_pushliteral(L, "postgresql"); break;
    case SQLITE_TYPE:     lua_pushliteral(L, "sqlite");     break;
    case ORACLE_TYPE:     lua_pushliteral(L, "oracle");     break;
    default:              lua_pushliteral(L, "unknown");    break;
        /* clang-format on */
    }

    return 1;
}

/* pool.url -> url userdata */
static int l_pool_getURL(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    URL_T url = ConnectionPool_getURL(pool);
    push_handle(L, url, URL_MT);
    return 1;
}

/* pool.initial = number */
static int l_pool_setInitialConnections(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    int n = (int)luaL_checkinteger(L, 3);
    ConnectionPool_setInitialConnections(pool, n);
    return 0;
}

/* pool.initial */
static int l_pool_getInitialConnections(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    lua_pushinteger(L, ConnectionPool_getInitialConnections(pool));
    return 1;
}

/* pool.maximum = number */
static int l_pool_setMaxConnections(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    int n = (int)luaL_checkinteger(L, 3);
    ConnectionPool_setMaxConnections(pool, n);
    return 0;
}

/* pool.maximum */
static int l_pool_getMaxConnections(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    lua_pushinteger(L, ConnectionPool_getMaxConnections(pool));
    return 1;
}

/* pool.timeout = seconds */
static int l_pool_setConnectionTimeout(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    int t = (int)luaL_checkinteger(L, 3);
    ConnectionPool_setConnectionTimeout(pool, t);
    return 0;
}

/* pool.timeout */
static int l_pool_getConnectionTimeout(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    lua_pushinteger(L, ConnectionPool_getConnectionTimeout(pool));
    return 1;
}

/* pool.reaper = interval */
static int l_pool_setReaper(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    int interval = (int)luaL_checkinteger(L, 3);
    ConnectionPool_setReaper(pool, interval);
    return 0;
}

/* pool:start() */
static int l_pool_start(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    ConnectionPool_start(pool);
    return 0;
}

/* pool:stop() */
static int l_pool_stop(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    ConnectionPool_stop(pool);
    return 0;
}

/* pool:try_connect() -> Connection | nil */
static int l_pool_getConnection(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    Connection_T c;

    if (!(c = ConnectionPool_getConnection(pool))) {
        lua_pushnil(L);
        return 1;
    }

    push_handle(L, c, CONN_MT);
    return 1;
}

/* pool:connect() -> Connection */
static int l_pool_getConnectionOrException(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    Connection_T c = NULL;

    TRY c = ConnectionPool_getConnectionOrException(pool);
    CATCH(SQLException)
    return luaL_error(
        L, "getConnectionOrException: %s", Exception_frame.message
    );
    END_TRY;

    push_handle(L, c, CONN_MT);
    return 1;
}

/* pool:return(conn) */
static int l_pool_returnConnection(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    Connection_T conn = check_conn(L, 2);
    ConnectionPool_returnConnection(pool, conn);

    LuaHandle *ud = lua_touserdata(L, 2);
    ud->handle = NULL;
    return 0;
}

/* pool:reap() -> n */
static int l_pool_reapConnections(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    lua_pushinteger(L, ConnectionPool_reapConnections(pool));
    return 1;
}

/* pool.size */
static int l_pool_size(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    lua_pushinteger(L, ConnectionPool_size(pool));
    return 1;
}

/* pool.active */
static int l_pool_active(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    lua_pushinteger(L, ConnectionPool_active(pool));
    return 1;
}

/* pool.full */
static int l_pool_isFull(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    lua_pushboolean(L, (int)ConnectionPool_isFull(pool));
    return 1;
}

/* pool.handle */
static int l_pool_getHandle(lua_State *L) {
    ConnectionPool_T pool = check_pool(L, 1);
    lua_pushlightuserdata(L, pool);
    return 1;
}

/* Old handle is not freed! */
static int l_pool_setHandle(lua_State *L) {
    LuaHandle *ud = luaL_checkudata(L, 1, POOL_MT);
    void *handle = lua_touserdata(L, 3);
    ud->handle = handle;
    return 0;
}

static int l_pool__tostring(lua_State *L) {
    LuaHandle *ud = luaL_checkudata(L, 1, POOL_MT);
    if (ud->handle)
        lua_pushfstring(L, "ConnectionPool(%p)", (void *)ud->handle);
    else
        lua_pushliteral(L, "ConnectionPool(freed)");
    return 1;
}

static int call_method(lua_State *L, const char *obj, luaL_Reg *methods) {
    const char *str = luaL_checkstring(L, 2);

    for (int i = 0; methods[i].name; i++)
        if (0 == strcmp(str, methods[i].name))
            return methods[i].func(L);

    return luaL_error(L, "Unknown %s getter function '%s'.", obj, str);
}

static int l_pool__index(lua_State *L) {
    static luaL_Reg getters[] = {
        { "type", l_pool_getType },
        { "url", l_pool_getURL },
        { "initial", l_pool_getInitialConnections },
        { "maximum", l_pool_getMaxConnections },
        { "timeout", l_pool_getConnectionTimeout },
        { "size", l_pool_size },
        { "active", l_pool_active },
        { "full", l_pool_isFull },
        { "handle", l_pool_getHandle },
        { 0 },
    };

    return call_method(L, "ConnectionPool_T", getters);
}

static int l_pool__newindex(lua_State *L) {
    static luaL_Reg setters[] = {
        { "initial", l_pool_setInitialConnections },
        { "maximum", l_pool_setMaxConnections },
        { "timeout", l_pool_setConnectionTimeout },
        { "reaper", l_pool_setReaper },
        { "handle", l_pool_setHandle },
        { 0 },
    };

    return call_method(L, "ConnectionPool_T", setters);
}

static const luaL_Reg pool_methods[] = {
    { "try_connect", l_pool_getConnection },
    { "connect", l_pool_getConnectionOrException },
    { "free", l_pool_free },
    { "start", l_pool_start },
    { "stop", l_pool_stop },
    { "return", l_pool_returnConnection },
    { "reap", l_pool_reapConnections },
    { "__tostring", l_pool__tostring },
    { "__gc", l_pool__gc },
    { "__index", l_pool__index },
    { "__newindex", l_pool__newindex },
    { NULL, NULL }
};
