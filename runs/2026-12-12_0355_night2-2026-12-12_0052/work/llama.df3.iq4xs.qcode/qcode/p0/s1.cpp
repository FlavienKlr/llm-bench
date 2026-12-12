#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <stdexcept>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("capacity must be > 0");
    }

    // Returns a copy of the value if key exists, else std::nullopt.
    std::optional<V> get(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second.list_it);
        return it->second.value;
    }

    // Inserts or updates key. Evicts LRU entry if capacity exceeded.
    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value and move to front
            it->second.value = value;
            list_.splice(list_.begin(), list_, it->second.list_it);
            return;
        }
        // Evict if at capacity
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.key);
            list_.pop_back();
        }
        // Insert new entry at front
        list_.emplace_front(Entry{key, value, list_.begin()});
        map_[key] = std::prev(list_.end()); // begin() is front; use begin() iterator
        // Fix: the iterator stored in the entry and in the map should match.
        // Re-do this more carefully:
        // Actually let me redo the insertion logic cleanly.
        // Remove what we just did and redo:
        map_.erase(key);
        list_.pop_front();

        list_.emplace_front(Entry{key, value, {}});
        auto lit = list_.begin();
        lit->list_it = lit;
        map_[key] = lit;
    }

    // Returns true if key was found and erased.
    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second.list_it);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(smutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Entry {
        K key;
        V value;
        typename std::list<Entry>::iterator list_it;
    };

    std::size_t capacity_;
    mutable std::shared_mutex smutex_;
    std::mutex mutex_; // Used for unique access; smutex_ for shared
    std::list<Entry> list_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<Entry>::iterator> map_;
};
