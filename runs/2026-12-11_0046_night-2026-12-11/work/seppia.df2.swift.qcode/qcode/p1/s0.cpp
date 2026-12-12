#include <algorithm>
#include <cassert>
#include <iostream>
#include <set>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        return lo != o.lo ? lo < o.lo : hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    std::multiset<Interval> starts_;
    std::set<int> ends_;

public:
    void insert(int lo, int hi) {
        starts_.insert({lo, hi});
        ends_.insert(hi);
    }

    bool erase(int lo, int hi) {
        auto it = starts_.find({lo, hi});
        if (it == starts_.end()) return false;
        ends_.erase(ends_.find(hi));
        starts_.erase(it);
        return true;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        for (auto it = starts_.lower_bound({pt, INT32_MIN});
             it != starts_.end() && it->lo <= pt; ++it) {
            if (it->hi >= pt) res.push_back(*it);
        }
        return res;
    }
};

int main() {
    // --- empty tree ---
    {
        IntervalTree t;
        assert(t.query(0).empty());
        assert(!t.erase(0, 5));
    }

    // --- basic overlap detection ---
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(6, 10);

        auto r = t.query(0);
        assert(r.empty());

        r = t.query(1);
        assert(r.size() == 1 && r[0] == Interval{1, 5});

        r = t.query(2);
        assert(r.size() == 1 && r[0] == Interval{1, 5});

        r = t.query(4);
        assert(r.size() == 2);
    }

    // --- touching endpoints (closed intervals) ---
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 9);
        t.insert(9, 12);

        auto r = t.query(5);
        assert(r.size() == 2);

        r = t.query(9);
        assert(r.size() == 2);

        assert(t.query(0).empty());
        assert(t.query(13).empty());
    }

    // --- duplicate intervals ---
    {
        IntervalTree t;
        t.insert(2, 4);
        t.insert(2, 4);

        auto r = t.query(3);
        assert(r.size() == 2);

        assert(t.erase(2, 4));
        r = t.query(3);
        assert(r.size() == 1);
    }

    // --- erase correctness ---
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(2, 3);
        t.insert(4, 6);

        assert(t.erase(4, 6));
        assert(!t.erase(4, 6));

        auto r = t.query(5);
        assert(r.size() == 1 && r[0] == Interval{1, 10});

        assert(t.erase(1, 10));
        assert(t.query(5).empty());
    }

    // --- erase restores empty ---
    {
        IntervalTree t;
        t.insert(7, 7);
        assert(t.query(7).size() == 1);
        t.erase(7, 7);
        assert(t.query(7).empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
