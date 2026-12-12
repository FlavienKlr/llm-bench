#include <algorithm>
#include <cassert>
#include <iostream>
#include <set>
#include <utility>
#include <vector>

// Interval tree over closed integer intervals [l, r], stored in a multiset
// ordered by (start, end). Query scans the prefix with start <= p.
class IntervalTree {
public:
    using Interval = std::pair<int, int>; // closed [l, r]

    bool insert(Interval in) {
        if (in.first > in.second) return false;
        s_.insert(in);
        return true;
    }

    // Erases one occurrence; returns true if found.
    bool erase(Interval in) {
        if (in.first > in.second) return false;
        auto it = s_.find(in);
        if (it == s_.end()) return false;
        s_.erase(it);
        return true;
    }

    // All intervals overlapping point p (l <= p <= r).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        for (auto it = s_.begin(); it != s_.end() && it->first <= p; ++it)
            if (it->second >= p) out.push_back(*it);
        return out;
    }

    bool empty() const { return s_.empty(); }
    std::size_t size() const { return s_.size(); }

private:
    std::multiset<Interval> s_;
};

static void check(std::vector<IntervalTree::Interval> got,
                 std::vector<IntervalTree::Interval> want) {
    std::sort(got.begin(), got.end());
    std::sort(want.begin(), want.end());
    assert(got == want);
}

int main() {
    IntervalTree t;

    // Empty tree: queries return nothing.
    assert(t.empty());
    check(t.query(0), {});
    check(t.query(-100), {});
    check(t.query(100), {});
    assert(t.query(5).empty());

    // Insert several intervals.
    assert(t.insert({1, 5}));
    assert(t.insert({2, 3}));
    assert(t.insert({6, 9}));
    assert(t.insert({10, 12}));
    assert(t.insert({0, 0}));   // degenerate point interval
    assert(!t.insert({7, 4}));  // invalid interval rejected
    assert(t.size() == 5);

    // Plain overlap: point inside [1,5].
    check(t.query(4), {{1, 5}, {2, 3}});

    // Touching endpoints: point equals left/right endpoint counts.
    check(t.query(1), {{0, 0}, {1, 5}});
    check(t.query(5), {{1, 5}});
    check(t.query(6), {{6, 9}});
    check(t.query(0), {{0, 0}});
    check(t.query(3), {{1, 5}, {2, 3}});

    // Point just outside: no overlap.
    check(t.query(-1), {});
    check(t.query(9) , {{6, 9}});
    check(t.query(13), {});
    check(t.query(9.5 > 9 ? 10 : 10), {{10, 12}});

    // Duplicates are supported (multiset semantics).
    assert(t.insert({1, 5}));
    check(t.query(5), {{1, 5}, {1, 5}});

    // Erase: remove intervals and re-query.
    assert(t.erase({1, 5}));           // removes one of the duplicates
    check(t.query(5), {{1, 5}});
    assert(t.erase({6, 9}));
    check(t.query(7), {});
    check(t.query(6), {});
    assert(!t.erase({6, 9}));          // already gone
    assert(!t.erase({42, 43}));        // never inserted
    assert(!t.erase({9, 2}));          // invalid interval

    // Erase everything, tree becomes empty again.
    assert(t.erase({0, 0}));
    assert(t.erase({2, 3}));
    assert(t.erase({10, 12}));
    check(t.query(5), {{1, 5}});
    assert(t.erase({1, 5}));
    assert(t.empty());
    check(t.query(0), {});
    check(t.query(1000), {});

    std::cout << "all tests passed\n";
    return 0;
}
