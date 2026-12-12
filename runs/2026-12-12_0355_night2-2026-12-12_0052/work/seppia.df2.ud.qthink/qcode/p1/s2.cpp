#include <algorithm>
#include <cassert>
#include <cstddef>
#include <limits>
#include <vector>

struct Interval {
    int lo, hi;
};

inline bool operator==(const Interval &a, const Interval &b) {
    return a.lo == b.lo && a.hi == b.hi;
}

// Interval tree: an augmented BST keyed by interval start. Every node keeps
// maxHi, the largest interval end in its subtree, so query() can prune
// subtrees that cannot contain an interval covering the query point.
class IntervalTree {
    struct Node {
        Interval it;
        int maxHi;
        Node *l, *r;
        explicit Node(Interval v) : it(v), maxHi(v.hi), l(nullptr), r(nullptr) {}
    };

    Node *root = nullptr;
    std::size_t cnt = 0;

    static bool lessKey(const Interval &a, const Interval &b) {
        return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
    }
    static int subMax(const Node *x) {
        return x ? x->maxHi : std::numeric_limits<int>::min();
    }

    Node *insert(Node *x, Interval v) {
        if (!x) { ++cnt; return new Node(v); }
        if (lessKey(v, x->it)) x->l = insert(x->l, v);
        else x->r = insert(x->r, v);  // equal keys may land in the right subtree
        x->maxHi = std::max(x->maxHi, v.hi);
        return x;
    }

    Node *eraseNode(Node *x, const Interval &v) {
        if (!x) return nullptr;
        if (lessKey(v, x->it)) x->l = eraseNode(x->l, v);
        else if (lessKey(x->it, v)) x->r = eraseNode(x->r, v);
        else if (!x->l) { Node *r = x->r; delete x; --cnt; return r; }
        else if (!x->r) { Node *l = x->l; delete x; --cnt; return l; }
        else {
            Node *s = x->r;               // in-order successor replaces x
            while (s->l) s = s->l;
            x->it = s->it;
            x->r = eraseNode(x->r, s->it);
        }
        x->maxHi = std::max(x->it.hi, std::max(subMax(x->l), subMax(x->r)));
        return x;
    }

    static bool exists(Node *x, const Interval &v) {
        while (x) {
            if (*x == v) return true;
            x = lessKey(v, x->it) ? x->l : x->r;
        }
        return false;
    }

    void collect(int p, const Node *x, std::vector<Interval> &out) const {
        if (!x || x->maxHi < p) return;   // no interval in this subtree reaches p
        collect(p, x->l, out);
        if (x->it.lo <= p && p <= x->it.hi) out.push_back(x->it);
        if (x->it.lo <= p) collect(p, x->r, out);  // later starts cannot reach p
    }

    void freeTree(Node *x) {
        if (x) { freeTree(x->l); freeTree(x->r); delete x; }
    }

  public:
    ~IntervalTree() { freeTree(root); }

    void insert(Interval v) { root = insert(root, v); }

    // Removes one copy of v; returns false if v is not stored.
    bool erase(Interval v) {
        if (!exists(root, v)) return false;
        root = eraseNode(root, v);
        return true;
    }

    // All stored intervals [lo, hi] with lo <= p <= hi (endpoints included).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(p, root, out);
        std::sort(out.begin(), out.end(),
                  [](const Interval &a, const Interval &b) { return lessKey(a, b); });
        return out;
    }

    std::size_t size() const { return cnt; }
    bool empty() const { return cnt == 0; }
};

static bool has(const std::vector<Interval> &v, Interval x) {
    return std::find(v.begin(), v.end(), x) != v.end();
}

int main() {
    // --- empty tree ---
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(42).empty());
    assert(!t.erase({7, 9}));  // erasing from an empty tree is safe

    // --- basic overlap and touching-endpoint queries ---
    t.insert({1, 6});
    t.insert({2, 4});
    t.insert({5, 7});
    t.insert({9, 10});
    t.insert({10, 12});
    t.insert({12, 15});
    assert(t.size() == 6);

    auto r = t.query(3);  // interior point: covered by [1,6] and [2,4]
    assert(r.size() == 2 && has(r, {1, 6}) && has(r, {2, 4}));

    r = t.query(6);  // right endpoint of [1,6] counts as overlap
    assert(r.size() == 2 && has(r, {1, 6}) && has(r, {5, 7}));

    r = t.query(10);  // touches the end of [9,10] and the start of [10,12]
    assert(r.size() == 2 && has(r, {9, 10}) && has(r, {10, 12}));

    r = t.query(15);  // single right endpoint
    assert(r.size() == 1 && has(r, {12, 15}));

    assert(t.query(0).empty());
    assert(t.query(8).empty());  // gap between 7 and 9
    assert(t.query(16).empty());

    // --- duplicate intervals: erase removes exactly one copy ---
    t.insert({1, 6});
    assert(t.query(6).size() == 3);
    assert(t.erase({1, 6}));
    assert(t.query(6).size() == 2);
    assert(t.erase({1, 6}));
    assert(t.query(6).size() == 1);  // only [5,7] left
    assert(!t.erase({1, 6}));        // nothing left to remove

    // --- erase of an internal node with two children ---
    IntervalTree u;
    u.insert({1, 10});
    u.insert({2, 8});
    u.insert({3, 5});
    u.insert({2, 3});  // left child of [2,8], giving it two children
    assert(u.query(3).size() == 4);
    assert(u.erase({2, 8}));
    r = u.query(3);
    assert(r.size() == 2 && has(r, {1, 10}) && has(r, {3, 5}));
    assert(u.size() == 3);

    // --- maxHi augmentation must stay correct after deletions ---
    IntervalTree v;
    v.insert({1, 100});
    v.insert({2, 3});
    assert(v.erase({1, 100}));  // root with a single child
    assert(v.query(50).empty());  // stale maxHi would wrongly report [2,3]
    assert(v.query(2).size() == 1);

    // --- erase down to an empty tree ---
    while (!v.empty()) v.erase(v.query(2).front());
    assert(v.empty());
    assert(v.query(2).empty());
    assert(!v.erase({2, 3}));

    // --- insertion still works after deletions ---
    v.insert({4, 4});
    r = v.query(4);
    assert(r.size() == 1 && has(r, {4, 4}));

    return 0;
}
