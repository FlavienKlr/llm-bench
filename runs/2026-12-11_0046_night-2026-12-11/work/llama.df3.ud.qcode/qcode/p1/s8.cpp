#include <algorithm>
#include <cassert>
#include <vector>
#include <string>
#include <iostream>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        return lo < o.lo || (lo == o.lo && hi < o.hi);
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        int left, right; // indices into nodes, -1 for null
    };

    std::vector<Node> pool_;
    int root_;

    int allocate(const Interval& iv) {
        pool_.push_back({iv, iv.hi, -1, -1});
        return static_cast<int>(pool_.size()) - 1;
    }

    int insertImpl(int node, const Interval& iv) {
        if (node == -1) return allocate(iv);
        if (iv.lo <= pool_[node].iv.lo) {
            int r = insertImpl(pool_[node].left, iv);
            pool_[node].left = r;
        } else {
            int r = insertImpl(pool_[node].right, iv);
            pool_[node].right = r;
        }
        pool_[node].maxHi = std::max(pool_[node].maxHi, iv.hi);
        return node;
    }

    int findMin(int node) const {
        while (pool_[node].left != -1) node = pool_[node].left;
        return node;
    }

    int eraseImpl(int node, const Interval& iv) {
        if (node == -1) return -1;
        if (iv == pool_[node].iv) {
            if (pool_[node].left == -1) return pool_[node].right;
            if (pool_[node].right == -1) return pool_[node].left;
            int succ = findMin(pool_[node].right);
            pool_[node].iv = pool_[succ].iv;
            pool_[node].right = eraseImpl(pool_[node].right, pool_[succ].iv);
        } else if (iv.lo <= pool_[node].iv.lo) {
            pool_[node].left = eraseImpl(pool_[node].left, iv);
        } else {
            pool_[node].right = eraseImpl(pool_[node].right, iv);
        }
        if (node == -1) return -1;
        // recompute maxHi
        int mh = pool_[node].iv.hi;
        if (pool_[node].left != -1)
            mh = std::max(mh, pool_[pool_[node].left].maxHi);
        if (pool_[node].right != -1)
            mh = std::max(mh, pool_[pool_[node].right].maxHi);
        pool_[node].maxHi = mh;
        return node;
    }

    void queryImpl(int node, int pt, std::vector<Interval>& out) const {
        if (node == -1) return;
        if (pool_[node].maxHi < pt) return;
        if (pt >= pool_[node].iv.lo && pt <= pool_[node].iv.hi)
            out.push_back(pool_[node].iv);
        if (pool_[node].left != -1 && pool_[pool_[node].left].iv.lo <= pt)
            queryImpl(pool_[node].left, pt, out);
        queryImpl(pool_[node].right, pt, out);
    }

    bool containsImpl(int node, const Interval& iv) const {
        if (node == -1) return false;
        if (pool_[node].iv == iv) return true;
        if (iv.lo <= pool_[node].iv.lo)
            return containsImpl(pool_[node].left, iv);
        return containsImpl(pool_[node].right, iv);
    }

public:
    IntervalTree() : root_(-1) { pool_.reserve(64); }

    void insert(Interval iv) {
        root_ = insertImpl(root_, iv);
    }

    bool erase(const Interval& iv) {
        if (!contains(root_, iv)) return false;
        root_ = eraseImpl(root_, iv);
        return true;
    }

    bool contains(int node, const Interval& iv) const {
        return containsImpl(node, iv);
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        queryImpl(root_, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root_ == -1; }
};

int main() {
    // Test 1: Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
        assert(!t.erase({1, 3}));
    }

    // Test 2: Basic insert and query overlaps
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});
        assert(!t.empty());

        auto r = t.query(4);
        // [1,5] and [3,8] overlap point 4
        assert(r.size() == 2);
        assert(r[0] == (Interval{1, 5}));
        assert(r[1] == (Interval{3, 8}));
    }

    // Test 3: Touching endpoints (closed intervals)
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});
        t.insert({10, 20});

        // Point 5 overlaps [1,5] and [5,10]
        auto r = t.query(5);
        assert(r.size() == 2);
        assert(r[0] == (Interval{1, 5}));
        assert(r[1] == (Interval{5, 10}));

        // Point 10 overlaps [5,10] and [10,20]
        r = t.query(10);
        assert(r.size() == 2);
        assert(r[0] == (Interval{5, 10}));
        assert(r[1] == (Interval{10, 20}));
    }

    // Test 4: Point outside all intervals
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({10, 15});

        auto r = t.query(7);
        assert(r.empty());

        r = t.query(0);
        assert(r.empty());

        r = t.query(100);
        assert(r.empty());
    }

    // Test 5: Erase operations
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});

        // Erase existing interval
        assert(t.erase({3, 8}));
        auto r = t.query(4);
        // Only [1,5] overlaps point 4 now
        assert(r.size() == 1);
        assert(r[0] == (Interval{1, 5}));

        // Erase non-existing interval
        assert(!t.erase({4, 7}));

        // Erase remaining
        assert(t.erase({1, 5}));
        assert(t.erase({6, 10}));
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Test 6: Multiple intervals containing same point
    {
        IntervalTree t;
        t.insert({1, 100});
        t.insert({2, 50});
        t.insert({3, 40});
        t.insert({4, 30});

        auto r = t.query(25);
        // All 4 intervals contain 25
        assert(r.size() == 4);
    }

    // Test 7: Single-element intervals
    {
        IntervalTree t;
        t.insert({5, 5});
        t.insert({5, 5}); // duplicate
        t.insert({10, 10});

        auto r = t.query(5);
        assert(r.size() == 2);

        auto r2 = t.query(10);
        assert(r2.size() == 1);
        assert(r2[0] == (Interval{10, 10}));
    }

    // Test 8: Erase from various positions and re-query
    {
        IntervalTree t;
        for (int i = 0; i < 10; ++i) t.insert({i * 2, i * 2 + 5});

        // Point 10 overlaps [8,13] and [10,15] and [6,11]
        auto r = t.query(10);
        assert(r.size() >= 2);

        // Erase one overlapping interval
        assert(t.erase({8, 13}));
        r = t.query(10);
        assert(r.size() >= 1);

        // Erase all
        for (int i = 0; i < 10; ++i) assert(t.erase({i * 2, i * 2 + 5}));
        assert(t.empty());
    }

    // Test 9: Insert after erase
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({5, 15});
        t.erase({5, 15});
        t.insert({6, 12});

        auto r = t.query(7);
        assert(r.size() == 2); // [1,10] and [6,12]
        assert(r[0] == (Interval{1, 10}));
        assert(r[1] == (Interval{6, 12}));
    }

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
