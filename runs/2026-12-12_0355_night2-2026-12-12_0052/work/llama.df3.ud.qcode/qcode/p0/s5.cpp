#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // We need to move to front, which mutates — upgrade isn't trivial,
        // so use a unique_lock approach for simplicity and correctness.
        lock.unlock();

        std::unique_lock<std::shared_mutex> ulock(mutex_);
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front of LRU list
        list_.erase(it->second);
        list_.push_front({key, it->second->second});
        it->second = list_.begin();
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing: move to front
            list_.erase(it->second);
            it->second->second = value;
            list_.push_front({key, value});
            it->second = list_.begin();
            return;
        }
        if (map_.size() >= capacity_) {
            // Evict least recently used (back)
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutable_shared_mutex_placeholder_; // placeholder
};
