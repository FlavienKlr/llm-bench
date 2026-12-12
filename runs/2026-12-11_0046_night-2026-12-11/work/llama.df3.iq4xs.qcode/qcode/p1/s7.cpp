#include <algorithm>
#include <cassert>
#include <vector>

struct Interval {
    int lo, hi;
};

class IntervalTree {
    std::vector<Interval> iv;

    int findOverlapping(const Interval& q) const {
        for (int i = 0; i < (int)iv.size(); ++i) {
            if (iv[i].lo <= q.hi && iv[i].hi >= q.lo)
                return i;
        }
        return -1;
    }

public:
    void insert(Interval in) {
        int pos = findOverlapping(in);
        if (pos == -1) {
            iv.push_back(in);
        } else {
            iv[pos].lo = std::min(iv[pos].lo, in.lo);
            iv[pos].hi = std::max(iv[pos].hi, in.hi);
        }
    }

    bool erase(int lo, int hi) {
        int pos = findOverlapping({lo, hi});
        if (pos == -1) return false;
        iv.erase(iv.begin() + pos);
        return true;
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        for (const auto& in : iv) {
            if (in.lo <= point && in.hi >= point) {
                result.push_back(in);
            }
        }
        return result;
    }

    bool empty() const { return iv.empty(); }
    size_t size() const { return iv.size(); }
};

int main() {
    // Test: empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
        assert(!t.erase(0, 10));
    }

    // Test: insert and query overlapping
    {
        IntervalTree t;
        t.insert({1, 5});
        assert(t.size() == 1);
        auto r = t.query(3);
        assert(r.size() == 1 && r[0].lo == 1 && r[0].hi == 5);
        r = t.query(1);
        assert(r.size() == 1);
        r = t.query(5);
        assert(r.size() == 1);
        r = t.query(0);
        assert(r.empty());
        r = t.query(6);
        assert(r.empty());
    }

    // Test: touching endpoints
    {
        IntervalTree t;
        t.insert({2, 4});
        auto r = t.query(4);
        assert(r.size() == 1);
        r = t.query(2);
        assert(r.size() == 1);
    }

    // Test: merging overlapping intervals on insert
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        assert(t.size() == 1);
        r = t.query(4);
        assert(r.size() == 1 && r[0].lo == 1 && r[0].hi == 8);
    }

    // Test: merging contained interval
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({3, 5});
        assert(t.size() == 1);
        r = t.query(4);
        assert(r.size() == 1 && r[0].lo == 1 && r[0].hi == 10);
    }

    // Test: non-overlapping intervals stay separate
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({5, 8});
        assert(t.size() == 2);
        auto r = t.query(2);
        assert(r.size() == 1 && r[0].lo == 1 && r[0].hi == 3);
        r = t.query(6);
        assert(r.size() == 1 && r[0].lo == 5 && r[0].hi == 8);
        r = t.query(4);
        assert(r.empty());
    }

    // Test: adjacent (touching) intervals remain separate
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({4, 6});
        assert(t.size() == 2);
        auto r = t.query(3);
        assert(r.size() == 1);
        r = t.query(4);
        assert(r.size() == 1);
    }

    // Test: erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({7, 10});
        assert(t.size() == 2);
        assert(t.erase(3, 4)); // erases [1,5]
        assert(t.size() == 1);
        assert(t.query(3).empty());
        assert(t.query(8).size() == 1);
        assert(!t.erase(100, 200)); // no overlap
        assert(t.erase(8, 9));
        assert(t.empty());
    }

    // Test: point interval query
    {
        IntervalTree t;
        t.insert({10, 20});
        t.insert({15, 25});
        assert(t.size() == 1); // merged to [10,25]
        auto r = t.query(10);
        assert(r.size() == 1 && r[0].lo == 10 && r[0].hi == 25);
        r = t.query(25);
        assert(r.size() == 1);
    }

    assert(true);
    return 0;
}
