#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

struct Interval {
    int lo, hi;
    Interval() : lo(0), hi(0) {}
    Interval(int l, int h) : lo(l), hi(h) {}
};

struct Node {
    int maxEnd;
    Interval iv;
    Node* left;
    Node* right;
    Node(const Interval& i)
        : maxEnd(i.hi), iv(i), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root_;

    int maxEnd(Node* n) { return n ? n->maxEnd : -2000000000; }
    int maxEndVal(Node* n) { return n ? n->maxEnd : 0; }

    void inorder(Node* n, std::vector<Interval>& out) const {
        if (!n) return;
        inorder(n->left, out);
        out.push_back(n->iv);
        inorder(n->right, out);
    }

    Node* rebuild(const std::vector<Interval>& ivs) {
        if (ivs.empty()) return nullptr;
        std::sort(ivs.begin(), ivs.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        return buildBalanced(ivs, 0, (int)ivs.size() - 1);
    }

    Node* buildBalanced(const std::vector<Interval>& ivs, int l, int r) {
        if (l > r) return nullptr;
        int mid = l + (r - l) / 2;
        Node* n = new Node(ivs[mid]);
        n->left = buildBalanced(ivs, l, mid - 1);
        n->right = buildBalanced(ivs, mid + 1, r);
        pullUp(n);
        return n;
    }

    void pullUp(Node* n) {
        if (!n) return;
        n->maxEnd = std::max(n->iv.hi,
            std::max(maxEndVal(n->left), maxEndVal(n->right)));
    }

    Node* insertNode(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv.lo <= n->iv.lo) {
            n->left = insertNode(n->left, iv);
        } else {
            n->right = insertNode(n->right, iv);
        }
        pullUp(n);
        return n;
    }

    Node* minNode(Node* n) {
        while (n && n->left) n = n->left;
        return n;
    }

    Node* eraseNode(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (iv.lo == n->iv.lo && iv.hi == n->iv.hi) {
            if (!n->left && !n->right) { delete n; return nullptr; }
            if (!n->left) { auto r = n->right; delete n; return r; }
            if (!n->right) { auto l = n->left; delete n; return l; }
            Node* succ = minNode(n->right);
            n->iv = succ->iv;
            n->right = eraseNode(n->right, succ->iv);
            pullUp(n);
            return n;
        }
        if (iv.lo <= n->iv.lo) {
            n->left = eraseNode(n->left, iv);
        } else {
            n->right = eraseNode(n->right, iv);
        }
        pullUp(n);
        return n;
    }

    void queryNode(Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (n->maxEnd < pt) return;
        queryNode(n->left, pt, out);
        if (n->iv.lo <= pt && pt <= n->iv.hi)
            out.push_back(n->iv);
        if (n->iv.lo <= pt)
            queryNode(n->right, pt, out);
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    // Collect all intervals in the tree
    void collectAll(Node* n, std::vector<Interval>& out) const {
        if (!n) return;
        collectAll(n->left, out);
        out.push_back(n->iv);
        collectAll(n->right, out);
    }

public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insertNode(root_, iv); }

    void erase(const Interval& iv) { root_ = eraseNode(root_, iv); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        queryNode(root_, pt, out);
        return out;
    }

    // Return all intervals (for debugging)
    std::vector<Interval> all() const {
        std::vector<Interval> out;
        inorder(root_, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }

    int size() const { return (int)all().size(); }
};

// Helper: check if a sorted vector contains a specific interval
bool contains(const std::vector<Interval>& v, const Interval& iv) {
    for (auto& x : v) if (x.lo == iv.lo && x.hi == iv.hi) return true;
    return false;
}

// Helper: sort by lo for deterministic comparison
std::vector<Interval> sorted(std::vector<Interval> v) {
    std::sort(v.begin(), v.end(), [](const Interval& a, const Interval& b) {
        return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
    });
    return v;
}

int main() {
    // === Test: empty tree ===
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        auto res = t.query(5);
        assert(res.empty());
    }

    // === Test: single interval overlaps ===
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        assert(!t.empty());
        assert(t.size() == 1);

        // pt inside
        assert(contains(t.query(3), {1, 5}));
        // pt on left endpoint
        assert(contains(t.query(1), {1, 5}));
        // pt on right endpoint
        assert(contains(t.query(5), {1, 5}));
        // pt outside
        assert(t.query(0).empty());
        assert(t.query(6).empty());
    }

    // === Test: touching endpoints (closed intervals) ===
    {
        IntervalTree t;
        t.insert(Interval(1, 3));
        t.insert(Interval(3, 6));
        t.insert(Interval(6, 9));

        // pt=3 overlaps both [1,3] and [3,6]
        auto r3 = t.query(3);
        assert(r3.size() == 2);
        assert(contains(r3, {1, 3}));
        assert(contains(r3, {3, 6}));

        // pt=6 overlaps [3,6] and [6,9]
        auto r6 = t.query(6);
        assert(r6.size() == 2);
        assert(contains(r6, {3, 6}));
        assert(contains(r6, {6, 9}));

        // pt=0 overlaps nothing
        assert(t.query(0).empty());
        // pt=10 overlaps nothing
        assert(t.query(10).empty());
        // pt=2 overlaps only [1,3]
        auto r2 = t.query(2);
        assert(r2.size() == 1);
        assert(contains(r2, {1, 3}));
    }

    // === Test: multiple overlaps ===
    {
        IntervalTree t;
        t.insert(Interval(1, 10));
        t.insert(Interval(5, 15));
        t.insert(Interval(8, 20));
        t.insert(Interval(12, 25));

        // pt=9 overlaps [1,10],[5,15],[8,20]
        auto r9 = t.query(9);
        assert(r9.size() == 3);
        assert(contains(r9, {1, 10}));
        assert(contains(r9, {5, 15}));
        assert(contains(r9, {8, 20}));

        // pt=13 overlaps [5,15],[8,20],[12,25]
        auto r13 = t.query(13);
        assert(r13.size() == 3);
        assert(contains(r13, {5, 15}));
        assert(contains(r13, {8, 20}));
        assert(contains(r13, {12, 25}));

        // pt=10 overlaps [1,10],[5,15],[8,20]
        auto r10 = t.query(10);
        assert(r10.size() == 3);
        assert(contains(r10, {1, 10}));
        assert(contains(r10, {5, 15}));
        assert(contains(r10, {8, 20}));
    }

    // === Test: erase ===
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        t.insert(Interval(3, 8));
        t.insert(Interval(7, 12));
        t.insert(Interval(10, 15));

        assert(t.size() == 4);

        // Erase [3,8]
        t.erase(Interval(3, 8));
        assert(t.size() == 3);
        assert(!contains(t.query(4), {3, 8}));
        // pt=4 should still find [1,5]
        auto r4 = t.query(4);
        assert(contains(r4, {1, 5}));

        // Erase [1,5]
        t.erase(Interval(1, 5));
        assert(t.size() == 2);
        assert(t.query(1).empty());

        // Erase [10,15]
        t.erase(Interval(10, 15));
        assert(t.size() == 1);
        auto r12 = t.query(12);
        assert(r12.size() == 1);
        assert(contains(r12, {7, 12}));

        // Erase last one
        t.erase(Interval(7, 12));
        assert(t.empty());
        assert(t.query(12).empty());
    }

    // === Test: erase nonexistent interval (no-op) ===
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        t.erase(Interval(2, 3));  // doesn't exist
        assert(t.size() == 1);
        assert(contains(t.query(3), {1, 5}));
    }

    // === Test: many insertions and queries ===
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i) {
            t.insert(Interval(i * 2, i * 2 + 5));
        }
        assert(t.size() == 50);

        // pt=10 should overlap [8,13] and [10,15] (i=4 -> [8,13], i=5 -> [10,15])
        auto r10 = t.query(10);
        // [8,13] (i=4), [10,15] (i=5) overlap 10. Also [6,11] (i=3) overlaps 10.
        assert(contains(r10, {8, 13}));
        assert(contains(r10, {10, 15}));
        assert(contains(r10, {6, 11}));
        // pt=0 should overlap [0,5] (i=0)
        auto r0 = t.query(0);
        assert(contains(r0, {0, 5}));
        assert(r0.size() == 1);

        // pt=105 overlaps nothing (max hi is 49*2+5=103)
        assert(t.query(105).empty());
    }

    // === Test: point interval (lo==hi) ===
    {
        IntervalTree t;
        t.insert(Interval(5, 5));
        t.insert(Interval(3, 7));
        auto r5 = t.query(5);
        assert(r5.size() == 2);
        assert(contains(r5, {5, 5}));
        assert(contains(r5, {3, 7}));
    }

    std::cout << "All tests passed.\n";
    return 0;
}
