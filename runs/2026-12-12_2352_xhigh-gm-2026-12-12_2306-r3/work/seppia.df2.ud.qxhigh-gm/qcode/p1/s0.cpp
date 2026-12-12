#include <algorithm>
#include <cassert>
#include <cstddef>
#include <tuple>
#include <vector>

struct Interval {
    int lo, hi;  // closed interval [lo, hi]
    bool operator<(const Interval& o) const {
        return std::tie(lo, hi) < std::tie(o.lo, o.hi);
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

// Interval tree: BST keyed on (lo, hi), augmented with the maximum hi in
// each subtree so queries can prune branches that end before the point.
class IntervalTree {
    struct Node {
        Interval it;
        int maxHi;  // max hi among this node and its descendants
        Node* left = nullptr;
        Node* right = nullptr;
        explicit Node(const Interval& v) : it(v), maxHi(v.hi) {}
    };

    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static void pull(Node* x) {
        int m = x->it.hi;
        if (x->left)  m = std::max(m, x->left->maxHi);
        if (x->right) m = std::max(m, x->right->maxHi);
        x->maxHi = m;
    }

    Node* insertRec(Node* x, const Interval& it) {
        if (!x) { ++size_; return new Node(it); }
        if (it < x->it) x->left = insertRec(x->left, it);
        else            x->right = insertRec(x->right, it);
        pull(x);
        return x;
    }

    Node* eraseRec(Node* x, const Interval& it) {
        if (!x) return nullptr;
        if (it < x->it) { x->left = eraseRec(x->left, it);   pull(x); return x; }
        if (x->it < it) { x->right = eraseRec(x->right, it); pull(x); return x; }
        if (!x->left)  { Node* r = x->right; delete x; --size_; return r; }
        if (!x->right) { Node* l = x->left;  delete x; --size_; return l; }
        Node* s = x->right;  // two children: splice out the in-order successor
        while (s->left) s = s->left;
        x->it = s->it;
        x->right = eraseRec(x->right, s->it);
        pull(x);
        return x;
    }

    void collect(const Node* x, int p, std::vector<Interval>& out) const {
        if (!x || x->maxHi < p) return;  // every interval here ends before p
        collect(x->left, p, out);
        if (x->it.lo <= p && x->it.hi >= p) out.push_back(x->it);
        if (x->it.lo <= p) collect(x->right, p, out);
    }

    void destroy(Node* x) {
        if (!x) return;
        destroy(x->left);
        destroy(x->right);
        delete x;
    }

public:
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& it) { root_ = insertRec(root_, it); }

    // Removes one occurrence of `it`; returns true if anything was removed.
    bool erase(const Interval& it) {
        std::size_t before = size_;
        root_ = eraseRec(root_, it);
        return size_ < before;
    }

    // All stored intervals with lo <= p <= hi (sorted by (lo, hi)).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }
};

int main() {
    // --- empty tree ---
    IntervalTree t;
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(0).empty());
    assert(!t.erase({7, 9}));

    // --- overlaps ---
    t.insert({1, 5});
    t.insert({2, 3});
    t.insert({10, 12});
    assert(t.size() == 3);
    auto r = t.query(3);  // inside [1,5] and [2,3]
    assert(r.size() == 2);
    assert(r[0] == Interval{1, 5} && r[1] == Interval{2, 3});
    assert(t.query(11).size() == 1);
    assert(t.query(1).size() == 1);   // left endpoint belongs to the interval
    assert(t.query(5).size() == 1);   // right endpoint belongs to the interval
    assert(t.query(0).empty());
    assert(t.query(6).empty());
    assert(t.query(9).empty());
    assert(t.query(100).empty());

    // --- touching endpoints (closed intervals share the point 3) ---
    t.insert({3, 7});
    r = t.query(3);
    assert(r.size() == 3);  // [1,5], [2,3], [3,7] all touch 3
    assert(t.query(2).size() == 2);
    t.erase({3, 7});
    assert(t.size() == 3);
    assert(t.query(3).size() == 2);

    // --- erase ---
    assert(t.erase({2, 3}));
    assert(!t.erase({2, 3}));   // only one copy was stored
    assert(!t.erase({42, 43})); // missing key: nothing changes
    assert(t.size() == 2);
    r = t.query(3);
    assert(r.size() == 1 && r[0] == Interval{1, 5});

    // --- duplicates: erase drops a single occurrence ---
    t.insert({2, 3});
    t.insert({2, 3});
    assert(t.size() == 4);
    assert(t.query(3).size() == 3);
    assert(t.erase({2, 3}));
    assert(t.query(3).size() == 2);
    t.erase({1, 5});
    t.erase({2, 3});
    t.erase({2, 3});
    t.erase({10, 12});
    assert(t.empty());
    assert(t.query(3).empty());

    // --- bigger tree: deletions that hit the root / two-child nodes,
    //     checked against a brute-force reference ---
    IntervalTree big;
    std::vector<Interval> ref;
    for (int i = 0; i < 50; ++i) {
        ref.push_back({i, i + 9});
        big.insert({i, i + 9});
    }
    assert(big.size() == 50);
    for (int i = 0; i < 50; i += 7) {  // includes the first-inserted (root) node
        assert(big.erase({i, i + 9}));
        ref.erase(std::remove_if(ref.begin(), ref.end(),
                                 [=](const Interval& a) { return a == Interval{i, i + 9}; }),
                  ref.end());
    }
    for (int p = -5; p <= 65; ++p) {
        std::size_t expect = 0;
        for (const Interval& a : ref)
            if (a.lo <= p && p <= a.hi) ++expect;
        const auto got = big.query(p);
        assert(got.size() == expect);
        for (const Interval& a : got) assert(a.lo <= p && p <= a.hi);
    }
    return 0;
}
