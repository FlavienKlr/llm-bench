// Interval tree (C++17): insert, erase, and query for all stored intervals
// overlapping a point (closed intervals; touching endpoints count).
// Each node stores [lo,hi], its center c = lo + (hi-lo)/2, and subtree
// aggregates minLo/maxHi. Invariant: left-subtree intervals all have lo<=c
// (they may extend past c); right-subtree intervals all have lo>c.
// Query p: prune a subtree when maxHi<p or minLo>p; always descend left,
// descend right only when p>c.
#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval { long long lo, hi; };
inline bool operator==(const Interval& a, const Interval& b) { return a.lo == b.lo && a.hi == b.hi; }
inline bool operator<(const Interval& a, const Interval& b) { return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi; }

class IntervalTree {
    struct Node {
        Interval iv;
        long long minLo, maxHi;
        Node *left, *right;
        explicit Node(const Interval& v) : iv(v), minLo(v.lo), maxHi(v.hi), left(nullptr), right(nullptr) {}
    };
    Node* root_ = nullptr;
    static long long centerOf(const Interval& v) { return v.lo + (v.hi - v.lo) / 2; }

    void pull(Node* n) {
        n->minLo = n->iv.lo; n->maxHi = n->iv.hi;
        if (n->left)  { n->minLo = std::min(n->minLo, n->left->minLo);  n->maxHi = std::max(n->maxHi, n->left->maxHi); }
        if (n->right) { n->minLo = std::min(n->minLo, n->right->minLo); n->maxHi = std::max(n->maxHi, n->right->maxHi); }
    }
    void collect(const Node* n, long long p, std::vector<Interval>& out) const {
        if (!n || n->maxHi < p || n->minLo > p) return; // nothing in this subtree covers p
        collect(n->left, p, out);                       // left subtree may extend past center
        if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
        if (p > centerOf(n->iv)) collect(n->right, p, out); // only right holds intervals with lo>c
    }
    static void gather(Node* n, std::vector<Interval>& out) {
        if (!n) return;
        gather(n->left, out); gather(n->right, out); out.push_back(n->iv);
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left); destroy(n->right); delete n;
    }
    bool eraseRec(Node*& node, const Interval& iv) {
        if (!node) return false;
        bool removed;
        if (node->iv == iv) {
            if (node->left && node->right) {
                Node* d = node;                  // promote the left child and
                std::vector<Interval> rs;        // re-insert the right subtree,
                gather(d->right, rs);            // keeping every node's invariants.
                node = d->left;
                d->left = d->right = nullptr;
                delete d;
                for (const Interval& v : rs) insert(v);
            } else {
                Node* d = node;
                node = node->left ? node->left : node->right;
                delete d;
            }
            removed = true;
        } else {
            removed = eraseRec(node->left, iv);
            if (!removed) removed = eraseRec(node->right, iv);
        }
        if (node) pull(node);
        return removed;
    }
public:
    ~IntervalTree() { destroy(root_); }
    bool empty() const { return root_ == nullptr; }
    void insert(const Interval& iv) {
        if (!root_) { root_ = new Node(iv); return; }
        Node* cur = root_;
        while (true) {
            cur->minLo = std::min(cur->minLo, iv.lo);
            cur->maxHi = std::max(cur->maxHi, iv.hi);
            Node*& slot = (iv.lo <= centerOf(cur->iv)) ? cur->left : cur->right;
            if (!slot) { slot = new Node(iv); return; }
            cur = slot;
        }
    }
    // Removes one copy of iv if present; returns true on success.
    bool erase(const Interval& iv) { return eraseRec(root_, iv); }
    // All stored intervals [lo,hi] with lo <= p <= hi (touching endpoints count).
    std::vector<Interval> query(long long p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }
};

static std::vector<Interval> bruteForce(const std::vector<Interval>& src, long long p) {
    std::vector<Interval> want;
    for (const Interval& v : src) if (v.lo <= p && p <= v.hi) want.push_back(v);
    std::sort(want.begin(), want.end());
    return want;
}

int main() {
    {   // Empty tree.
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(t.query(1000).empty());
        assert(!t.erase({7, 9}));
        assert(t.empty());
    }
    {   // Single interval; touching endpoints count as overlap.
        IntervalTree t;
        t.insert({5, 8});
        assert(t.query(4).empty());
        assert(t.query(5).size() == 1);
        assert(t.query(8).size() == 1);
        assert(t.query(9).empty());
        assert(t.erase({5, 8}));
        assert(!t.erase({5, 8}));
        assert(t.query(6).empty());
        assert(t.empty());
    }
    {   // Intervals touching at an endpoint both overlap the shared point.
        IntervalTree t;
        t.insert({1, 3}); t.insert({3, 5}); t.insert({5, 7});
        assert(t.query(3).size() == 2);
        assert(t.query(5).size() == 2);
        assert(t.query(4).size() == 1);
        assert(t.erase({3, 5}));
        assert(t.query(3).size() == 1);
        assert(t.query(5).size() == 1);
    }
    {   // Overlaps, gaps, point interval, duplicates, interior/root erases.
        IntervalTree t;
        t.insert({1, 3}); t.insert({5, 8}); t.insert({6, 10}); t.insert({12, 15});
        t.insert({6, 6}); t.insert({4, 6}); t.insert({4, 6});
        assert(t.query(6).size() == 5);
        auto got = t.query(7);
        std::sort(got.begin(), got.end());
        assert(got.size() == 2 && got[0] == Interval{5, 8} && got[1] == Interval{6, 10});
        assert(t.query(4).size() == 2);
        assert(t.query(3).size() == 1);
        assert(t.query(11).empty());
        assert(t.erase({6, 6}));   assert(t.query(6).size() == 4);
        assert(t.erase({4, 6}));   assert(t.query(4).size() == 1);
        assert(t.erase({12, 15})); assert(t.query(15).empty());
        assert(!t.erase({99, 99}));
        assert(t.erase({1, 3})); assert(t.erase({5, 8})); assert(t.erase({6, 10}));
        assert(!t.empty());
        assert(t.erase({4, 6}));
        assert(t.empty());
        assert(t.query(5).empty());
    }
    {   // Cross-check against brute force while erasing intervals one by one.
        std::vector<Interval> data = {
            {0, 100}, {1, 2}, {50, 60}, {49, 51}, {100, 100},
            {99, 101}, {2, 3}, {60, 70}, {-5, 5}, {7, 7}, {30, 30}
        };
        IntervalTree t;
        for (const Interval& v : data) t.insert(v);
        auto check = [&]() {
            for (long long p = -10; p <= 110; ++p) {
                auto g = t.query(p);
                std::sort(g.begin(), g.end());
                assert(g == bruteForce(data, p));
            }
        };
        check();
        for (const Interval& v : data) {
            assert(t.erase(v));
            data.erase(std::find(data.begin(), data.end(), v));
            check();
        }
        assert(t.empty());
        assert(t.query(50).empty());
    }
    std::cout << "All tests passed.\n";
    return 0;
}
