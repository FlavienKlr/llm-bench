#include <algorithm>
#include <cassert>
#include <set>
#include <string>
#include <utility>
#include <vector>

struct Interval {
    int lo, hi;
};

// Comparator: by lo, then hi
inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}
inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}

class IntervalTree {
    // Maintained sorted by lo; augmented with maxHi for pruning
    std::set<Interval> ivs_;
    std::multimap<int, int> endMap_; // hi -> count, for fast max tracking

    int computeMaxHi() const {
        int mx = INT32_MIN;
        for (auto& iv : ivs_) mx = std::max(mx, iv.hi);
        return mx;
    }

public:
    int maxHi_ = INT32_MIN;

    bool insert(const Interval& iv) {
        if (iv.lo > iv.hi) return false;
        auto result = ivs_.insert(iv);
        if (!result.second) return false; // duplicate
        maxHi_ = computeMaxHi();
        endMap_[iv.hi]++;
        return true;
    }

    bool erase(const Interval& iv) {
        auto it = ivs_.find(iv);
        if (it == ivs_.end()) return false;
        auto em = endMap_.find(iv.hi);
        if (em != endMap_.end()) {
            if (--em->second == 0) endMap_.erase(em);
        }
        ivs_.erase(it);
        maxHi_ = computeMaxHi();
        return true;
    }

    // All stored intervals that overlap point p (inclusive: lo <= p && p <= hi)
    std::vector<Interval> query(int p) const {
        std::vector<Interval> result;
        if (ivs_.empty()) return result;
        // Scan all intervals whose lo <= p; skip if their hi < p
        // Optimization: use lower_bound to skip intervals with lo > p
        for (auto it = ivs_.lower_bound(Interval{p, INT32_MIN});
             ; ++it) {
            if (it == ivs_.begin() && it != ivs_.end()) {
                // Move back to beginning to scan all
                it = ivs_.begin();
            }
            break;
        }
        // Brute force with early termination via maxHi
        if (maxHi_ < p) return result; // no interval reaches p
        for (auto it = ivs_.begin(); it != ivs_.end(); ++it) {
            if (it->lo > p) break; // sorted by lo, no more can contain p
            if (it->hi >= p) result.push_back(*it);
        }
        return result;
    }

    bool empty() const { return ivs_.empty(); }
    size_t size() const { return ivs_.size(); }
    void clear() { ivs_.clear(); endMap_.clear(); maxHi_ = INT32_MIN; }
};

int main() {
    // Test empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        assert(t.query(5).empty());
        assert(!t.erase({1, 10}));
    }

    // Basic insert and query
    {
        IntervalTree t;
        assert(t.insert({1, 5}));
        assert(t.insert({3, 8}));
        assert(t.insert({10, 15}));
        assert(!t.empty());
        assert(t.size() == 3);

        // Point inside first interval
        auto r = t.query(1);
        assert(r.size() == 1);
        assert(r[0] == (Interval{1, 5}));

        // Point inside overlapping intervals [1,5] and [3,8]
        r = t.query(3);
        assert(r.size() == 2);

        // Point inside only [3,8]
        r = t.query(6);
        assert(r.size() == 1);
        assert(r[0] == (Interval{3, 8}));

        // Point inside third interval
        r = t.query(12);
        assert(r.size() == 1);
        assert(r[0] == (Interval{10, 15}));

        // Point outside all intervals
        r = t.query(0);
        assert(r.empty());
        r = t.query(20);
        assert(r.empty());

        // Point between intervals (9 is between 8 and 10)
        r = t.query(9);
        assert(r.empty());
    }

    // Touching endpoints (inclusive overlap)
    {
        IntervalTree t;
        assert(t.insert({1, 5}));
        assert(t.insert({5, 10}));

        // p=5 touches both endpoints
        auto r = t.query(5);
        assert(r.size() == 2);

        // p=1 is start of first
        r = t.query(1);
        assert(r.size() == 1);

        // p=10 is end of second
        r = t.query(10);
        assert(r.size() == 1);

        // p=6 is in second only
        r = t.query(6);
        assert(r.size() == 1);
    }

    // Erase
    {
        IntervalTree t;
        assert(t.insert({2, 6}));
        assert(t.insert({4, 9}));
        assert(t.insert({8, 12}));

        auto r = t.query(5);
        assert(r.size() == 2);

        assert(t.erase({4, 9}));
        assert(t.size() == 2);

        r = t.query(5);
        assert(r.size() == 1);
        assert(r[0] == (Interval{2, 6}));

        r = t.query(8);
        assert(r.size() == 1);
        assert(r[0] == (Interval{8, 12}));

        // Erase non-existent
        assert(!t.erase({4, 9}));

        // Erase all
        assert(t.erase({2, 6}));
        assert(t.erase({8, 12}));
        assert(t.empty());
        assert(t.query(5).empty());
        assert(t.query(10).empty());
    }

    // Duplicate insert
    {
        IntervalTree t;
        assert(t.insert({3, 7}));
        assert(!t.insert({3, 7}));
        assert(t.size() == 1);
    }

    // Point-interval (lo == hi)
    {
        IntervalTree t;
        assert(t.insert({5, 5}));
        assert(t.insert({5, 10}));
        assert(t.insert({1, 5}));

        auto r = t.query(5);
        assert(r.size() == 3);

        r = t.query(4);
        assert(r.size() == 1);
        assert(r[0] == (Interval{1, 5}));

        r = t.query(6);
        assert(r.size() == 1);
        assert(r[0] == (Interval{5, 10}));
    }

    // Clear
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({2, 4});
        t.clear();
        assert(t.empty());
        assert(t.query(2).empty());
    }

    return 0;
}
