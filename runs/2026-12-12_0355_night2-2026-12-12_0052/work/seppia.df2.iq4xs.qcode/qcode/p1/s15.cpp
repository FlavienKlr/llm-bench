#include <algorithm>
#include <cassert>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        if (lo != o.lo) return lo < o.lo;
        return hi < o.hi;
    }
};

class IntervalTree {
    std::vector<Interval> iv; // sorted by lo, then hi

public:
    void insert(Interval a) {
        iv.push_back(a);
        std::sort(iv.begin(), iv.end());
    }

    void erase(Interval a) {
        iv.erase(std::find(iv.begin(), iv.end(), a));
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        for (auto& a : iv) {
            if (a.lo > point) break;       // sorted, no future interval can contain point
            if (a.hi >= point) result.push_back(a);
        }
        return result;
    }

    bool empty() const { return iv.empty(); }
    size_t size() const { return iv.size(); }
};

int main() {
    // --- empty tree ---
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());

    // --- insert and query overlaps ---
    t.insert({1, 10});
    t.insert({3, 7});
    t.insert({8, 15});
    t.insert({20, 25});

    auto r = t.query(5);
    assert(r.size() == 2); // [1,10] and [3,7]

    r = t.query(10);
    assert(r.size() == 2); // [1,10] and [8,15]

    r = t.query(12);
    assert(r.size() == 1); // [8,15]

    r = t.query(0);
    assert(r.empty()); // before all intervals

    r = t.query(30);
    assert(r.empty()); // after all intervals

    // --- touching endpoints (inclusive) ---
    r = t.query(1);
    assert(r.size() == 1); // [1,10] starts exactly at 1

    r = t.query(25);
    assert(r.size() == 1); // [20,25] ends exactly at 25

    // point just outside touching
    r = t.query(16);
    assert(r.empty()); // gap between 15 and 20

    // --- erase ---
    t.erase({3, 7});
    r = t.query(5);
    assert(r.size() == 1); // only [1,10] remains

    t.erase({8, 15});
    r = t.query(10);
    assert(r.size() == 1); // only [1,10]

    // erase non-existent interval (should not crash)
    IntervalTree t2;
    t2.insert({2, 4});
    t2.erase({5, 9});
    assert(t2.size() == 1);

    // --- multiple intervals overlapping at a point ---
    IntervalTree t3;
    t3.insert({0, 100});
    t3.insert({50, 150});
    t3.insert({25, 75});
    t3.insert({10, 30});

    r = t3.query(60);
    assert(r.size() == 3); // [0,100], [50,150], [25,75]

    r = t3.query(20);
    assert(r.size() == 2); // [0,100], [10,30]

    // erase from multi-interval tree
    t3.erase({50, 150});
    r = t3.query(60);
    assert(r.size() == 2); // [0,100] and [25,75]

    // --- empty tree after all erasures ---
    IntervalTree t4;
    t4.insert({5, 5});
    t4.erase({5, 5});
    assert(t4.empty());
    assert(t4.query(5).empty());

    // --- duplicate inserts ---
    IntervalTree t5;
    t5.insert({1, 2});
    t5.insert({1, 2});
    r = t5.query(1);
    assert(r.size() == 2);
    t5.erase({1, 2});
    r = t5.query(1);
    assert(r.size() == 1); // only one erased

    // --- all touching at a single point ---
    IntervalTree t6;
    t6.insert({1, 5});
    t6.insert({5, 10});
    t6.insert({5, 3});
    r = t6.query(5);
    assert(r.size() == 3);

    std::puts("All tests passed.");
}
