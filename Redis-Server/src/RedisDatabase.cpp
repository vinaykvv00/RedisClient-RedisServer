#include "../include/RedisDatabase.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

RedisDatabase& RedisDatabase::getInstance() {
    static RedisDatabase instance;
    return instance;
}

// key/value operations
// list and hash operations

/*
Memory -> file : dump()
File -> memory : load()
Key -> file : dump()
K key -> file : dump()
L list -> file : dump()
H hash -> file : dump()
File -> key : load()
*/

// common commands
bool RedisDatabase::flushAll() {
    std::lock_guard<std::mutex> lock(db_mutex);
    kv_store.clear();
    list_store.clear();
    hash_store.clear();
    expire_map.clear();
    return true;
}

void RedisDatabase::set(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(db_mutex);
    kv_store[key] = value;
}

bool RedisDatabase::get(const std::string& key, std::string& value) {
    std::lock_guard<std::mutex> lock(db_mutex);
    auto it = kv_store.find(key);
    if (it != kv_store.end()) {
        value = it->second;
        return true;
    }
    return false;
}

std::vector<std::string> RedisDatabase::keys() {
    std::lock_guard<std::mutex> lock(db_mutex);
    std::vector<std::string> result;
    for (const auto& key : kv_store) {
        result.push_back(key.first);
    }
    for (const auto& key : list_store) {
        result.push_back(key.first);
    }
    for (const auto& key : hash_store) {
        result.push_back(key.first);
    }
    return result;
}

std::string RedisDatabase::type(const std::string& key) {
    std::lock_guard<std::mutex> lock(db_mutex);
    if (kv_store.find(key) != kv_store.end()) {
        return "string";
    }
    if (list_store.find(key) != list_store.end()) {
        return "list";
    }
    if (hash_store.find(key) != hash_store.end()) {
        return "hash";
    }
    return "none";
}

bool RedisDatabase::del(const std::string& key) {
    std::lock_guard<std::mutex> lock(db_mutex);
    bool erased = false;
    erased |= kv_store.erase(key) > 0;
    erased |= list_store.erase(key) > 0;
    erased |= hash_store.erase(key) > 0;
    expire_map.erase(key);
    return erased;
}

bool RedisDatabase::expire(const std::string& key, int seconds) {
    std::lock_guard<std::mutex> lock(db_mutex);
    bool exists = kv_store.find(key) != kv_store.end() || list_store.find(key) != list_store.end() || hash_store.find(key) != hash_store.end();
    if (!exists) {
        return false;
    }
    expire_map[key] = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    return true;
}

bool RedisDatabase::rename(const std::string& oldKey, const std::string& newKey) {
    std::lock_guard<std::mutex> lock(db_mutex);
    bool exists = kv_store.find(oldKey) != kv_store.end() || list_store.find(oldKey) != list_store.end() || hash_store.find(oldKey) != hash_store.end();
    if (!exists) {
        return false;
    }
    if (kv_store.find(oldKey) != kv_store.end()) {
        kv_store[newKey] = kv_store[oldKey];
        kv_store.erase(oldKey);
    }
    if (list_store.find(oldKey) != list_store.end()) {
        list_store[newKey] = list_store[oldKey];
        list_store.erase(oldKey);
    }
    if (hash_store.find(oldKey) != hash_store.end()) {
        hash_store[newKey] = hash_store[oldKey];
        hash_store.erase(oldKey);
    }
    if (expire_map.find(oldKey) != expire_map.end()) {
        expire_map[newKey] = expire_map[oldKey];
        expire_map.erase(oldKey);
    }
    return true;
}

// list operations

bool RedisDatabase::hasNonListValue(const std::string& key) const {
    return kv_store.find(key) != kv_store.end() || hash_store.find(key) != hash_store.end();
}

ssize_t RedisDatabase::llen(const std::string& key) {
    std::lock_guard<std::mutex> lock(db_mutex);
    if (hasNonListValue(key)) {
        return -1;
    }
    const auto it = list_store.find(key);
    if (it == list_store.end()) return 0;
    return it->second.size();
}

ssize_t RedisDatabase::pushList(const std::string& key, const std::string& value, bool left) {
    std::lock_guard<std::mutex> lock(db_mutex);
    if (hasNonListValue(key)) {
        return -1;
    }
    auto& list = list_store[key];

    if (left) {
        list.insert(list.begin(), value);
    } else {
        list.push_back(value);
    }
    return list.size();
}

RedisDatabase::ListResult RedisDatabase::popList(const std::string& key, std::string& value, bool left) {
    std::lock_guard<std::mutex> lock(db_mutex);
    if (hasNonListValue(key)) {
        return ListResult::WrongType;
    }
    auto it = list_store.find(key);
    if (it == list_store.end() || it->second.empty()) {
        return ListResult::Missing;
    }
    auto& list = it->second;
    if (left) {
        value = list.front();
        list.erase(list.begin());
    } else {
        value = list.back();
        list.pop_back();
    }
    return ListResult::Ok;
}

ssize_t RedisDatabase::lpush(const std::string& key, const std::string& value) {
    return pushList(key, value, true);
}

ssize_t RedisDatabase::rpush(const std::string& key, const std::string& value) {
    return pushList(key, value, false);
}

RedisDatabase::ListResult RedisDatabase::lpop(const std::string& key, std::string& value) {
    return popList(key, value, true);
}

RedisDatabase::ListResult RedisDatabase::rpop(const std::string& key, std::string& value) {
    return popList(key, value, false);
}

ssize_t RedisDatabase::lrem(const std::string& key, int count, const std::string& value) {
    std::lock_guard<std::mutex> lock(db_mutex);
    // Wrong type: key holds a string or hash.
    if (kv_store.find(key) != kv_store.end() || hash_store.find(key) != hash_store.end()) {
        return -1;
    }

    auto it = list_store.find(key);
    if (it == list_store.end() || it->second.empty()) {
        return 0;  // key does not exit
    }
    auto& list = it->second;
    ssize_t removed = 0;

    // count ==0 means remove all occurrences of the value
    if (count == 0) {
        for (auto it = list.begin(); it != list.end();) {
            if (*it == value) {
                it = list.erase(it);
                ++removed;
            } else {
                ++it;
            }
        }
    } else if (count > 0) {  // // Head -> tail (remove from the beginning of the list)
        for (auto it = list.begin(); it != list.end() && removed < count;) {
            if (*it == value) {
                it = list.erase(it);
                ++removed;
            } else {
                ++it;
            }
        }
    } else {  // Tail -> head (remove from the end of the list)
        int limit = -count;
        for (size_t i = list.size(); i-- > 0;) {
            if (list[i] == value) {
                list.erase(list.begin() + i);
                removed++;
                if (removed >= limit) break;
            }
        }
    }
    return removed;
}
// LINDEX mylist -2 on ["a","b","c","d","e"]
RedisDatabase::ListResult RedisDatabase::lindex(const std::string& key, int index, std::string& value) {
    std::lock_guard<std::mutex> lock(db_mutex);  // 1. lock

    if (hasNonListValue(key)) {  // 2. wrong type?
        return ListResult::WrongType;
    }

    auto it = list_store.find(key);  // 3. find the list
    if (it == list_store.end()) {
        return ListResult::Missing;  //    key doesn't exist
    }

    const auto& list = it->second;                           // 4. get the vector
    const ssize_t size = static_cast<ssize_t>(list.size());  // size = 5

    ssize_t pos = index;       // pos = -2
    if (pos < 0) pos += size;  // pos = -2 + 5 = 3

    if (pos < 0 || pos >= size) {  // 3 is fine
        return ListResult::OutOfRange;
    }

    value = list[static_cast<size_t>(pos)];  // value = list[3] = "d"
    return ListResult::Ok;
}

// LSET mylist -1 "Z" on ["a","b","c","d","e"]
//  list becomes ["a","b","c","d","Z"], returns Ok. The handler sends +OK\r\n.
RedisDatabase::ListResult RedisDatabase::lset(const std::string& key, int index, const std::string& value) {
    std::lock_guard<std::mutex> lock(db_mutex);  // 1. lock

    if (hasNonListValue(key)) {  // 2. wrong type?
        return ListResult::WrongType;
    }

    auto it = list_store.find(key);  // 3. find the list
    if (it == list_store.end()) {
        return ListResult::Missing;  //    key doesn't exist
    }

    auto& list = it->second;  // 4. get the vector
    const ssize_t size = static_cast<ssize_t>(list.size());

    ssize_t pos = index;
    if (pos < 0) pos += size;

    if (pos < 0 || pos >= size) {
        return ListResult::OutOfRange;
    }

    list[static_cast<size_t>(pos)] = value;
    return ListResult::Ok;
}

// hash commands (HSET, HGET, HDEL, HLEN) are implemented in RedisDatabase as hset, hget, hdel, hlen
bool RedisDatabase::hasNonHashValue(const std::string& key) const {
    return kv_store.find(key) != kv_store.end() || list_store.find(key) != list_store.end();
}

// Returns 1 if the field is new, 0 if it overwrote an existing field, -1 if wrong type
ssize_t RedisDatabase::hset(const std::string& key, const std::string& field, const std::string& value) {
    std::lock_guard<std::mutex> lock(db_mutex);

    if (hasNonHashValue(key)) {
        return -1;  // wrong type
    }

    auto& hash = hash_store[key];
    const bool isNewField = hash.find(field) == hash.end();
    hash[field] = value;
    return isNewField ? 1 : 0;
}

// Returns Ok + value, Missing if key / field absent, WrongType if wrong type
RedisDatabase::HashResult RedisDatabase::hget(const std::string& key, const std::string& field, std::string& value) {
    std::lock_guard<std::mutex> lock(db_mutex);

    if (hasNonHashValue(key)) {
        return HashResult::WrongType;
    }

    auto it = hash_store.find(key);
    if (it == hash_store.end()) {
        return HashResult::Missing;
    }

    auto& hash = it->second;
    auto fieldIt = hash.find(field);
    if (fieldIt == hash.end()) {
        return HashResult::Missing;
    }

    value = fieldIt->second;
    return HashResult::Ok;
}

// returns 1 if the field was removed, 0 if the field was not found, -1 if wrong type
ssize_t RedisDatabase::hdel(const std::string& key, const std::string& field) {
    std::lock_guard<std::mutex> lock(db_mutex);

    if (hasNonHashValue(key)) {
        return -1;  // wrong type
    }

    auto it = hash_store.find(key);
    if (it == hash_store.end()) {
        return 0;  // not found
    }

    auto& hash = it->second;
    auto fieldIt = hash.find(field);
    if (fieldIt == hash.end()) {
        return 0;  // not found
    }

    hash.erase(fieldIt);
    return 1;  // removed
}

// returns the number of fields in the hash, or 0 if the key is not a hash and -1 if wrong type
ssize_t RedisDatabase::hlen(const std::string& key) {
    std::lock_guard<std::mutex> lock(db_mutex);

    if (hasNonHashValue(key)) {
        return -1;  // wrong type
    }

    auto it = hash_store.find(key);
    if (it == hash_store.end()) {
        return 0;  // not found
    }

    return static_cast<ssize_t>(it->second.size());
}

// hexists returns 1 if the field exists, 0 if it does not, and -1 if the key is not a hash
ssize_t RedisDatabase::hexists(const std::string& key, const std::string& field) {
    std::lock_guard<std::mutex> lock(db_mutex);
    if (hasNonHashValue(key)) {
        return -1;  // wrong type
    }

    auto it = hash_store.find(key);
    if (it == hash_store.end()) {
        return 0;  // not found
    }

    auto& hash = it->second;
    auto fieldIt = hash.find(field);
    if (fieldIt == hash.end()) {
        return 0;  // not found
    }

    return 1;  // exists
}

// hgetall returns HashResult::WrongType if the key is not a hash, otherwise fills the fields vector with all field names and returns HashResult::Ok
RedisDatabase::HashResult RedisDatabase::hgetall(const std::string& key, std::vector<std::string>& fields) {
    std::lock_guard<std::mutex> lock(db_mutex);

    if (hasNonHashValue(key)) {
        return HashResult::WrongType;
    }

    fields.clear();
    auto it = hash_store.find(key);
    if (it == hash_store.end()) {
        return HashResult::Ok;  // no fields, but not wrong type
    }

    for (const auto& kv : it->second) {
        fields.push_back(kv.first);
        fields.push_back(kv.second);
    }
    return HashResult::Ok;
}

// keys of a hash hkeys — push only kv.first
// values of a hash hvals — push only kv.second
RedisDatabase::HashResult RedisDatabase::hvals(const std::string& key, std::vector<std::string>& values) {
    std::lock_guard<std::mutex> lock(db_mutex);

    if (hasNonHashValue(key)) {
        return HashResult::WrongType;
    }

    values.clear();
    auto it = hash_store.find(key);
    if (it == hash_store.end()) {
        return HashResult::Ok;  // missing key → empty array
    }

    for (const auto& kv : it->second) {
        values.push_back(kv.second);  // field value only
    }
    return HashResult::Ok;
}

RedisDatabase::HashResult RedisDatabase::hkeys(const std::string& key, std::vector<std::string>& fields) {
    std::lock_guard<std::mutex> lock(db_mutex);

    if (hasNonHashValue(key)) {
        return HashResult::WrongType;
    }

    fields.clear();
    auto it = hash_store.find(key);
    if (it == hash_store.end()) {
        return HashResult::Ok;  // missing key → empty array
    }

    for (const auto& kv : it->second) {
        fields.push_back(kv.first);  // field name only
    }
    return HashResult::Ok;
}

ssize_t RedisDatabase::hmset(const std::string& key, const std::vector<std::pair<std::string, std::string>>& pairs) {
    std::lock_guard<std::mutex> lock(db_mutex);
    if (hasNonHashValue(key)) {
        return -1;  // wrong type
    }

    auto& hash = hash_store[key];
    for (const auto& p : pairs) {
        hash[p.first] = p.second;
    }
    return static_cast<ssize_t>(pairs.size());
}

/// Dump the database to a file in a simple text format. Each line represents a key-value pair, list, or hash.
/// The format is:
/// K key value       for key-value pairs
/// L key item1 item2 ...  for lists
/// H key field1:value1 field2:value2 ...  for hashes
bool RedisDatabase::dump(const std::string& filename) {
    std::lock_guard<std::mutex> lock(db_mutex);
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Failed to open file: " << filename << std::endl;
        return false;
    }

    for (const auto& kv : kv_store) {
        file << "K " << kv.first << " " << kv.second << "\n";
    }
    for (const auto& kv : list_store) {
        file << "L " << kv.first;
        for (const auto& item : kv.second) {
            file << " " << item;
        }
        file << "\n";
    }
    for (const auto& kv : hash_store) {
        file << "H " << kv.first;
        for (const auto& item : kv.second) {
            file << " " << item.first << ":" << item.second;
        }
        file << "\n";
    }

    return true;
}
/*
examples of dump file format:
K key1 value1
K key2 value2
L list1 item1 item2 item3
H hash1 field1:value1 field2:value2

key-value (K)
kv_store[name] = "Alice"
list_store["list1"] = {"item1", "item2", "item3"};
hash_store["hash1"] = {{"field1", "value1"}, {"field2", "value2"}};
hash_store["user:100"] = {
    {"name", "Alice"},
    {"email", "alice@example.com"}
};
*/

bool RedisDatabase::load(const std::string& filename) {
    std::lock_guard<std::mutex> lock(db_mutex);
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Failed to open file: " << filename << std::endl;
        return false;
    }

    kv_store.clear();
    list_store.clear();
    hash_store.clear();

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) continue;
        std::istringstream iss(line);
        std::string type;
        iss >> type;
        if (type == "K") {
            std::string key, value;
            iss >> key >> value;
            kv_store[key] = value;
        } else if (type == "L") {
            std::string key;
            iss >> key;
            std::vector<std::string> items;
            std::string item;
            while (iss >> item) {
                items.push_back(item);
            }
            list_store[key] = items;
        } else if (type == "H") {
            std::string key;
            iss >> key;
            std::unordered_map<std::string, std::string> hash;
            std::string field_value;
            while (iss >> field_value) {
                auto pos = field_value.find(':');
                if (pos != std::string::npos) {
                    std::string field = field_value.substr(0, pos);
                    std::string value = field_value.substr(pos + 1);
                    hash[field] = value;
                }
            }
            hash_store[key] = hash;
        }
    }

    return true;
}
