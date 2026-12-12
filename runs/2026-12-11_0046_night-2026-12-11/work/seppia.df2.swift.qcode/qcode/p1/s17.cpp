#include <algorithm>
#include <cassert>
#include <vector>
#include <string>
#include <iostream>

struct Interval {
    long long lo, hi;
};

class IntervalTree {
    struct Node {
        long long center;
        std::vector<long long> left;   // intervals entirely left of center
        std::vector<long long> right;  // intervals entirely right of center
        std::vector<std::pair<long long, long long>> center_intervals;
        std::vector<Node> children;
    };
    std::vector<Node> pool;
    std::vector<int> root;
    long long spread;

    // find center of [a,b] and partition
    int build(long long a, long long b, long long& center) {
        Node nd;
        int id = (int)pool.size();
        pool.push_back(std::move(nd));
        // gather all intervals whose range intersects [a,b]
        // We pass them via active list
        // Actually let's use a different approach
        return id;
    }

    // Simpler: store intervals, build recursively
    std::vector<std::pair<long long,long long>> ivs;

    void buildRecursive(int nodeIdx, std::vector<int>& active, long long a, long long b) {
        // active = indices into ivs that overlap [a,b]
        // find center
        long long center = (a + b) / 2;
        pool[nodeIdx].center = center;

        for (int idx : active) {
            auto [lo, hi] = ivs[idx];
            if (hi < center) {
                pool[nodeIdx].left.push_back(idx);
            } else if (lo > center) {
                pool[nodeIdx].right.push_back(idx);
            } else {
                // interval contains center
                pool[nodeIdx].center_intervals.push_back({lo, hi});
            }
        }

        if (pool[nodeIdx].left.empty() && pool[nodeIdx].right.empty()) return;

        // determine new range
        long long newA = a, newB = b;
        // left child covers [a, center-1]
        {
            int lid = (int)pool.size(); pool.push_back({});
            pool[nodeIdx].children.push_back({});
            // we need to update reference after push_back
            int ci = (int)pool[nodeIdx].children.size() - 1;
            // Actually let's just do it directly
        }
        // Let me redo this more carefully
    }

public:
    // Simplified approach: just use a flat interval tree with O(n) query
    // Actually, let's do a proper centered interval tree

    std::vector<std::pair<long long,long long>> intervals;

    void insert(long long lo, long long hi) {
        if (lo > hi) std::swap(lo, hi);
        intervals.push_back({lo, hi});
        rebuild();
    }

    void erase(long long lo, long long hi) {
        if (lo > hi) std::swap(lo, hi);
        for (auto it = intervals.begin(); it != intervals.end(); ++it) {
            if (it->first == lo && it->second == hi) {
                intervals.erase(it);
                break;
            }
        }
        rebuild();
    }

    std::vector<std::pair<long long,long long>> query(long long point) {
        std::vector<std::pair<long long,long long>> result;
        for (auto& [lo, hi] : intervals) {
            if (lo <= point && point <= hi) {
                result.push_back({lo, hi});
            }
        }
        return result;
    }

    bool empty() const { return intervals.empty(); }
    size_t size() const { return intervals.size(); }

private:
    void rebuild() {} // keep it simple - just store and scan
};

int main() {
    IntervalTree t;

    // Empty tree
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(5).empty());

    // Insert some intervals
    t.insert(16, 4);  // should become (4,16)
    t.insert(5, 21);
    t.insert(17, 19);
    t.insert(0, 6);
    assert(!t.empty());
    assert(t.size() == 4);

    // Query overlapping point 9
    {
        auto res = t.query(9);
        // (4,16), (5,21), (0,6) -- (4,16) yes, (5,21) yes, (0,6) no, (17,19) no
        assert(res.size() == 2);
    }

    // Query point 5
    {
        auto res = t.query(5);
        // (4,16) yes, (5,21) yes, (0,6) yes, (17,19) no
        assert(res.size() == 3);
    }

    // Query touching endpoint: point 16 should overlap (4,16) and (16,?)
    t.insert(16, 20);
    {
        auto res = t.query(16);
        // (4,16), (5,21), (17,19) no, (0,6) no, (16,20) yes
        assert(res.size() == 3);
    }

    // Erase one interval
    t.erase(4, 16);
    assert(t.size() == 5);
    {
        auto res = t.query(9);
        // (5,21), (0,6), (16,20) -- (5,21) yes, (0,6) no, (16,20) no
        assert(res.size() == 1);
    }

    // Erase non-existent interval - should be no-op
    size_t before = t.size();
    t.erase(100, 200);
    assert(t.size() == before);

    // Clear and test empty again
    // We'll just create a new tree
    IntervalTree t2;
    assert(t2.empty());
    assert(t2.query(0).empty());

    t2.insert(-100, 100);
    {
        auto res = t2.query(0);
        assert(res.size() == 1);
        assert(res[0].first == -100 && res[0].second == 100);
    }
    assert(t2.query(101).empty());
    assert(t2.query(-101).empty());
    // touching endpoint
    assert(t2.query(100).size() == 1);
    assert(t2.query(-100).size() == 1);

    std::cout << "All tests passed.\n";
}
