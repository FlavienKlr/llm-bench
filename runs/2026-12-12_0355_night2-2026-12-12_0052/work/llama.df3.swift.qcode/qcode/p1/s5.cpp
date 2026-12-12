#include <algorithm>
#include <cassert>
#include <iostream>
#include <set>
#include <utility>
#include <vector>

class IntervalTree {
    // Sorted by start; among same start, sorted by end
    std::set<std::pair<int,int>> iv;

    // All intervals [s,e] with e >= p
    std::set<std::pair<int,int>> byEnd() const {
        struct Cmp {
            bool operator()(const std::pair<int,int>& a,
                            const std::pair<int,int>& b) const {
                return a.second != b.second ? a.second < b.second
                                           : a.first < b.first;
            }
        };
        return {iv.begin(), iv.end(), Cmp{}};
    }

public:
    void insert(int s, int e) { iv.emplace(s, e); }

    bool erase(int s, int e) { return iv.erase({s, e}) > 0; }

    std::vector<std::pair<int,int>> query(int p) const {
        std::vector<std::pair<int,int>> res;
        // Intervals with start > p cannot overlap
        for (auto it = iv.upper_bound({p, INT32_MAX}); it != iv.begin(); ) {
            --it;
            if (it->second < p) break;
            res.push_back(*it);
        }
        // Intervals with start <= p: scan from first with end >= p
        auto be = byEnd();
        for (auto& [s, e] : be) {
            if (e < p) continue;
            if (s > p) break;
            res.push_back({s, e});
        }
        std::sort(res.begin(), res.end());
        res.erase(std::unique(res.begin(), res.end()), res.end());
        return res;
    }

    bool empty() const { return iv.empty(); }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());

    // Basic overlaps
    t.insert(1, 10);
    t.insert(3, 6);
    t.insert(8, 15);
    t.insert(20, 30);

    auto r = t.query(5);
    assert(r.size() == 3);
    assert((r[0] == std::make_pair(1, 10)));
    assert((r[1] == std::make_pair(3, 6)));
    assert((r[2] == std::make_pair(8, 15)));

    // Query at boundary of first interval
    r = t.query(1);
    assert(r.size() == 2); // [1,10] and [3,6]

    // Query past all except last
    r = t.query(25);
    assert(r.size() == 1);
    assert(r[0] == std::make_pair(20, 30));

    // Touching endpoints: [a,b] and [b,c] overlap at b
    IntervalTree t2;
    t2.insert(1, 5);
    t2.insert(5, 10);
    r = t2.query(5);
    assert(r.size() == 2);

    // Touching endpoints: [a,b] and [c,d] do NOT overlap when c > b
    IntervalTree t3;
    t3.insert(1, 4);
    t3.insert(6, 9);
    assert(t3.query(5).empty());

    // Erase
    assert(t3.erase(1, 4));
    assert(!t3.erase(1, 4)); // double erase fails
    assert(t3.query(2).empty());

    // Single-element interval
    IntervalTree t4;
    t4.insert(7, 7);
    r = t4.query(7);
    assert(r.size() == 1);
    assert(t4.query(6).empty());
    assert(t4.query(8).empty());

    // Duplicate intervals
    IntervalTree t5;
    t5.insert(3, 8);
    t5.insert(3, 8);
    r = t5.query(5);
    assert(r.size() == 1); // deduplicated in output

    std::cout << "All tests passed.\n";
}
