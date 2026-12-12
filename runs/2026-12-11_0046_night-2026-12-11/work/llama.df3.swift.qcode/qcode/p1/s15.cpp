#include <algorithm>
#include <cassert>
#include <iostream>
#include <set>
#include <string>
#include <utility>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        if (lo != o.lo) return lo < o.lo;
        return hi < o.hi;
    }
};

class IntervalTree {
    std::set<Interval> ivs_;

public:
    void insert(int lo, int hi) {
        assert(lo <= hi);
        ivs_.insert({lo, hi});
    }

    bool erase(int lo, int hi) {
        return ivs_.erase({lo, hi}) > 0;
    }

    std::vector<std::pair<int, int>> query(int pt) const {
        std::vector<std::pair<int, int>> res;
        auto lo = ivs_.lower_bound({pt, INT32_MIN});
        auto hi = ivs_.upper_bound({pt, INT32_MAX});
        if (lo != ivs_.begin()) --lo;
        for (auto it = lo; it != hi; ++it) {
            if (it->lo <= pt && it->hi >= pt)
                res.push_back({it->lo, it->hi});
        }
        return res;
    }

    bool empty() const { return ivs_.empty(); }
    size_t size() const { return ivs_.size(); }
};

static std::vector<std::pair<int,int>> sorted(std::vector<std::pair<int,int>> v) {
    std::sort(v.begin(), v.end());
    return v;
}

int main() {
    // empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(t.query(-999).empty());
        assert(t.query(1e6).empty());
        assert(!t.erase(0, 0));
        assert(t.size() == 0);
    }

    // single interval
    {
        IntervalTree t;
        t.insert(3, 7);
        assert(!t.empty());
        assert(t.size() == 1);

        auto q = t.query(3);
        assert(q.size() == 1 && q[0] == std::make_pair(3, 7));

        q = t.query(7);
        assert(q.size() == 1 && q[0] == std::make_pair(3, 7));

        q = t.query(5);
        assert(q.size() == 1);

        assert(t.query(2).empty());
        assert(t.query(8).empty());
    }

    // overlapping intervals
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(6, 10);
        t.insert(11, 15);
        assert(t.size() == 4);

        // point 4 hits [1,5] and [3,8]
        auto q = sorted(t.query(4));
        assert(q.size() == 2);
        assert(q[0] == std::make_pair(1, 5));
        assert(q[1] == std::make_pair(3, 8));

        // point 7 hits [3,8] and [6,10]
        q = sorted(t.query(7));
        assert(q.size() == 2);
        assert(q[0] == std::make_pair(3, 8));
        assert(q[1] == std::make_pair(6, 10));

        // point 10 hits [6,10] and [11,15]? no. just [6,10]
        q = sorted(t.query(10));
        assert(q.size() == 1);
        assert(q[0] == std::make_pair(6, 10));

        // point 11 hits [11,15]
        q = sorted(t.query(11));
        assert(q.size() == 1);
        assert(q[0] == std::make_pair(11, 15));
    }

    // touching endpoints
    {
        IntervalTree t;
        t.insert(1, 3);
        t.insert(3, 5);
        t.insert(5, 7);

        // point 3 overlaps [1,3] and [3,5]
        auto q = sorted(t.query(3));
        assert(q.size() == 2);

        // point 5 overlaps [3,5] and [5,7]
        q = sorted(t.query(5));
        assert(q.size() == 2);

        // point 1 overlaps [1,3]
        q = t.query(1);
        assert(q.size() == 1);

        // point 7 overlaps [5,7]
        q = t.query(7);
        assert(q.size() == 1);

        // point 0 and 8 hit nothing
        assert(t.query(0).empty());
        assert(t.query(8).empty());
    }

    // erase
    {
        IntervalTree t;
        t.insert(2, 6);
        t.insert(4, 9);
        t.insert(8, 12);

        // erase existing
        assert(t.erase(4, 9));
        assert(t.size() == 2);

        // point 5 now hits only [2,6]
        auto q = sorted(t.query(5));
        assert(q.size() == 1);
        assert(q[0] == std::make_pair(2, 6));

        // erase non-existing
        assert(!t.erase(4, 9));
        assert(!t.erase(0, 1));
        assert(t.size() == 2);

        // erase remaining
        assert(t.erase(2, 6));
        assert(t.erase(8, 12));
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // point intervals (lo == hi)
    {
        IntervalTree t;
        t.insert(5, 5);
        t.insert(5, 5);  // duplicate
        assert(t.size() == 1);  // set deduplicates

        auto q = t.query(5);
        assert(q.size() == 1);
        assert(t.query(4).empty());
        assert(t.query(6).empty());
    }

    // many intervals, boundary stress
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i)
            t.insert(i, i + 5);
        assert(t.size() == 50);

        // point 25 overlaps intervals where lo <= 25 <= lo+5, i.e. lo in [20,25]
        auto q = t.query(25);
        assert(q.size() == 6);

        // point 0 overlaps [0,5] only
        q = t.query(0);
        assert(q.size() == 1);

        // point 49 overlaps [44,49],...,[49,54] => lo in [44,49]
        q = t.query(49);
        assert(q.size() == 6);

        // point 100 hits nothing
        assert(t.query(100).empty());
        assert(t.query(-1).empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
