#include <cassert>
#include <algorithm>
#include <cstddef>
#include <vector>

struct Interval {
    int low, high;
};

inline bool operator<(const Interval& a, const Interval& b) {
    return a.low < b.low || (a.low == b.low && a.high < b.high);
}
inline bool operator==(const Interval& a, const Interval& b) {
    return a.low == b.low && a.high == b.high;
}

// helper for compact asserts: element i of v is the interval [lo, hi]
static bool has(const std::vector<Interval>& v, std::size_t i, int lo, int hi) {
    return i < v.size() && v[i].low == lo && v[i].high == hi;
}

// Interval tree: a BST keyed by (low, high). Every node caches subMax, the
// maximum high over its subtree, so queries can prune whole subtrees.
class IntervalTree {
public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { destroy(root); }

    void insert(Interval iv) { root = insert(root, iv); }

    // Removes one stored copy of iv; returns false when it is not present.
    bool erase(Interval iv) {
        if (!eraseNode(root, iv)) return false;
        --size;
        return true;
    }

    // Every stored [low, high] with low <= p <= high, sorted by low.
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return size == 0; }
    std::size_t size() const { return size; }

private:
    struct Node {
        Interval it;
        int subMax;                       // max high inside this subtree
        Node* left = nullptr;
        Node* right = nullptr;
        explicit Node(Interval i) : it(i), subMax(i.high) {}
    };

    Node* root = nullptr;
    std::size_t size = 0;

    static void refresh(Node* x) {
        int m = x->it.high;
        if (x->left && x->left->subMax > m) m = x->left->subMax;
        if (x->right && x->right->subMax > m) m = x->right->subMax;
        x->subMax = m;
    }

    Node* insert(Node* x, Interval iv) {
        if (!x) { ++size; return new Node(iv); }
        if (iv < x->it) x->left = insert(x->left, iv);
        else x->right = insert(x->right, iv);
        refresh(x);
        return x;
    }

    static void eraseMin(Node*& x) {
        if (!x->left) { Node* t = x->right; delete x; x = t; return; }
        eraseMin(x->left);
        refresh(x);
    }

    bool eraseNode(Node*& x, const Interval& iv) {
        if (!x) return false;
        if (iv < x->it) return eraseNode(x->left, iv);
        if (x->it < iv) return eraseNode(x->right, iv);
        if (!x->left) { Node* t = x->right; delete x; x = t; }
        else if (!x->right) { Node* t = x->left; delete x; x = t; }
        else {  // two children: pull in the in-order successor, then unlink it
            Node* succ = x->right;
            while (succ->left) succ = succ->left;
            x->it = succ->it;
            eraseMin(x->right);
        }
        refresh(x);
        return true;
    }

    void collect(Node* x, int p, std::vector<Interval>& out) const {
        if (!x || x->subMax < p) return;   // nothing in this subtree reaches p
        collect(x->left, p, out);
        if (x->it.low <= p && p <= x->it.high) out.push_back(x->it);
        if (x->it.low <= p) collect(x->right, p, out); // right lows are all >= x->it.low
    }

    static void destroy(Node* x) {
        if (!x) return;
        destroy(x->left);
        destroy(x->right);
        delete x;
    }
};

int main() {
    // --- empty tree ---
    IntervalTree t;
    assert(t.empty() && t.size() == 0u);
    assert(t.query(0).empty() && t.query(-1000).empty());
    Interval probe{1, 2};
    assert(!t.erase(probe));

    t.insert({1, 5});
    t.insert({5, 9});
    t.insert({2, 3});
    t.insert({10, 12});
    t.insert({-4, 0});
    t.insert({3, 3});
    assert(t.size() == 6u && !t.empty());

    // point strictly inside two intervals (result is sorted by low)
    auto q = t.query(2);
    assert(q.size() == 2u && has(q, 0, 1, 5) && has(q, 1, 2, 3));

    // touching endpoints: 0 is the right end of [-4,0]; 5 ends [1,5] and starts [5,9]
    q = t.query(0);
    assert(q.size() == 1u && has(q, 0, -4, 0));
    q = t.query(5);
    assert(q.size() == 2u && has(q, 0, 1, 5) && has(q, 1, 5, 9));
    q = t.query(3);  // also hits the degenerate [3,3]
    assert(q.size() == 3u && has(q, 2, 3, 3));

    // points far away from every interval
    assert(t.query(-100).empty() && t.query(100).empty());

    // erase from the middle of the tree
    Interval mid{2, 3};
    assert(t.erase(mid) && t.size() == 5u);
    q = t.query(2);
    assert(q.size() == 1u && has(q, 0, 1, 5));

    // erase something that is not stored
    Interval ghost{2, 4};
    assert(!t.erase(ghost) && t.size() == 5u);

    // erase the intervals that touch the query point
    Interval a{5, 9}, b{1, 5};
    assert(t.erase(a) && t.erase(b) && t.query(5).empty());

    // erase the remainder; the tree must become empty again
    Interval c{3, 3}, d{10, 12}, e{-4, 0};
    assert(t.erase(c) && t.erase(d) && t.erase(e));
    assert(t.empty() && t.size() == 0u);
    assert(t.query(0).empty() && t.query(5).empty());
    assert(!t.erase(probe));

    // --- stress test against a brute-force scan ---
    IntervalTree big;
    std::vector<Interval> all;
    unsigned seed = 12345u;
    for (int i = 0; i < 200; ++i) {
        seed = seed * 1664525u + 1013904223u;
        int lo = (int)((seed >> 8) % 50);
        seed = seed * 1664525u + 1013904223u;
        int len = (int)((seed >> 8) % 20);
        all.push_back(Interval{lo, lo + len});
        big.insert(Interval{lo, lo + len});
    }
    for (int p = -5; p <= 75; ++p) {
        std::vector<Interval> expect;
        for (const Interval& iv : all)
            if (iv.low <= p && p <= iv.high) expect.push_back(iv);
        std::sort(expect.begin(), expect.end());
        assert(big.query(p) == expect);
    }
    for (const Interval& iv : all) assert(big.erase(iv));
    assert(big.empty());
    assert(big.query(10).empty());
    return 0;
}
