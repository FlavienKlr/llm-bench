#include <algorithm>
#include <cassert>
#include <set>
#include <utility>
#include <vector>

class IntervalTree {
public:
    struct Interval {
        int lo, hi;
        int id;
        bool operator<(const Interval& o) const {
            if (lo != o.lo) return lo < o.lo;
            if (hi != o.hi) return hi < o.hi;
            return id < o.id;
        }
        bool operator==(const Interval& o) const {
            return lo == o.lo && hi == o.hi && id == o.id;
        }
    };

private:
    struct CmpByHi {
        bool operator()(const Interval& a, const Interval& b) const {
            if (a.hi != b.hi) return a.hi < b.hi;
            if (a.lo != b.lo) return a.lo < b.lo;
            return a.id < b.id;
        }
    };

    std::set<Interval, CmpByHi> by_hi_;
    std::set<int> active_; // set of active hi values

public:
    bool insert(const Interval& ivt) {
        auto [it, inserted] = by_hi_.insert(ivt);
        if (!inserted) return false;
        auto lb = active_.lower_bound(ivt.hi);
        active_.insert(lb, ivt.lo);
        return true;
    }

    bool erase(const Interval& ivt) {
        auto it = by_hi_.find(ivt);
        if (it == by_hi_.end()) return false;
        int lo = it->lo, hi = it->hi;
        by_hi_.erase(it);
        auto lb = active_.lower_bound(hi);
        auto found = active_.find(hi);
        if (found != active_.end()) {
            active_.erase(found);
        }
        if (!active_.empty()) {
            auto first = active_.lower_bound(lo);
            if (first == active_.end() || *first > hi) {
                active_.clear();
            } else {
                active_.erase(active_.begin(), first);
            }
        }
        return true;
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> res;
        auto it_hi = by_hi_.upper_bound(Interval{point, point + 1, 0});
        for (auto hait = by_hi_.begin(); hait != it_hi; ++hait) {
            auto it_lo = active_.upper_bound(point);
            if (it_lo == active_.end() || *it_lo > hait->hi) break;
            int lo_val = *it_lo;
            for (auto fit = by_hi_.lower_bound(Interval{lo_val, hait->hi, 0});; ++fit) {
                if (fit == by_hi_.end() || fit->hi != hait->hi) break;
                if (fit->lo <= point) res.push_back(*fit);
            }
        }
        std::sort(res.begin(), res.end(), [](const Interval& a, const Interval& b) {
            return a.id < b.id;
        });
        return res;
    }

    bool empty() const { return by_hi_.empty(); }
    size_t size() const { return by_hi_.size(); }
};

int main() {
    using I = IntervalTree::Interval;

    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());
    assert(t.size() == 0);
    assert(!t.erase(I{1, 5, 99}));

    // Basic insert and query
    t.insert(I{1, 10, 1});
    t.insert(I{3, 7, 2});
    t.insert(I{12, 20, 3});
    assert(t.size() == 3);
    assert(!t.empty());

    // Point inside [1,10] only
    auto r = t.query(2);
    assert(r.size() == 1 && r[0].id == 1);

    // Point inside [1,10] and [3,7]
    r = t.query(5);
    assert(r.size() == 2);
    assert((r[0].id == 1 && r[1].id == 2) || (r[0].id == 2 && r[1].id == 1));

    // Touching endpoints (closed intervals: p=7 is in [3,7] and [1,10])
    r = t.query(7);
    assert(r.size() == 2);

    // Point beyond all intervals
    r = t.query(25);
    assert(r.empty());

    // Duplicate insert
    assert(!t.insert(I{1, 10, 1}));
    assert(t.size() == 3);

    // Erase existing
    assert(t.erase(I{3, 7, 2}));
    assert(t.size() == 2);
    r = t.query(5);
    assert(r.size() == 1 && r[0].id == 1);
    assert(!t.empty());

    // Erase non-existing
    assert(!t.erase(I{3, 7, 2}));

    // Touching endpoints between intervals
    IntervalTree t2;
    t2.insert(I{1, 5, 10});
    t2.insert(I{5, 10, 20});
    r = t2.query(5);
    assert(r.size() == 2);
    r = t2.query(4);
    assert(r.size() == 1 && r[0].id == 10);
    r = t2.query(6);
    assert(r.size() == 1 && r[0].id == 20);

    // Erase from t2 and verify
    assert(t2.erase(I{1, 5, 10}));
    assert(t2.size() == 1);
    r = t2.query(5);
    assert(r.size() == 1 && r[0].id == 20);

    // Erase all, verify empty
    assert(t2.erase(I{5, 10, 20}));
    assert(t2.empty());
    assert(t2.query(5).empty());

    // Multiple intervals all overlapping a point
    IntervalTree t3;
    t3.insert(I{0, 100, 1});
    t3.insert(I{1, 99, 2});
    t3.insert(I{2, 98, 3});
    t3.insert(I{50, 51, 4});
    r = t3.query(50);
    assert(r.size() == 4);

    // Zero-length interval
    IntervalTree t4;
    t4.insert(I{5, 5, 1});
    r = t4.query(5);
    assert(r.size() == 1 && r[0].id == 1);
    r = t4.query(4);
    assert(r.empty());
    r = t4.query(6);
    assert(r.empty());

    return 0;
}
