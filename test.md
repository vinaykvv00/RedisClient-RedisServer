# Redis Server / Client — Test Guide

Full end-to-end test plan for everything built so far (basic, list, hash).

---

## 0. Setup (2 terminals)

### Terminal 1 — Build & run the server

```bash
cd ~/cpp_KT/build-ur-own-x/RedisClient-RedisServer
mkdir -p build

g++ -std=c++17 -g -O0 -Wall -Wextra -pthread -IRedis-Server/include Redis-Server/src/*.cpp -o build/redis-server
g++ -std=c++17 -g -O0 -Wall -Wextra -IRedis-Client/include Redis-Client/main.cpp Redis-Client/src/*.cpp -o build/redis-client

./build/redis-server 6380
```

> Server prints `Received command: ...` for every request (useful for debugging).

### Terminal 2 — Run the client

```bash
cd ~/cpp_KT/build-ur-own-x/RedisClient-RedisServer
./build/redis-client -p 6380
```

> Type commands below. `quit` exits the REPL.

---

## 1. Basic / Key-Value Commands

| # | Command | Expected output | Notes |
|---|---------|-----------------|-------|
| 1 | `PING` | `PONG` | health check |
| 2 | `ECHO hello` | `hello` | echo back |
| 3 | `FLUSHALL` | `OK` | clear everything |
| 4 | `SET name Alice` | `OK` | store string |
| 5 | `GET name` | `Alice` | read string |
| 6 | `GET nokey` | `(nil)` | missing key |
| 7 | `TYPE name` | `string` | type of key |
| 8 | `KEYS` | `name` | list all keys |
| 9 | `RENAME name user` | `OK` | rename key |
| 10 | `GET user` | `Alice` | renamed value |
| 11 | `EXPIRE user 100` | `1` | set TTL |
| 12 | `DEL user` | `1` | delete key |
| 13 | `DEL user` | `0` | already gone |
| 14 | `FOO` | `ERR unknown command 'FOO'` | unknown cmd |

---

## 2. List Commands

### 2.1 Push & Length

| # | Command | Expected | List after |
|---|---------|----------|------------|
| 1 | `RPUSH mylist a` | `1` | `a` |
| 2 | `RPUSH mylist b` | `2` | `a b` |
| 3 | `RPUSH mylist c` | `3` | `a b c` |
| 4 | `LPUSH mylist z` | `4` | `z a b c` |
| 5 | `LLEN mylist` | `4` | — |
| 6 | `TYPE mylist` | `list` | — |

### 2.2 Index (LINDEX)

| # | Command | Expected | Notes |
|---|---------|----------|-------|
| 1 | `LINDEX mylist 0` | `z` | first |
| 2 | `LINDEX mylist 2` | `b` | third |
| 3 | `LINDEX mylist -1` | `c` | last |
| 4 | `LINDEX mylist -4` | `z` | first via negative |
| 5 | `LINDEX mylist 4` | `(nil)` | out of range |
| 6 | `LINDEX mylist -5` | `(nil)` | out of range |

### 2.3 Set (LSET)

| # | Command | Expected | List after |
|---|---------|----------|------------|
| 1 | `LSET mylist 1 X` | `OK` | `z X b c` |
| 2 | `LSET mylist -1 Y` | `OK` | `z X b Y` |
| 3 | `LINDEX mylist 1` | `X` | — |
| 4 | `LSET mylist 10 Q` | `ERR index out of range` | unchanged |
| 5 | `LSET nokey 0 Q` | `ERR no such key` | — |

### 2.4 Pop (LPOP / RPOP)

| # | Command | Expected | List after |
|---|---------|----------|------------|
| 1 | `LPOP mylist` | `z` | `X b Y` |
| 2 | `RPOP mylist` | `Y` | `X b` |
| 3 | `LPOP nokey` | `(nil)` | — |
| 4 | `RPOP nokey` | `(nil)` | — |

### 2.5 Remove (LREM)

First build the list `a b a c a`:

```
RPUSH r a
RPUSH r b
RPUSH r a
RPUSH r c
RPUSH r a
```

| # | Command | Expected | List after | Notes |
|---|---------|----------|------------|-------|
| 1 | `LREM r 1 a` | `1` | `b a c a` | remove first `a` |
| 2 | `LREM r -1 a` | `1` | `b a c` | remove last `a` |
| 3 | `LREM r 0 a` | `1` | `b c` | remove all `a` |
| 4 | `LREM r 0 zzz` | `0` | — | no match |
| 5 | `LREM nokey 0 a` | `0` | — | missing key |
| 6 | `LREM r abc a` | `ERR value is not an integer or out of range` | — | bad count |

### 2.6 Wrong type & arg errors

| # | Command | Expected |
|---|---------|----------|
| 1 | `SET s hello` | `OK` |
| 2 | `LPUSH s x` | `WRONGTYPE Operation against a key holding the wrong kind of value` |
| 3 | `LPOP s` | `WRONGTYPE ...` |
| 4 | `LLEN s` | `WRONGTYPE ...` |
| 5 | `LREM s 0 x` | `WRONGTYPE ...` |
| 6 | `LINDEX s 0` | `WRONGTYPE ...` |
| 7 | `LSET s 0 x` | `WRONGTYPE ...` |
| 8 | `LPUSH onlykey` | `ERR wrong number of arguments for 'LPUSH' command` |
| 9 | `LPOP` | `ERR wrong number of arguments for 'LPOP' command` |

---

## 3. Hash Commands

### 3.1 Set & Get (HSET / HGET)

| # | Command | Expected | Notes |
|---|---------|----------|-------|
| 1 | `HSET user:1000 name Alice` | `1` | new field |
| 2 | `HSET user:1000 age 30` | `1` | new field |
| 3 | `HSET user:1000 email alice@example.com` | `1` | new field |
| 4 | `HSET user:1000 name Bob` | `0` | updated existing |
| 5 | `HGET user:1000 name` | `Bob` | read field |
| 6 | `HGET user:1000 email` | `alice@example.com` | read field |
| 7 | `HGET user:1000 address` | `(nil)` | missing field |
| 8 | `HGET nokey name` | `(nil)` | missing key |

### 3.2 Length (HLEN)

| # | Command | Expected | Notes |
|---|---------|----------|-------|
| 1 | `HLEN user:1000` | `3` | field count |
| 2 | `HLEN nokey` | `0` | missing key |
| 3 | `TYPE user:1000` | `hash` | type check |

### 3.3 Delete (HDEL)

| # | Command | Expected | Notes |
|---|---------|----------|-------|
| 1 | `HDEL user:1000 age` | `1` | removed |
| 2 | `HDEL user:1000 age` | `0` | already gone |
| 3 | `HDEL user:1000 nope` | `0` | field never existed |
| 4 | `HDEL nokey f` | `0` | missing key |
| 5 | `HLEN user:1000` | `2` | after delete |

### 3.4 Exists (HEXISTS)

| # | Command | Expected | Notes |
|---|---------|----------|-------|
| 1 | `HEXISTS user:1000 name` | `1` | field exists |
| 2 | `HEXISTS user:1000 address` | `0` | field missing |
| 3 | `HEXISTS nokey name` | `0` | key missing |

### 3.5 Get all (HGETALL)

| # | Command | Expected | Notes |
|---|---------|----------|-------|
| 1 | `HGETALL user:1000` | `name`, `Bob`, `email`, `alice@example.com` | flat field/value pairs |
| 2 | `HGETALL nokey` | `(empty array)` | missing key → empty array, not nil |

### 3.6 Keys & Values (HKEYS / HVALS)

| # | Command | Expected | Notes |
|---|---------|----------|-------|
| 1 | `HKEYS user:1000` | `name`, `email` | field names only |
| 2 | `HVALS user:1000` | `Bob`, `alice@example.com` | values only |
| 3 | `HKEYS nokey` | `(empty array)` | missing key |
| 4 | `HVALS nokey` | `(empty array)` | missing key |

### 3.7 Multi-set (HMSET)

| # | Command | Expected | Notes |
|---|---------|----------|-------|
| 1 | `HMSET user:2 name Bob age 25 city Paris` | `OK` | set many fields |
| 2 | `HGETALL user:2` | `name`, `Bob`, `age`, `25`, `city`, `Paris` | all pairs |
| 3 | `HMSET user:2 name Alice` | `OK` | overwrite one field |
| 4 | `HGET user:2 name` | `Alice` | verify overwrite |
| 5 | `HMSET h f v` (where `h` is a string) | `WRONGTYPE ...` | wrong type |
| 6 | `HMSET onlykey` | `ERR wrong number of arguments for 'HMSET' command` | too few args |
| 7 | `HMSET k f` | `ERR wrong number of arguments for 'HMSET' command` | odd count (dangling field) |

### 3.8 Wrong type & arg errors

| # | Command | Expected |
|---|---------|----------|
| 1 | `SET h hello` | `OK` |
| 2 | `HSET h f v` | `WRONGTYPE Operation against a key holding the wrong kind of value` |
| 3 | `HGET h f` | `WRONGTYPE ...` |
| 4 | `HDEL h f` | `WRONGTYPE ...` |
| 5 | `HLEN h` | `WRONGTYPE ...` |
| 6 | `HEXISTS h f` | `WRONGTYPE ...` |
| 7 | `HGETALL h` | `WRONGTYPE ...` |
| 8 | `HKEYS h` | `WRONGTYPE ...` |
| 9 | `HVALS h` | `WRONGTYPE ...` |
| 10 | `HMSET h f v` | `WRONGTYPE ...` |
| 11 | `HSET onlykey` | `ERR wrong number of arguments for 'HSET' command` |
| 12 | `HGET onlykey` | `ERR wrong number of arguments for 'HGET' command` |
| 13 | `HDEL onlykey` | `ERR wrong number of arguments for 'HDEL' command` |
| 14 | `HLEN` | `ERR wrong number of arguments for 'HLEN' command` |
| 15 | `HEXISTS onlykey` | `ERR wrong number of arguments for 'HEXISTS' command` |
| 16 | `HGETALL` | `ERR wrong number of arguments for 'HGETALL' command` |
| 17 | `HKEYS` | `ERR wrong number of arguments for 'HKEYS' command` |
| 18 | `HVALS` | `ERR wrong number of arguments for 'HVALS' command` |
| 19 | `HMSET onlykey` | `ERR wrong number of arguments for 'HMSET' command` |

---

## 4. Cross-type collision checks

| # | Command | Expected | Notes |
|---|---------|----------|-------|
| 1 | `SET k v` | `OK` | string |
| 2 | `LPUSH k x` | `WRONGTYPE ...` | list on string |
| 3 | `HSET k f v` | `WRONGTYPE ...` | hash on string |
| 4 | `RPUSH l a` | `1` | list |
| 5 | `HSET l f v` | `WRONGTYPE ...` | hash on list |
| 6 | `HGET l f` | `WRONGTYPE ...` | hash read on list |
| 7 | `HSET hh f v` | `1` | hash |
| 8 | `LPUSH hh x` | `WRONGTYPE ...` | list on hash |
| 9 | `LLEN hh` | `WRONGTYPE ...` | list len on hash |

---

## 5. Persistence (dump / load)

The server loads `dump.rdb` from its CWD at startup and saves every 300s (or on graceful shutdown).

### 5.1 Round-trip test

1. In the client, create data of all three types:
   ```
   SET str hello
   RPUSH lst a b c
   HSET hsh name Alice age 30
   ```
2. Stop the server (Ctrl+C), then restart it:
   ```bash
   ./build/redis-server 6380
   ```
3. Verify the data survived:
   | Command | Expected |
   |---------|----------|
   | `GET str` | `hello` |
   | `LRANGE lst 0 -1` | `a`, `b`, `c` (via `LINDEX` if `LRANGE` not implemented) |
   | `HGETALL hsh` | `name`, `Alice`, `age`, `30` |

### 5.2 Inspect the dump file

After a save, `dump.rdb` should contain lines like:
```
K str hello
L lst a b c
H hsh name:Alice age:30
```

> **Note:** the `H` line stores each field as `field:value`. If a field name or value contains a `:` or a space, this simple format will break — a known limitation of the current text-based persistence.

---

## 6. Cleanup

| # | Command | Expected |
|---|---------|----------|
| 1 | `KEYS` | all remaining keys |
| 2 | `FLUSHALL` | `OK` |
| 3 | `KEYS` | `(empty)` |
| 4 | `quit` | `Exiting... goodbye` |

---

## Notes / Known behavior differences vs real Redis

- **Empty lists linger:** after popping all items, `TYPE` still says `list` and `KEYS` still shows the key. Real Redis deletes the key when a list becomes empty.
- **Persistence:** server loads `dump.rdb` from its CWD at startup, saves every 300s. Ctrl+C does not save.
- **Port:** use `6380` to avoid the real Redis on `6379`. Compare with `redis-cli -p 6379` if desired.
