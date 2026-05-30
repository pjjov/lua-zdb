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

#define ConnectionPool_MT "zdb.ConnectionPool"
#define Connection_MT "zdb.Connection"
#define URL_MT "zdb.URL"

typedef struct {
    void *handle;
} LuaHandle;

static ConnectionPool_T check_ConnectionPool(lua_State *L, int idx) {
    LuaHandle *ud = luaL_checkudata(L, idx, ConnectionPool_MT);
    if (!ud->handle)
        luaL_error(L, "ConnectionPool is already freed.");
    return ud->handle;
}

static Connection_T check_Connection(lua_State *L, int idx) {
    LuaHandle *ud = luaL_checkudata(L, idx, Connection_MT);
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

#define SETTER__INT(DECL, TYPEDECL, CHECKTYPE, FN, META) \
    static int DECL(lua_State *L) {                      \
        TYPEDECL obj = CHECKTYPE(L, 1);                  \
        int value = (int)luaL_checkinteger(L, 3);        \
        FN(obj, value);                                  \
        return 0;                                        \
    }

#define GETTER__INT(DECL, TYPEDECL, CHECKTYPE, FN, META) \
    static int DECL(lua_State *L) {                      \
        TYPEDECL obj = CHECKTYPE(L, 1);                  \
        lua_pushinteger(L, FN(obj));                     \
        return 1;                                        \
    }

#define GETTER__BOOL(DECL, TYPEDECL, CHECKTYPE, FN, META) \
    static int DECL(lua_State *L) {                       \
        TYPEDECL obj = CHECKTYPE(L, 1);                   \
        lua_pushboolean(L, FN(obj));                      \
        return 1;                                         \
    }

#define SETTER__HANDLE(DECL, TYPEDECL, CHECKTYPE, FN, META) \
    static int DECL(lua_State *L) {                         \
        LuaHandle *ud = luaL_checkudata(L, 1, META);        \
        void *handle = lua_touserdata(L, 3);                \
        ud->handle = handle;                                \
        return 0;                                           \
    }

#define GETTER__HANDLE(DECL, TYPEDECL, CHECKTYPE, FN, META) \
    static int DECL(lua_State *L) {                         \
        TYPEDECL obj = CHECKTYPE(L, 1);                     \
        lua_pushlightuserdata(L, obj);                      \
        return 1;                                           \
    }

#define SETTER(KIND, TYPE, FN)                                          \
    SETTER__##KIND(                                                     \
        l_##TYPE##_##FN, TYPE##_T, check_##TYPE, TYPE##_##FN, TYPE##_MT \
    )

#define GETTER(KIND, TYPE, FN)                                          \
    GETTER__##KIND(                                                     \
        l_##TYPE##_##FN, TYPE##_T, check_##TYPE, TYPE##_##FN, TYPE##_MT \
    )

/*
--------------
ConnectionPool
--------------
*/

/* zdb.ConnectionPool(url) -> pool */
static int l_ConnectionPool_new(lua_State *L) {
    const char *url_str = luaL_checkstring(L, 1);
    ConnectionPool_T pool;
    URL_T url;

    if (!(url = URL_new(url_str)))
        return luaL_error(L, "Failed to parse URL: %s", url_str);

    if (!(pool = ConnectionPool_new(url))) {
        URL_free(&url);
        return luaL_error(L, "Failed to create ConnectionPool");
    }

    push_handle(L, pool, ConnectionPool_MT);
    return 1;
}

/* pool:free() */
static int l_ConnectionPool_free(lua_State *L) {
    LuaHandle *ud = luaL_checkudata(L, 1, ConnectionPool_MT);

    if (ud->handle) {
        ConnectionPool_free((ConnectionPool_T *)&ud->handle);
        ud->handle = NULL;
    }

    return 0;
}

static int l_ConnectionPool__gc(lua_State *L) {
    return l_ConnectionPool_free(L);
}

/* pool.type -> string */
static int l_ConnectionPool_getType(lua_State *L) {
    ConnectionPool_T pool = check_ConnectionPool(L, 1);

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
static int l_ConnectionPool_getURL(lua_State *L) {
    ConnectionPool_T pool = check_ConnectionPool(L, 1);
    URL_T url = ConnectionPool_getURL(pool);
    push_handle(L, url, URL_MT);
    return 1;
}

/* pool:start() */
static int l_ConnectionPool_start(lua_State *L) {
    ConnectionPool_T pool = check_ConnectionPool(L, 1);
    ConnectionPool_start(pool);
    return 0;
}

/* pool:stop() */
static int l_ConnectionPool_stop(lua_State *L) {
    ConnectionPool_T pool = check_ConnectionPool(L, 1);
    ConnectionPool_stop(pool);
    return 0;
}

/* pool:try_connect() -> Connection | nil */
static int l_ConnectionPool_getConnection(lua_State *L) {
    ConnectionPool_T pool = check_ConnectionPool(L, 1);
    Connection_T c;

    if (!(c = ConnectionPool_getConnection(pool))) {
        lua_pushnil(L);
        return 1;
    }

    push_handle(L, c, Connection_MT);
    return 1;
}

/* pool:connect() -> Connection */
static int l_ConnectionPool_getConnectionOrException(lua_State *L) {
    ConnectionPool_T pool = check_ConnectionPool(L, 1);
    Connection_T c = NULL;

    TRY c = ConnectionPool_getConnectionOrException(pool);
    CATCH(SQLException)
    return luaL_error(
        L, "getConnectionOrException: %s", Exception_frame.message
    );
    END_TRY;

    push_handle(L, c, Connection_MT);
    return 1;
}

/* pool:return(conn) */
static int l_ConnectionPool_returnConnection(lua_State *L) {
    ConnectionPool_T pool = check_ConnectionPool(L, 1);
    Connection_T conn = check_Connection(L, 2);
    ConnectionPool_returnConnection(pool, conn);

    LuaHandle *ud = lua_touserdata(L, 2);
    ud->handle = NULL;
    return 0;
}

/* pool:reap() -> n */
static int l_ConnectionPool_reapConnections(lua_State *L) {
    ConnectionPool_T pool = check_ConnectionPool(L, 1);
    lua_pushinteger(L, ConnectionPool_reapConnections(pool));
    return 1;
}

static int l_ConnectionPool__tostring(lua_State *L) {
    LuaHandle *ud = luaL_checkudata(L, 1, ConnectionPool_MT);
    if (ud->handle)
        lua_pushfstring(L, "ConnectionPool(%p)", (void *)ud->handle);
    else
        lua_pushliteral(L, "ConnectionPool(freed)");
    return 1;
}

SETTER(INT, ConnectionPool, setInitialConnections)
SETTER(INT, ConnectionPool, setMaxConnections)
SETTER(INT, ConnectionPool, setConnectionTimeout)
SETTER(INT, ConnectionPool, setReaper)
SETTER(HANDLE, ConnectionPool, setHandle)
GETTER(INT, ConnectionPool, getInitialConnections)
GETTER(INT, ConnectionPool, getMaxConnections)
GETTER(INT, ConnectionPool, getConnectionTimeout)
GETTER(INT, ConnectionPool, size)
GETTER(INT, ConnectionPool, active)
GETTER(BOOL, ConnectionPool, isFull)
GETTER(HANDLE, ConnectionPool, getHandle)

static int call_method(lua_State *L, const char *obj, luaL_Reg *methods) {
    const char *str = luaL_checkstring(L, 2);

    for (int i = 0; methods[i].name; i++)
        if (0 == strcmp(str, methods[i].name))
            return methods[i].func(L);

    return luaL_error(L, "Unknown %s method '%s'.", obj, str);
}

static int l_ConnectionPool__index(lua_State *L) {
    static luaL_Reg getters[] = {
        { "type", l_ConnectionPool_getType },
        { "url", l_ConnectionPool_getURL },
        { "initial", l_ConnectionPool_getInitialConnections },
        { "maximum", l_ConnectionPool_getMaxConnections },
        { "timeout", l_ConnectionPool_getConnectionTimeout },
        { "size", l_ConnectionPool_size },
        { "active", l_ConnectionPool_active },
        { "full", l_ConnectionPool_isFull },
        { "handle", l_ConnectionPool_getHandle },
        { 0 },
    };

    return call_method(L, "ConnectionPool_T", getters);
}

static int l_ConnectionPool__newindex(lua_State *L) {
    static luaL_Reg setters[] = {
        { "initial", l_ConnectionPool_setInitialConnections },
        { "maximum", l_ConnectionPool_setMaxConnections },
        { "timeout", l_ConnectionPool_setConnectionTimeout },
        { "reaper", l_ConnectionPool_setReaper },
        { "handle", l_ConnectionPool_setHandle },
        { 0 },
    };

    return call_method(L, "ConnectionPool_T", setters);
}

static const luaL_Reg pool_methods[] = {
    { "try_connect", l_ConnectionPool_getConnection },
    { "connect", l_ConnectionPool_getConnectionOrException },
    { "free", l_ConnectionPool_free },
    { "start", l_ConnectionPool_start },
    { "stop", l_ConnectionPool_stop },
    { "return", l_ConnectionPool_returnConnection },
    { "reap", l_ConnectionPool_reapConnections },
    { "__tostring", l_ConnectionPool__tostring },
    { "__gc", l_ConnectionPool__gc },
    { "__index", l_ConnectionPool__index },
    { "__newindex", l_ConnectionPool__newindex },
    { NULL, NULL }
};
