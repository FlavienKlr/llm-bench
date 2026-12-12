#include <algorithm>
#include <cassert>
#include <vector>

struct IntervalTree {
    struct Interval {
        int lo, hi;
        int max_hi;
        Interval(int l = 0, int h = 0) : lo(l), hi(h), max_hi(h) {}
        bool operator<(const Interval& o) const {
            if (lo != o.lo) return lo < o.lo;
            return hi < o.hi;
        }
    };

    std::vector<Interval> data; // sorted by lo

    void recompute_max(int idx) {
        data[idx].max_hi = data[idx].hi;
        for (int c : children(idx)) {
            if (c >= 0) recompute_max(c);
        }
    }

    void build() {
        int n = data.size();
        for (int i = n - 2; i >= 0; --i) {
            for (int c : children(i)) {
                if (c >= 0) data[i].max_hi = std::max(data[i].max_hi, data[c].max_hi);
            }
        }
    }

    void insert(int lo, int hi) {
        Interval iv(lo, hi);
        if (hi < lo) std::swap(iv.lo, iv.hi);
        // Insert into sorted position
        auto it = std::lower_bound(data.begin(), data.end(), iv);
        data.insert(it, iv);
        build();
    }

    void erase(int lo, int hi) {
        if (hi < lo) std::swap(lo, hi);
        Interval key(lo, hi);
        auto it = std::lower_bound(data.begin(), data.end(), key);
        if (it != data.end() && !(hi < it->lo) && !(it->hi < lo)) {
            // Verify exact match
            if (it->lo == lo && it->hi == hi) {
                data.erase(it);
                build();
                return;
            }
        }
    }

    // Query: all intervals [lo,hi] such that lo <= point <= hi
    std::vector<std::pair<int,int>> query(int point) const {
        std::vector<std::pair<int,int>> result;
        if (data.empty()) return result;
        // Find first interval with lo <= point, then scan
        // We use an iterative approach over sorted array
        for (size_t i = 0; i < data.size(); ++i) {
            if (data[i].lo > point) break;
            if (data[i].max_hi < point) continue;
            if (data[i].hi >= point) {
                result.emplace_back(data[i].lo, data[i].hi);
            }
        }
        return result;
    }

    bool empty() const { return data.empty(); }
    size_t size() const { return data.size(); }

private:
    // Not using a full node-based tree; using sorted array with max_hi prefix approach
    // children not needed for array-based; recompute_max/build done via scan
    std::vector<int> children(int) const { return {}; }
};

// Simpler correct implementation using sorted intervals with auxiliary structure
struct SimpleIntervalTree {
    struct Interval {
        int lo, hi;
        bool operator<(const Interval& o) const {
            if (lo != o.lo) return lo < o.lo;
            return hi < o.hi;
        }
        bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    };

    std::vector<Interval> ints; // sorted by lo then hi

    void insert(int lo, int hi) {
        if (lo > hi) std::swap(lo, hi);
        Interval iv{lo, hi};
        auto it = std::lower_bound(ints.begin(), ints.end(), iv);
        ints.insert(it, iv);
    }

    bool erase(int lo, int hi) {
        if (lo > hi) std::swap(lo, hi);
        Interval iv{lo, hi};
        auto it = std::lower_bound(ints.begin(), ints.end(), iv);
        if (it != ints.end() && *it == iv) {
            ints.erase(it);
            return true;
        }
        return false;
    }

    // Return all intervals [l,r] in tree such that l <= p <= r
    std::vector<Interval> query(int p) const {
        std::vector<Interval> res;
        // Binary search for first interval with lo >= p
        // All intervals with lo > p don't contain p (since lo > p)
        // Among intervals with lo <= p, those with hi >= p contain p
        auto it = std::upper_bound(ints.begin(), ints.end(), Interval{p, 0});
        // Scan backwards from it for lo <= p, and forward checking hi >= p
        for (auto jt = ints.begin(); jt != it; ++jt) {
            if (jt->hi >= p) res.push_back(*jt);
        }
        return res;
    }

    bool empty() const { return ints.empty(); }
    size_t size() const { return ints.size(); }
    void clear() { ints.clear(); }
};

int main() {
    // Empty tree
    SimpleIntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());

    // Insert some intervals
    t.insert(1, 5);
    t.insert(3, 8);
    t.insert(6, 10);
    t.insert(12, 15);
    t.insert(14, 20);

    assert(t.size() == 5);
    assert(!t.empty());

    // Query point inside multiple intervals
    {
        auto res = t.query(4);
        // Intervals containing 4: [1,5] and [3,8]
        assert(res.size() == 2);
    }

    // Query point in single interval
    {
        auto res = t.query(7);
        // [3,8] and [6,10]
        assert(res.size() == 2);
    }

    // Query at endpoint (touching endpoints)
    {
        auto res = t.query(5);
        // [1,5] (hi==5), [3,8] (3<=5<=8)
        assert(res.size() == 2);
    }

    // Touching endpoint at start
    {
        auto res = t.query(6);
        // [3,8] (3<=6<=8), [6,10] (lo==6)
        assert(res.size() == 2);
    }

    // Point not covered by any interval
    {
        auto res = t.query(0);
        assert(res.empty());
    }

    {
        auto res = t.query(11);
        assert(res.empty());
    }

    // Query with point beyond all intervals
    {
        auto res = t.query(25);
        assert(res.empty());
    }

    // Erase existing interval
    {
        bool ok = t.erase(3, 8);
        assert(ok);
        assert(t.size() == 4);
        auto res = t.query(4);
        // Only [1,5] contains 4 now
        assert(res.size() == 1);
    }

    // Erase non-existing interval
    {
        bool ok = t.erase(3, 8);
        assert(!ok);
    }

    // Erase another
    t.erase(1, 5);
    assert(t.size() == 3);
    // Remaining: [6,10], [12,15], [14,20]
    {
        auto res = t.query(13);
        // [12,15] only
        assert(res.size() == 1);
        assert(res[0].lo == 12 && res[0].hi == 15);
    }

    // Erase all, then verify empty
    t.erase(6, 10);
    t.erase(12, 15);
    t.erase(14, 20);
    assert(t.empty());
    assert(t.query(15).empty());

    // Test inserting duplicate intervals
    SimpleIntervalTree t2;
    t2.insert(2, 4);
    t2.insert(2, 4); // duplicate
    assert(t2.size() == 2);
    auto dup = t2.query(3);
    assert(dup.size() == 2);

    // Erase one duplicate
    assert(t2.erase(2, 4));
    assert(t2.size() == 1);

    // Test single-point intervals
    SimpleIntervalTree t3;
    t3.insert(5, 5);
    assert(t3.query(5).size() == 1);
    assert(t3.query(4).empty());
    assert(t3.query(6).empty());

    // Insert intervals where lo > hi (should swap)
    SimpleIntervalTree t4;
    t4.insert(10, 1);
    assert(t4.query(5).size() == 1);
    assert(t4.query(10).size() == 1);
    assert(t4.query(1).size() == 1);
    assert(t4.query(0).empty());

    return 0;
}
