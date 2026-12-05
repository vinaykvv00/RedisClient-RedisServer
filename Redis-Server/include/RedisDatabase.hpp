#ifndef REDIS_DATABASE_HPP
#define REDIS_DATABASE_HPP

#include <sys/types.h>

#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

class RedisDatabase {
public:
    // Add your database methods here
    static RedisDatabase& getInstance();

    // common commands
    bool flushAll();

    // key value operations
    void set(const std::string& key, const std::string& value);
    bool get(const std::string& key, std::string& value);
    std::vector<std::string> keys();
    std::string type(const std::string& key);
    bool del(const std::string& key);
    bool expire(const std::string& key, int seconds);
    bool rename(const std::string& oldKey, const std::string& newKey);

    // persistence Dump/load db from the file
    bool dump(const std::string& filename);
    bool load(const std::string& filename);

    // List operations
    enum class ListResult { Ok, Missing, OutOfRange, WrongType };

    // A negative integer result indicates a wrong-type key.
    ssize_t llen(const std::string& key);
    ssize_t lpush(const std::string& key, const std::string& value);
    ssize_t rpush(const std::string& key, const std::string& value);
    ListResult lpop(const std::string& key, std::string& value);
    ListResult rpop(const std::string& key, std::string& value);
    ssize_t lrem(const std::string& key, int count, const std::string& value);
    ListResult lindex(const std::string& key, int index, std::string& value);
    ListResult lset(const std::string& key, int index, const std::string& value);

    // Hash operations
    enum class HashResult { Ok, Missing, WrongType };

    ssize_t hset(const std::string& key, const std::string& field, const std::string& value);  // -1 wrong type, 0 updated, 1 new field
    HashResult hget(const std::string& key, const std::string& field, std::string& value);
    ssize_t hdel(const std::string& key, const std::string& field);                                         // -1 wrong type, 0 not found, 1 removed
    ssize_t hlen(const std::string& key);                                                                   // -1 wrong type, else field count
    ssize_t hexists(const std::string& key, const std::string& field);                                      // -1 wrong type, 0 not found, 1 exists
    HashResult hgetall(const std::string& key, std::vector<std::string>& fields);                           // WrongType if key is not a hash, Ok + fills fields with all field names
    HashResult hkeys(const std::string& key, std::vector<std::string>& fields);                             // WrongType if key is not a hash, Ok + fills fields with all field names
    HashResult hvals(const std::string& key, std::vector<std::string>& values);                             // WrongType if key is not a hash, Ok + fills values with all field values
    ssize_t hmset(const std::string& key, const std::vector<std::pair<std::string, std::string>>& fields);  // -1 wrong type, else number of fields set

private:
    RedisDatabase() = default;
    ~RedisDatabase() = default;
    RedisDatabase(const RedisDatabase&) = delete;
    RedisDatabase& operator=(const RedisDatabase&) = delete;

    bool hasNonListValue(const std::string& key) const;
    bool hasNonHashValue(const std::string& key) const;
    ssize_t pushList(const std::string& key, const std::string& value, bool flag);
    ListResult popList(const std::string& key, std::string& value, bool flag);

    std::mutex db_mutex;
    std::unordered_map<std::string, std::string> kv_store;
    std::unordered_map<std::string, std::vector<std::string>> list_store;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> hash_store;

    std::unordered_map<std::string, std::chrono::steady_clock::time_point> expire_map;
};

#endif  // REDIS_DATABASE_HPP
