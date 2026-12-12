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
};

class IntervalTree {
    std::multiset<Interval> m_ivs;

public:
    void insert(int lo, int hi) { m_ivs.insert({lo, hi}); }

    void erase(int lo, int hi) { m_ivs.erase({lo, hi}); }

    bool empty() const { return m_ivs.empty(); }

    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> res;
        if (m_ivs.empty()) return res;
        auto it = m_ivs.lower_bound({pt, INT32_MIN});
        if (it != m_ivs.begin()) {
            auto prev = std::prev(it);
            if (prev->lo <= pt && prev->hi >= pt)
                res.emplace_back(prev->lo, prev->hi);
        }
        for (; it != m_ivs.end() && it->lo <= pt; ++it)
            res.emplace_back(it->lo, it->hi);
        return res;
    }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());

    // Basic overlaps
    t.insert(1, 10);
    t.insert(5, 15);
    t.insert(20, 30);
    assert(!t.empty());

    auto r = t.query(5);
    assert(r.size() == 2); // [1,10] and [5,15] both contain 5

    r = t.query(12);
    assert(r.size() == 1); // only [5,15]

    r = t.query(0);
    assert(r.empty()); // no interval covers 0

    r = t.query(25);
    assert(r.size() == 1); // [20,30]

    // Touching endpoints (closed intervals)
    IntervalTree t2;
    t2.insert(1, 5);
    t2.insert(5, 10);
    t2.insert(10, 15);
    r = t2.query(5);
    assert(r.size() == 2); // [1,5] and [5,10]
    r = t2.query(10);
    assert(r.size() == 2); // [5,10] and [10,15]
    r = t2.query(3);
    assert(r.size() == 1); // [1,5]

    // Erase
    t2.erase(5, 10);
    r = t2.query(5);
    assert(r.size() == 1); // only [1,5]
    r = t2.query(10);
    assert(r.size() == 1); // only [10,15]
    t2.erase(1, 5);
    t2.erase(10, 15);
    assert(t2.empty());
    assert(t2.query(5).empty());

    // Duplicate intervals
    IntervalTree t3;
    t3.insert(2, 8);
    t3.insert(2, 8);
    r = t3.query(5);
    assert(r.size() == 2);
    t3.erase(2, 8);
    r = t3.query(5);
    assert(r.size() == 1);
    t3.erase(2, 8);
    assert(t3.empty());

    // Insert many, query, erase all
    IntervalTree t4;
    for (int i = 0; i < 50; ++i)
        t4.insert(i, i + 10);
    r = t4.query(25);
    // intervals with lo<=25<=hi: lo in [15..25] and hi=lo+10>=25 => lo>=15
    assert(r.size() == 11); // lo=15..25
    t4.erase(0, 10);
    t4.erase(49, 59);
    for (int i = 1; i < 49; ++i) t4.erase(i, i + 10);
    assert(t4.empty());
    assert(t4.query(25).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
