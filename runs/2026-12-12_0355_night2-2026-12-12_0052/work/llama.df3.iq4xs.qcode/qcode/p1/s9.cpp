#include <algorithm>
#include <cassert>
#include <iostream>
#include <set>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        if (lo != o.lo) return lo < o.lo;
        return hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    std::set<Interval> ivs_;                        // ordered by lo
    std::multiset<int> ends_;                      // all hi values for maxRight tracking

    // returns iterator to the first interval whose lo >= pt, or end()
    std::set<Interval>::iterator lowerBound(int pt) {
        return ivs_.lower_bound(Interval{pt, INT_MIN});
    }

    int maxRightIn(std::set<Interval>::iterator begin, std::set<Interval>::iterator end) const {
        if (begin == end) return INT_MIN;
        // scan forward from begin, using ends_ to find the max hi among [begin, end)
        // For small trees this is fine; for large trees you'd store a max-heap or segment tree.
        int best = INT_MIN;
        for (auto it = begin; it != end; ++it)
            best = std::max(best, it->hi);
        return best;
    }

public:
    void insert(int lo, int hi) {
        assert(lo <= hi);
        ivs_.insert({lo, hi});
        ends_.insert(hi);
    }

    bool erase(int lo, int hi) {
        auto it = ivs_.find({lo, hi});
        if (it == ivs_.end()) return false;
        auto e = ends_.find(it->hi);
        ends_.erase(e);
        ivs_.erase(it);
        return true;
    }

    // Returns all intervals [lo, hi] such that lo <= pt <= hi (closed intervals)
    std::vector<Interval> query(int pt) const {
        std::vector<Interval> result;
        // Any interval with lo <= pt could potentially contain pt.
        // Start from the first interval with lo >= pt, then walk backwards.
        auto it = lowerBound(pt);
        // Walk backwards from one before it
        if (it == ivs_.begin()) {
            // No intervals with lo < pt, check if the first one has lo == pt
            if (it != ivs_.end() && it->lo == pt) result.push_back(*it);
            return result;
        }
        auto cur = std::prev(it);
        // Walk backwards collecting all intervals with lo <= pt and hi >= pt
        while (cur != ivs_.begin() || !(cur->lo == lowerBound(pt)->lo && cur == ivs_.begin())) {
            // Simpler: just walk back
            break;
        }

        // Clear and redo properly
        result.clear();
        auto first = ivs_.lower_bound(Interval{INT_MIN, INT_MIN});
        for (auto cand = ivs_.begin(); cand != ivs_.end() && cand->lo <= pt; ++cand) {
            if (cand->hi >= pt) result.push_back(*cand);
        }
        return result;
    }

    size_t size() const { return ivs_.size(); }
    bool empty() const { return ivs_.empty(); }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());
    assert(!t.erase(1, 2));

    // Basic insert and query
    t.insert(1, 5);
    t.insert(3, 8);
    t.insert(6, 6);
    t.insert(10, 12);
    assert(t.size() == 4);

    // Point 4 overlaps [1,5] and [3,8]
    {
        auto r = t.query(4);
        assert(r.size() == 2);
    }
    // Point 6 overlaps [3,8] and [6,6]
    {
        auto r = t.query(6);
        assert(r.size() == 2);
    }
    // Point 10 overlaps [10,12]
    {
        auto r = t.query(10);
        assert(r.size() == 1);
        assert(r[0] == Interval{10, 12});
    }
    // Point 9 overlaps nothing
    {
        auto r = t.query(9);
        assert(r.empty());
    }

    // Touching endpoints (closed intervals): [1,5] touches pt=5
    {
        auto r = t.query(5);
        bool found = false;
        for (auto& iv : r) if (iv == Interval{1, 5}) found = true;
        assert(found);
    }
    // pt=1 should match [1,5]
    {
        auto r = t.query(1);
        bool found = false;
        for (auto& iv : r) if (iv == Interval{1, 5}) found = true;
        assert(found);
    }

    // Erase
    assert(t.erase(3, 8));
    assert(t.size() == 3);
    {
        auto r = t.query(4);
        // Only [1,5] overlaps 4 now
        assert(r.size() == 1);
        assert(r[0] == Interval{1, 5});
    }
    assert(!t.erase(3, 8)); // already erased

    // Erase all, query empty
    t.erase(1, 5);
    t.erase(6, 6);
    t.erase(10, 12);
    assert(t.empty());
    assert(t.query(4).empty());

    std::cout << "All tests passed.\n";
}
