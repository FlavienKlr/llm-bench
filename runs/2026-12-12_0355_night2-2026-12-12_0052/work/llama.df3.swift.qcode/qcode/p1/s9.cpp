#include <algorithm>
#include <cassert>
#include <vector>
#include <string>
#include <iostream>

struct Interval {
    int lo, hi;
};

class IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node *left = nullptr, *right = nullptr;
        Node(int l, int h) : lo(l), hi(h), maxHi(h) {}
    };

    Node *root_ = nullptr;
    std::vector<Interval> allIntervals_;

    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    void update(Node* n) {
        n->maxHi = n->hi;
        if (n->left)  n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }

    Node* insert(Node* n, Interval iv) {
        if (!n) return new Node(iv.lo, iv.hi);
        if (iv.lo <= n->lo) {
            n->left = insert(n->left, iv);
        } else {
            n->right = insert(n->right, iv);
        }
        update(n);
        return n;
    }

    Node* eraseNode(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        if (n->lo == lo && n->hi == hi) {
            if (!n->left)  { auto r = n->right; delete n; return r; }
            if (!n->right) { auto l = n->left;  delete n; return l; }
            // Find in-order successor (min of right subtree)
            Node* p = n->right;
            while (p->left) p = p->left;
            n->lo = p->lo; n->hi = p->hi;
            n->right = eraseNode(n->right, p->lo, p->hi);
        } else if (lo <= n->lo) {
            n->left = eraseNode(n->left, lo, hi);
        } else {
            n->right = eraseNode(n->right, lo, hi);
        }
        update(n);
        return n;
    }

    void collectOverlapping(Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (maxHi(n) < pt) return;
        if (n->left) collectOverlapping(n->left, pt, out);
        if (pt >= n->lo && pt <= n->hi)
            out.push_back({n->lo, n->hi});
        if (n->lo < pt)
            collectOverlapping(n->right, pt, out);
    }

    void free(Node* n) {
        if (!n) return;
        free(n->left); free(n->right); delete n;
    }

public:
    void insert(Interval iv) {
        root_ = insert(root_, iv);
        allIntervals_.push_back(iv);
    }

    void erase(Interval iv) {
        root_ = eraseNode(root_, iv.lo, iv.hi);
        for (auto it = allIntervals_.begin(); it != allIntervals_.end(); ++it)
            if (it->lo == iv.lo && it->hi == iv.hi) {
                allIntervals_.erase(it);
                break;
            }
    }

    std::vector<Interval> queryPoint(int pt) const {
        std::vector<Interval> result;
        collectOverlapping(root_, pt, result);
        return result;
    }

    bool empty() const { return !root_; }

    ~IntervalTree() { free(root_); }
};

int main() {
    // --- empty tree ---
    IntervalTree t;
    assert(t.empty());
    assert(t.queryPoint(5).empty());

    // --- basic overlaps ---
    t.insert({1, 6});
    t.insert({3, 9});
    t.insert({8, 12});
    t.insert({10, 15});
    t.insert({14, 20});

    // point 5 overlaps [1,6] and [3,9]
    {
        auto r = t.queryPoint(5);
        assert(r.size() == 2);
    }
    // point 8 overlaps [3,9],[8,12],[10,15]
    {
        auto r = t.queryPoint(8);
        assert(r.size() == 3);
    }
    // point 12 overlaps [8,12],[10,15]
    {
        auto r = t.queryPoint(12);
        assert(r.size() == 2);
    }
    // point 20 overlaps [14,20]
    {
        auto r = t.queryPoint(20);
        assert(r.size() == 1);
    }
    // point 0 — no overlap
    {
        auto r = t.queryPoint(0);
        assert(r.empty());
    }
    // point 25 — no overlap
    {
        auto r = t.queryPoint(25);
        assert(r.empty());
    }

    // --- touching endpoints ---
    {
        IntervalTree t2;
        t2.insert({1, 5});
        t2.insert({5, 10});
        // point 5 is endpoint of both intervals — inclusive overlap
        auto r = t2.queryPoint(5);
        assert(r.size() == 2);
        // point 1 is start of first
        assert(t2.queryPoint(1).size() == 1);
        // point 10 is end of second
        assert(t2.queryPoint(10).size() == 1);
    }

    // --- erase ---
    {
        IntervalTree t3;
        t3.insert({1, 10});
        t3.insert({5, 15});
        t3.insert({12, 20});
        assert(t3.queryPoint(12).size() == 2);

        t3.erase({5, 15});
        assert(t3.queryPoint(12).size() == 1); // only [12,20]
        assert(t3.queryPoint(6).size() == 1);  // only [1,10]

        t3.erase({1, 10});
        assert(t3.queryPoint(6).empty());

        t3.erase({12, 20});
        assert(t3.empty());
        assert(t3.queryPoint(15).empty());
    }

    // --- erase then re-insert ---
    {
        IntervalTree t4;
        t4.insert({2, 8});
        t4.erase({2, 8});
        assert(t4.empty());
        t4.insert({2, 8});
        assert(t4.queryPoint(5).size() == 1);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
