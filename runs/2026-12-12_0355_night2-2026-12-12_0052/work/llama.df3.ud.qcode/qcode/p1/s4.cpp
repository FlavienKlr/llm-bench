#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>
#include <memory>
#include <random>

// Interval represented by [lo, hi] (closed interval)
struct Interval {
    int lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv;
    int maxHi; // max hi in this subtree
    std::vector<Node> children;
    explicit Node(const Interval& i) : iv(i), maxHi(i.hi) {}
};

class IntervalTree {
    Node root_;
    bool empty_ = true;

    void insert(Node& node, const Interval& iv) {
        node.children.push_back(Node(iv));
        Node& child = node.children.back();
        node.maxHi = std::max(node.maxHi, child.maxHi);
        insert(child, iv);
    }

    // Collect all intervals in subtree that overlap point p
    void query(const Node& node, int p, std::vector<Interval>& out) const {
        if (node.maxHi < p) return; // no interval in subtree can contain p
        for (const auto& child : node.children) {
            if (child.iv.lo <= p && p <= child.iv.hi) {
                out.push_back(child.iv);
            }
            // Recurse even if child itself doesn't overlap (subtree might have overlaps)
            if (child.maxHi >= p) {
                query(child, p, out);
            }
        }
    }

    // Remove first occurrence of interval iv from the tree (pre-order search)
    bool erase(Node& node, const Interval& iv) {
        for (size_t i = 0; i < node.children.size(); ++i) {
            if (node.children[i].iv == iv) {
                node.children.erase(node.children.begin() + i);
                recalcMax(node);
                return true;
            }
            if (erase(node.children[i], iv)) {
                recalcMax(node);
                return true;
            }
        }
        return false;
    }

    void recalcMax(Node& node) {
        node.maxHi = node.iv.hi;
        for (const auto& child : node.children) {
            node.maxHi = std::max(node.maxHi, child.maxHi);
        }
    }

public:
    IntervalTree() : root_(Interval{-1000000, -1000000}) {}

    void insert(const Interval& iv) {
        empty_ = false;
        insert(root_, iv);
    }

    // Returns true if erased successfully
    bool erase(const Interval& iv) {
        if (empty_) return false;
        bool ok = erase(root_, iv);
        if (ok && root_.children.empty()) empty_ = true;
        return ok;
    }

    // Returns all intervals [lo,hi] such that lo <= p <= hi
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        if (!empty_) query(root_, p, out);
        return out;
    }

    bool contains(const Interval& iv) const {
        // Helper to check if interval exists
        for (const auto& r : query(iv.lo)) {
            if (r == iv) return true;
        }
        return false;
    }

    bool empty() const { return empty_; }
};

int main() {
    // === Test 1: Empty tree ===
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
        assert(!t.erase({1, 2}));
    }

    // === Test 2: Basic insert and point query ===
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 12});
        assert(!t.empty());

        // Point 4 overlaps [1,5] and [3,8]
        auto res = t.query(4);
        assert(res.size() == 2);

        // Point 10 overlaps [10,12]
        res = t.query(10);
        assert(res.size() == 1);

        // Point 0 overlaps nothing
        res = t.query(0);
        assert(res.empty());
    }

    // === Test 3: Touching endpoints (closed intervals) ===
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 7});

        // Point 3 overlaps both [1,3] and [3,5]
        auto res = t.query(3);
        assert(res.size() == 2);

        // Point 5 overlaps [3,5] and [5,7]
        res = t.query(5);
        assert(res.size() == 2);

        // Point 1 overlaps [1,3]
        res = t.query(1);
        assert(res.size() == 1);

        // Point 7 overlaps [5,7]
        res = t.query(7);
        assert(res.size() == 1);

        // Point 0 overlaps nothing
        res = t.query(0);
        assert(res.empty());

        // Point 8 overlaps nothing
        res = t.query(8);
        assert(res.empty());
    }

    // === Test 4: Erase ===
    {
        IntervalTree t;
        t.insert({2, 6});
        t.insert({4, 9});
        t.insert({7, 11});

        // Erase [4,9]
        assert(t.erase({4, 9}));
        assert(!t.erase({4, 9})); // already erased

        // Point 5 should only overlap [2,6] now
        auto res = t.query(5);
        assert(res.size() == 1);
        assert(res[0] == Interval{2, 6});

        // Point 8 should only overlap [7,11]
        res = t.query(8);
        assert(res.size() == 1);
        assert(res[0] == Interval{7, 11});

        // Erase remaining
        assert(t.erase({2, 6}));
        assert(t.erase({7, 11}));
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // === Test 5: Duplicate intervals ===
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({1, 10}); // duplicate

        auto res = t.query(5);
        assert(res.size() == 2);

        // Erase one duplicate
        assert(t.erase({1, 10}));
        res = t.query(5);
        assert(res.size() == 1);

        // Erase last one
        assert(t.erase({1, 10}));
        assert(t.empty());
    }

    // === Test 6: Zero-length intervals ===
    {
        IntervalTree t;
        t.insert({5, 5});
        t.insert({3, 3});

        auto res = t.query(5);
        assert(res.size() == 1);
        assert(res[0] == Interval{5, 5});

        res = t.query(3);
        assert(res.size() == 1);

        res = t.query(4);
        assert(res.empty());
    }

    // === Test 7: Stress test ===
    {
        IntervalTree t;
        std::mt19937 rng(42);
        std::uniform_int_distribution<int> dist(0, 100);

        std::vector<Interval> intervals;
        for (int i = 0; i < 50; ++i) {
            int a = dist(rng), b = dist(rng);
            if (a > b) std::swap(a, b);
            intervals.push_back({a, b});
            t.insert({a, b});
        }

        // Verify some queries against brute force
        for (int p = 0; p <= 100; ++p) {
            auto res = t.query(p);
            std::vector<Interval> brute;
            for (const auto& iv : intervals) {
                if (iv.lo <= p && p <= iv.hi) brute.push_back(iv);
            }
            assert(res.size() == brute.size());
        }

        // Erase all and verify empty
        for (const auto& iv : intervals) {
            assert(t.erase(iv));
        }
        assert(t.empty());
        assert(t.query(50).empty());
    }

    std::cout << "All tests passed!\n";
    return 0;
}
