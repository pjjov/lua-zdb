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

#include <stdlib.h>
#include <string.h>

#define ConnectionPool_MT "zdb.ConnectionPool"
#define Connection_MT "zdb.Connection"
#define ResultSet_MT "zdb.ResultSet"
#define PreparedStatement_MT "zdb.PreparedStatement"
#define URL_MT "zdb.URL"

typedef struct {
    void *handle;
} LuaHandle;

typedef struct {
    const char *name;
    int value;
} EnumMap;

#define IMPL_CHECK(TYPE)                                    \
    static TYPE##_T check_##TYPE(lua_State *L, int idx) {   \
        LuaHandle *ud = luaL_checkudata(L, idx, TYPE##_MT); \
        if (!ud->handle)                                    \
            luaL_error(L, #TYPE " is already freed.");      \
        return ud->handle;                                  \
    }

IMPL_CHECK(ConnectionPool)
IMPL_CHECK(Connection)
IMPL_CHECK(ResultSet)
IMPL_CHECK(PreparedStatement)
IMPL_CHECK(URL)

static void push_handle(lua_State *L, void *handle, const char *meta) {
    LuaHandle *ud = lua_newuserdata(L, sizeof(*ud));
    ud->handle = handle;
    luaL_getmetatable(L, meta);
    lua_setmetatable(L, -2);
}

static int call_method(lua_State *L, const char *obj, luaL_Reg *methods) {
    const char *str = luaL_checkstring(L, 2);

    for (int i = 0; methods[i].name; i++)
        if (0 == strcmp(str, methods[i].name))
            return methods[i].func(L);

    return luaL_error(L, "Unknown %s method '%s'.", obj, str);
}

static int map_enum(const char *name, EnumMap *map) {
    for (int i = 0; map[i].name; i++)
        if (0 == strcmp(name, map[i].name))
            return i;
    return -1;
}

static const char *map_enum_name(int value, EnumMap *map) {
    for (int i = 0; map[i].name; i++)
        if (value == map[i].value)
            return map[i].name;
    return NULL;
}

static int l_version(lua_State *L) {
    lua_pushstring(L, ConnectionPool_version());
    return 1;
}

#define SETTER__VOID(DECL, TYPEDECL, CHECKTYPE, FN, META) \
    static int DECL(lua_State *L) {                       \
        TYPEDECL obj = CHECKTYPE(L, 1);                   \
        FN(obj);                                          \
        return 0;                                         \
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

#define GETTER__STRING(DECL, TYPEDECL, CHECKTYPE, FN, META) \
    static int DECL(lua_State *L) {                         \
        TYPEDECL obj = CHECKTYPE(L, 1);                     \
        lua_pushstring(L, FN(obj));                         \
        return 1;                                           \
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

#define GETTER__URL(DECL, TYPEDECL, CHECKTYPE, FN, META) \
    static int DECL(lua_State *L) {                      \
        TYPEDECL obj = CHECKTYPE(L, 1);                  \
        URL_T url = FN(obj);                             \
        push_handle(L, url, URL_MT);                     \
        return 1;                                        \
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
Enumerations
--------------
*/

static EnumMap transactionType[] = {
    { "DEFAULT", TRANSACTION_DEFAULT },
    { "READ_UNCOMMITTED", TRANSACTION_READ_UNCOMMITTED },
    { "READ_COMMITTED", TRANSACTION_READ_COMMITTED },
    { "REPEATABLE_READ", TRANSACTION_REPEATABLE_READ },
    { "SERIALIZABLE", TRANSACTION_SERIALIZABLE },
    { "IMMEDIATE", TRANSACTION_IMMEDIATE },
    { "EXCLUSIVE", TRANSACTION_EXCLUSIVE },
    { 0 },
};

static EnumMap connectionType[] = {
    { "NONE", CONNECTIONPOOL_NONE },
    { "SQLITE", CONNECTIONPOOL_SQLITE },
    { "MYSQL", CONNECTIONPOOL_MYSQL },
    { "POSTGRESQL", CONNECTIONPOOL_POSTGRESQL },
    { "ORACLE", CONNECTIONPOOL_ORACLE },
    { 0 },
};

/*
--------------
ConnectionPool
--------------
*/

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
    int value = ConnectionPool_getType(pool);
    const char *name = map_enum_name(value, connectionType);
    lua_pushstring(L, name ? name : "unknown");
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
    RETURN luaL_error(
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
GETTER(URL, ConnectionPool, getURL)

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

static const luaL_Reg ConnectionPool_methods[] = {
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

/*
--------------
Connection
--------------
*/

static int l_isSupported(lua_State *L) {
    const char *url = luaL_checkstring(L, 1);
    lua_pushboolean(L, Connection_isSupported(url));
    return 1;
}

static int l_Connection_setFetchSize(lua_State *L) {
    Connection_T obj = check_Connection(L, 1);
    int value = (int)luaL_checkinteger(L, 3);

    if (value <= 0)
        return luaL_error(L, "Fetch size must larger than 0.");

    Connection_setFetchSize(obj, value);
    return 0;
}

static int l_Connection_transaction(lua_State *L) {
    Connection_T obj = check_Connection(L, 1);
    lua_CFunction func = lua_tocfunction(L, 2);
    int type = TRANSACTION_DEFAULT;

    if (lua_type(L, func ? 3 : 2) == LUA_TSTRING) {
        const char *name = lua_tostring(L, 2);
        type = map_enum(name, transactionType);
    }

    TRY Connection_beginTransactionType(obj, type);
    CATCH(SQLException)
    RETURN luaL_error(L, "beginTransactionType: %s", Exception_frame.message);
    END_TRY;

    if (func == 0)
        return 0;

    lua_pushvalue(L, 2);

    if (lua_pcall(L, 0, 1, 0) != LUA_OK) {
        TRY Connection_rollback(obj);
        CATCH(SQLException)
        RETURN luaL_error(
            L, "beginTransactionType: %s", Exception_frame.message
        );
        END_TRY;

        lua_pushboolean(L, 0);
        return 1;
    }

    TRY Connection_commit(obj);
    CATCH(SQLException)
    RETURN luaL_error(L, "beginTransactionType: %s", Exception_frame.message);
    END_TRY;

    lua_pushboolean(L, 1);
    return 1;
}

static const char *format_sql(lua_State *L, int argi, const char *sql) {
    luaL_Buffer b;
    luaL_buffinit(L, &b);

    const char *p = sql;
    const char *q;

    while ((q = strchr(p, '?')) != NULL && argi <= lua_gettop(L)) {
        /* Copy text before '?' */
        luaL_addlstring(&b, p, (size_t)(q - p));

        /* Substitute argument */
        const char *val = lua_tostring(L, argi++);
        luaL_addstring(&b, val ? val : "");

        p = q + 1;
    }

    /* Copy remainder */
    luaL_addstring(&b, p);

    luaL_pushresult(&b);
    return lua_tostring(L, -1);
}

static int l_Connection_execute(lua_State *L) {
    Connection_T obj = check_Connection(L, 1);
    const char *sql = luaL_checkstring(L, 2);

    int argc = lua_gettop(L) - 2;
    const char *formatted = argc > 0 ? format_sql(L, 3, sql) : sql;

    TRY Connection_execute(obj, "%s", formatted);
    CATCH(SQLException)
    luaL_error(L, "Connection_execute failed: %s", Exception_frame.message);
    END_TRY;

    if (formatted != sql)
        lua_pop(L, 1);

    return 0;
}

static int l_Connection_query(lua_State *L) {
    Connection_T obj = check_Connection(L, 1);
    const char *sql = luaL_checkstring(L, 2);
    ResultSet_T out;

    int argc = lua_gettop(L) - 2;
    const char *formatted = argc > 0 ? format_sql(L, 3, sql) : sql;

    TRY out = Connection_executeQuery(obj, "%s", formatted);
    CATCH(SQLException)
    luaL_error(
        L, "Connection_executeQuery failed: %s", Exception_frame.message
    );
    END_TRY;

    if (formatted != sql)
        lua_pop(L, 1);

    push_handle(L, out, ResultSet_MT);
    return 1;
}

static int l_Connection_prepare(lua_State *L) {
    Connection_T obj = check_Connection(L, 1);
    const char *sql = luaL_checkstring(L, 2);
    PreparedStatement_T out;

    TRY out = Connection_prepareStatement(obj, "%s", sql);
    ELSE luaL_error(
        L, "Failed to prepare statement: %s", Exception_frame.message
    );
    END_TRY;

    push_handle(L, out, PreparedStatement_MT);
    return 1;
}

static int l_Connection_ping(lua_State *L) {
    Connection_T obj = check_Connection(L, 1);
    lua_pushboolean(L, Connection_ping(obj));
    return 1;
}

static int l_Connection_clear(lua_State *L) {
    Connection_T obj = check_Connection(L, 1);
    Connection_clear(obj);
    return 0;
}

static int l_Connection_commit(lua_State *L) {
    Connection_T obj = check_Connection(L, 1);

    TRY { Connection_commit(obj); }
    CATCH(SQLException)
    RETURN luaL_error(L, "Connection_commit: %s", Exception_frame.message);
    END_TRY;

    return 0;
}

static int l_Connection_rollback(lua_State *L) {
    Connection_T obj = check_Connection(L, 1);

    TRY { Connection_rollback(obj); }
    CATCH(SQLException)
    RETURN luaL_error(L, "Connection_rollback: %s", Exception_frame.message);
    END_TRY;

    return 0;
}

static int l_Connection_close(lua_State *L) {
    LuaHandle *ud = luaL_checkudata(L, 1, Connection_MT);

    if (ud->handle) {
        Connection_close(ud->handle);
        ud->handle = NULL;
    }

    return 0;
}

static int l_Connection__gc(lua_State *L) { return l_Connection_close(L); }

SETTER(INT, Connection, setQueryTimeout)
SETTER(INT, Connection, setMaxRows)
SETTER(HANDLE, Connection, setHandle)

GETTER(INT, Connection, getQueryTimeout)
GETTER(INT, Connection, getMaxRows)
GETTER(INT, Connection, getFetchSize)
GETTER(URL, Connection, getURL)
GETTER(STRING, Connection, getLastError)
GETTER(INT, Connection, lastRowId)
GETTER(INT, Connection, rowsChanged)
GETTER(BOOL, Connection, inTransaction)
GETTER(HANDLE, Connection, getHandle)

static int l_Connection__index(lua_State *L) {
    static luaL_Reg getters[] = {
        { "timeout", l_Connection_getQueryTimeout },
        { "maximum", l_Connection_getMaxRows },
        { "fetch_size", l_Connection_getFetchSize },
        { "url", l_Connection_getURL },
        { "error", l_Connection_getLastError },
        { "last_row", l_Connection_lastRowId },
        { "rows_changed", l_Connection_rowsChanged },
        { "in_transaction", l_Connection_inTransaction },
        { "handle", l_Connection_getHandle },
        { 0 },
    };

    return call_method(L, "Connection_T", getters);
}

static int l_Connection__newindex(lua_State *L) {
    static luaL_Reg setters[] = {
        { "timeout", l_Connection_setQueryTimeout },
        { "maximum", l_Connection_setMaxRows },
        { "fetch_size", l_Connection_setFetchSize },
        { "handle", l_Connection_setHandle },
        { 0 },
    };

    return call_method(L, "Connection_T", setters);
}

static const luaL_Reg Connection_methods[] = {
    { "transaction", l_Connection_transaction },
    { "ping", l_Connection_ping },
    { "commit", l_Connection_commit },
    { "rollback", l_Connection_rollback },
    { "prepare", l_Connection_prepare },
    { "execute", l_Connection_execute },
    { "query", l_Connection_query },
    { "clear", l_Connection_clear },
    { "close", l_Connection_close },
    { "__gc", l_Connection__gc },
    { "__index", l_Connection__index },
    { "__newindex", l_Connection__newindex },
    { NULL, NULL }
};

/*
---------
ResultSet
---------
*/

static int l_ResultSet_columns(lua_State *L) {
    ResultSet_T obj = check_ResultSet(L, 1);

    int count = ResultSet_getColumnCount(obj);

    lua_createtable(L, 0, count + 1);
    lua_pushinteger(L, count);
    lua_rawseti(L, -2, 0);

    for (int i = 1; i <= count; i++) {
        const char *name = NULL;
        int size = 0;

        TRY name = ResultSet_getColumnName(obj, i);
        size = ResultSet_getColumnSize(obj, i);
        CATCH(SQLException)
        lua_pop(L, 1);
        luaL_error(
            L,
            "ResultSet: failed reading column %d: %s",
            i,
            Exception_frame.message
        );
        END_TRY;

        if (!name) {
            lua_pop(L, 1);
            luaL_error(L, "ResultSet: column %d returned a NULL name", i);
        }

        lua_createtable(L, 0, 2);

        lua_pushinteger(L, i);
        lua_setfield(L, -2, "index");

        lua_pushinteger(L, size);
        lua_setfield(L, -2, "size");

        lua_setfield(L, -2, name);
    }

    return 1;
}

static int l_ResultSet_setFetchSize(lua_State *L) {
    ResultSet_T obj = check_ResultSet(L, 1);
    int value = (int)luaL_checkinteger(L, 3);

    if (value <= 0)
        return luaL_error(L, "Fetch size must larger than 0.");

    TRY ResultSet_setFetchSize(obj, value);
    ELSE luaL_error(
        L, "ResultSet failed to set fetch size: %s", Exception_frame.message
    );
    END_TRY;

    return 0;
}

static int l_ResultSet_next(lua_State *L) {
    ResultSet_T obj = check_ResultSet(L, 1);
    TRY if (!ResultSet_next(obj)) {
        lua_pushnil(L);
        return 1;
    }
    ELSE luaL_error(
        L, "ResultSet failed to fetch next row: %s", Exception_frame.message
    );
    END_TRY;

    int count = ResultSet_getColumnCount(obj);
    lua_createtable(L, count, count);

    for (int i = 1; i <= count; i++) {
        const char *name = ResultSet_getColumnName(obj, i);
        const char *value = ResultSet_getString(obj, i);

        if (value)
            lua_pushstring(L, value);
        else
            lua_pushboolean(L, 0); /* represent SQL NULL as false */
        lua_rawseti(L, -2, i);

        lua_pushstring(L, name);
        if (value)
            lua_pushstring(L, value);
        else
            lua_pushboolean(L, 0);
        lua_rawset(L, -3);
    }

    return 1; /* the table is on top of the stack */
}

static int l_ResultSet_iter(lua_State *L) {
    luaL_checkudata(L, 1, ResultSet_MT);
    lua_pushcfunction(L, l_ResultSet_next);
    lua_pushnil(L);
    return 3;
}

SETTER(HANDLE, ResultSet, setHandle)
GETTER(HANDLE, ResultSet, getHandle)
GETTER(INT, ResultSet, getFetchSize)

static int l_ResultSet__index(lua_State *L) {
    static luaL_Reg getters[] = {
        { "columns", l_ResultSet_columns },
        { "getFetchSize", l_ResultSet_getFetchSize },
        { "handle", l_ResultSet_getHandle },
        { 0 },
    };

    return call_method(L, "Connection_T", getters);
}

static int l_ResultSet__newindex(lua_State *L) {
    static luaL_Reg setters[] = {
        { "setFetchSize", l_ResultSet_setFetchSize },
        { "handle", l_ResultSet_setHandle },
        { 0 },
    };

    return call_method(L, "ResultSet_T", setters);
}

static const luaL_Reg ResultSet_methods[] = {
    { "next", l_ResultSet_next },
    { "iter", l_ResultSet_iter },
    { "__index", l_ResultSet__index },
    { "__newindex", l_ResultSet__newindex },
    { NULL, NULL },
};

/*
---
URL
---
*/

GETTER(STRING, URL, getProtocol)
GETTER(STRING, URL, getUser)
GETTER(STRING, URL, getPassword)
GETTER(STRING, URL, getHost)
GETTER(INT, URL, getPort)
GETTER(STRING, URL, getPath)
GETTER(STRING, URL, getQueryString)
GETTER(HANDLE, URL, getHandle)
SETTER(HANDLE, URL, setHandle)

static int l_URL_parameters(lua_State *L) {
    URL_T url = check_URL(L, 1);
    const char **names;
    lua_newtable(L);

    if (!(names = URL_getParameterNames(url)))
        return 1;

    for (const char **p = names; *p; ++p) {
        const char *name = *p;
        const char *value = URL_getParameter(url, name);

        lua_pushstring(L, value ? value : "");
        lua_setfield(L, -2, name);
    }

    return 1;
}

static int l_escape(lua_State *L) {
    const char *str = luaL_checkstring(L, 1);
    char *escaped;

    if (!(escaped = URL_escape(str))) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushstring(L, escaped);
    free(escaped);
    return 1;
}

static int l_unescape(lua_State *L) {
    char *buf;
    size_t len;

    const char *s = luaL_checklstring(L, 1, &len);

    if (!(buf = malloc(len + 1)))
        return luaL_error(L, "Out of memory!");

    memcpy(buf, s, len + 1);
    URL_unescape(buf);

    lua_pushstring(L, buf);
    free(buf);
    return 1;
}

static int l_URL__index(lua_State *L) {
    static luaL_Reg getters[] = {
        { "protocol", l_URL_getProtocol }, { "user", l_URL_getUser },
        { "password", l_URL_getPassword }, { "host", l_URL_getHost },
        { "port", l_URL_getPort },         { "path", l_URL_getPath },
        { "query", l_URL_getQueryString }, { "params", l_URL_parameters },
        { "handle", l_URL_getHandle },     { 0 },
    };

    return call_method(L, "URL_T", getters);
}

static int l_URL__newindex(lua_State *L) {
    static luaL_Reg setters[] = {
        { "handle", l_URL_setHandle },
        { 0 },
    };

    return call_method(L, "Connection_T", setters);
}

static const luaL_Reg URL_methods[] = {
    { "__index", l_URL__index },
    { "__newindex", l_URL__newindex },
    { NULL, NULL },
};

/*
-----------------
PreparedStatement
-----------------
*/

GETTER(INT, PreparedStatement, rowsChanged)
GETTER(HANDLE, PreparedStatement, getHandle)
SETTER(HANDLE, PreparedStatement, setHandle)

static int l_PreparedStatement__newindex(lua_State *L) {
    PreparedStatement_T obj = check_PreparedStatement(L, 1);

    if (lua_type(L, 2) == LUA_TSTRING) {
        if (0 == strcmp(lua_tostring(L, 2), "handle"))
            return l_PreparedStatement_setHandle(L);
    }

    int index = luaL_checkinteger(L, 2);
    int type = lua_type(L, 3);

    TRY switch (type) {
    case LUA_TSTRING: {
        size_t len;
        const char *str = lua_tolstring(L, 3, &len);

        PreparedStatement_setSString(obj, index, str, len);
        break;
    }
    case LUA_TNUMBER:
        PreparedStatement_setDouble(obj, 3, lua_tonumber(L, 3));
        break;
    case LUA_TBOOLEAN:
        PreparedStatement_setInt(obj, 3, lua_toboolean(L, 3));
        break;
    case LUA_TNIL:
        PreparedStatement_setNull(obj, 3);
        break;
    default:
        luaL_error(L, "Unsupported type for PreparedStatement.");
    }
    ELSE luaL_error(L, "Unable to set parameter: %s", Exception_frame.message);
    END_TRY;

    return 0;
}

static int l_PreparedStatement_execute(lua_State *L) {
    PreparedStatement_T obj = check_PreparedStatement(L, 1);
    TRY PreparedStatement_execute(obj);
    ELSE luaL_error(
        L, "Unable to execute statement: %s", Exception_frame.message
    );
    END_TRY;
    return 0;
}

static int l_PreparedStatement_query(lua_State *L) {
    PreparedStatement_T obj = check_PreparedStatement(L, 1);
    ResultSet_T result;

    TRY result = PreparedStatement_executeQuery(obj);
    ELSE luaL_error(
        L, "Unable to execute statement: %s", Exception_frame.message
    );
    END_TRY;

    push_handle(L, result, ResultSet_MT);
    return 1;
}

static int l_PreparedStatement__index(lua_State *L) {
    static luaL_Reg getters[] = {
        { "rows_changed", l_PreparedStatement_rowsChanged },
        { "handle", l_PreparedStatement_getHandle },
        { 0 },
    };

    return call_method(L, "PreparedStatement_T", getters);
}

static const luaL_Reg PreparedStatement_methods[] = {
    { "execute", l_PreparedStatement_execute },
    { "query", l_PreparedStatement_query },
    { "__index", l_PreparedStatement__index },
    { "__newindex", l_PreparedStatement__newindex },
    { NULL, NULL }
};

/*
------------
Constructors
------------
*/

static int l_ConnectionPool_new(lua_State *L) {
    if (lua_islightuserdata(L, 1)) {
        push_handle(L, lua_touserdata(L, 1), ConnectionPool_MT);
        return 1;
    }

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

static int wrap_handle(lua_State *L, const char *mt) {
    if (lua_islightuserdata(L, 1))
        return luaL_error(L, "Expected light userdata!");

    push_handle(L, lua_touserdata(L, 1), mt);
    return 1;
}

static int l_Connection_new(lua_State *L) {
    return wrap_handle(L, Connection_MT);
}

static int l_ResultSet_new(lua_State *L) {
    return wrap_handle(L, ResultSet_MT);
}

static int l_PreparedStatement_new(lua_State *L) {
    return wrap_handle(L, PreparedStatement_MT);
}

static int l_URL_new(lua_State *L) { return wrap_handle(L, URL_MT); }

/*
------
Module
------
*/

static const luaL_Reg module_funcs[] = {
    { "ConnectionPool", l_ConnectionPool_new },
    { "Connection", l_Connection_new },
    { "ResultSet", l_ResultSet_new },
    { "PreparedStatement", l_PreparedStatement_new },
    { "URL", l_URL_new },
    { "version", l_version },
    { "escape", l_escape },
    { "unescape", l_unescape },
    { "is_supported", l_isSupported },
    { NULL, NULL },
};

static void create_metatable(
    lua_State *L, const char *name, const luaL_Reg *methods
) {
    luaL_newmetatable(L, name);
    lua_pushvalue(L, -1);
    lua_setfield(L, -2, "__index"); /* mt.__index = mt */
    luaL_setfuncs(L, methods, 0);
    lua_pop(L, 1);
}

int luaopen_zdb(lua_State *L) {
    create_metatable(L, ConnectionPool_MT, ConnectionPool_methods);
    create_metatable(L, Connection_MT, Connection_methods);
    create_metatable(L, ResultSet_MT, ResultSet_methods);
    create_metatable(L, PreparedStatement_MT, PreparedStatement_methods);
    create_metatable(L, URL_MT, URL_methods);

    luaL_newlib(L, module_funcs);
    return 1;
}
