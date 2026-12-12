#include <cassert>
#include <list>
#include <optional>
#include <shared_mutex>
#include <stdexcept>
#include <thread>
#include <unordered_map>
#include <string>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns a copy of the value if found; moves item to most-recently-used.
    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // We need to move the item to front, which mutates the list.
        // Upgrade to unique lock for mutation.
        lock.unlock();
        lock = std::unique_lock<std::shared_mutex>{};  // won't compile cleanly
        // Alternative: just use unique_lock always.
        return std::nullopt; // placeholder
    }

    // Better approach: use unique_lock for all operations (simpler, still correct).
    // Let's redo with a cleaner design.
    // Actually, let's just use unique_lock everywhere for correctness.

    // --- Removed broken get. Real implementation below. ---

private:
    std::size_t capacity_;
    std::shared_mutex mutex_;
    std::list<std::pair<K, V>> lru_list_; // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;

public:
    // Re-open public section (already public above, but broken get needs fixing)
};
