<!--
    lua-zdb -- Lua wrapper for libzdb

    Copyright (C) 2026 Предраг Јовановић
    SPDX-FileCopyrightText: 2026 Предраг Јовановић
    SPDX-License-Identifier: GPL-3.0-or-later

    Look at the COPYING file for more information.
-->

# lua-zdb

Lua bindings for libzdb.

`lua-zdb` provides access to libzdb connection pools, connections, prepared statements, result sets, and URL parsing utilities from Lua.

## Features

* Connection pooling
* Transactions
* Prepared statements
* Result set iteration
* URL parsing helpers
* Automatic resource cleanup via `__gc`
* Support for any database backend supported by libzdb

## Installation

Using LuaRocks:

```bash
luarocks install lua-zdb
```

## Quick Start

```lua
local zdb = require("lua-zdb")

local pool = zdb.ConnectionPool(
    "mysql://user:password@localhost/database"
)

pool:start()

local conn = assert(pool:connect())

conn:execute(
    "CREATE TABLE IF NOT EXISTS users(id INTEGER, name TEXT)"
)

conn:execute(
    "INSERT INTO users VALUES(?, ?)",
    1,
    "Alice"
)

local rs = conn:query(
    "SELECT * FROM users WHERE id = ?",
    1
)

for row in rs:iter() do
    print(row.id, row.name)
end

conn:close()
pool:stop()
pool:free()
```

## Transactions

### Manual Transaction

```lua
local conn = pool:connect()

conn:transaction()

conn:execute(
    "INSERT INTO accounts(id, balance) VALUES(?, ?)",
    1,
    100
)

conn:commit()
```

### Callback Transaction

If the callback exits normally, the transaction is commited

```lua
local ok = conn:transaction(nil, function()
    conn:execute(
        "INSERT INTO users(name) VALUES(?)",
        "Bob"
    )
end)
```

Emitting an error causes the transaction to roll back.

```lua
conn:transaction(nil, function()
    conn:execute(
        "INSERT INTO users(name) VALUES(?)",
        "Bob"
    )

    error("Example error")
end)
```

## Prepared Statements

```lua
local stmt = conn:prepare(
    "INSERT INTO users(id, name) VALUES(?, ?)"
)

stmt[0] = 1
stmt[1] = "Alice"

stmt:execute()
```

Query example:

```lua
local stmt = conn:prepare(
    "SELECT * FROM users WHERE id = ?"
)

stmt[0] = 1

local rs = stmt:query()

for row in rs:iter() do
    print(row.name)
end
```

### ResultSet Iteration

```lua
local rs = conn:query(
    "SELECT * FROM users"
)

for row in rs:iter() do
    print(row.id, row.name)
end
```

### ResultSet Manual Fetch

```lua
local row = rs:next()

while row do
    print(row.id)
    row = rs:next()
end
```

---

## Reference

### Module Functions

```lua
zdb.version()         -- Returns the libzdb version string.
zdb.escape(url)       -- Escapes a URL string.
zdb.unescape(url)     -- Unescapes a URL string.
zdb.is_supported(url) -- Returns whether the supplied URL is supported by libzdb.

-- Constructors
zdb.ConnectionPool(url_or_handle) -- Creates a connection pool from a URL string or an existing handle.
zdb.Connection(handle)            -- Wraps an existing connection handle.
zdb.ResultSet(handle)             -- Wraps an existing result set handle.
zdb.PreparedStatement(handle)     -- Wraps an existing prepared statement handle.
zdb.URL(handle)                   -- Wraps an existing URL handle.

```

### ConnectionPool

```lua
-- Methods
pool:try_connect() -- Attempts to obtain a connection, returning nil on failure.
pool:connect()     -- Obtains a connection, raising an error on failure.
pool:free()        -- Releases the pool.
pool:start()       -- Starts the pool.
pool:stop()        -- Stops the pool.
pool:return(conn)  -- Returns a connection to the pool.
pool:reap()        -- Runs pool reaping.

-- Properties
pool.type    -- Pool type. (read-only)
pool.url     -- Pool URL. (read-only)
pool.initial -- Initial connection count.
pool.maximum -- Maximum connection count.
pool.timeout -- Connection timeout.
pool.size    -- Current pool size. (read-only)
pool.active  -- Active connection count. (read-only)
pool.full    -- Whether the pool is full. (read-only)
pool.handle  -- Underlying libzdb handle.
pool.reaper  -- Customize the reaper thread behavior or disable it. (write-only)
```

### Connection

```lua
-- Methods
conn:ping()                -- Checks whether the connection is alive.
conn:commit()              -- Commits the current transaction.
conn:rollback()            -- Rolls back the current transaction.
conn:prepare(sql)          -- Creates a prepared statement.
conn:execute(sql, ...)     -- Executes a statement. `?` placeholders are replaced with supplied arguments.
conn:query(sql, ...)       -- Executes a query. `?` placeholders are replaced with supplied arguments.
conn:clear()               -- Clears connection state.
conn:close()               -- Closes the connection.
conn:transaction(type, fn) -- If `fn` is omitted, starts a transaction.
                           -- Otherwise, executes the callback inside a transaction
                           -- and commits if no errors are raised (rolls back on error).
-- Properties
conn.timeout        -- Connection timeout.
conn.maximum        -- Maximum timeout or resource limit.
conn.fetch_size     -- Fetch size.
conn.url            -- Connection URL. (read-only)
conn.error          -- Last error string. (read-only)
conn.last_row       -- Last inserted row identifier. (read-only)
conn.rows_changed   -- Rows affected by the last operation. (read-only)
conn.in_transaction -- Transaction status. (read-only)
conn.handle         -- Underlying libzdb handle.

```

### ResultSet

```lua
-- Methods
rs:next() -- Returns the next row as a Lua table or `nil` when no rows remain.
rs:iter() -- Iterator over all rows.
-- Properties
rs.columns    -- Column information. (read-only)
rs.fetch_size -- Fetch size.
rs.handle     -- Underlying libzdb handle.

```

### PreparedStatement

```lua
-- Methods
stmt:execute(sql, ...) -- Executes the prepared statement.
stmt:query(sql, ...)   -- Executes the prepared statement and returns a `ResultSet`.
-- Properties
stmt.rows_changed -- Rows affected by the last execution. (read-only)
stmt.handle       -- Underlying libzdb handle.
-- Parameters can be assigned directly by index.
-- Each index corresponds to a `?` placeholder.
stmt[1] = 123
stmt[2] = "Alice"
```

### URL

```lua
-- Properties
url.protocol -- URL protocol. (read-only)
url.password -- URL password parameter. (read-only)
url.port     -- URL port. (read-only)
url.query    -- URL query string. (read-only)
url.user     -- URL username parameter. (read-only)
url.host     -- URL host. (read-only)
url.path     -- Full URL path. (read-only)
url.params   -- Table with URL parameters. (read-only)
url.handle   -- Underlying libzdb handle.
```

### Resource Management

Most objects are automatically released by Lua garbage collection.

Explicit cleanup is also available:

```lua
conn:close()
pool:free()
```

Explicit cleanup is recommended for long-running applications.

## License

See [COPYING](./COPYING) file for more information.
