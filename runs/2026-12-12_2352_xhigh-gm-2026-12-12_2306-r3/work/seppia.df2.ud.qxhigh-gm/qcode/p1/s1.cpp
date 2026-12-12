#include <cassert>
#include <algorithm>
#include <cstdio>
#include <cstddef>
#include <cstdint>
#include <vector>

struct Interval {
    int lo, hi;
};

inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}

// Interval tree: a BST keyed by lo, augmented with the maximum hi of each
// subtree. Supports insert, erase, and point-overlap queries.
class IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node *left, *right;
        explicit Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };

    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static int maxHiOf(const Node* n) { return n ? n->maxHi : INT32_MIN; }
    static void pull(Node* n) {
        n->maxHi = std::max({n->hi, maxHiOf(n->left), maxHiOf(n->right)});
    }

    Node* insertRec(Node* x, const Interval& iv) {
        if (!x) return new Node(iv.lo, iv.hi);
        if (iv.lo < x->lo) x->left = insertRec(x->left, iv);
        else x->right = insertRec(x->right, iv);
        pull(x);
        return x;
    }

    Node* eraseRec(Node* x, const Interval& iv, bool& removed) {
        if (!x) return nullptr;
        if (iv.lo < x->lo) x->left = eraseRec(x->left, iv, removed);
        else if (x->lo < iv.lo) x->right = eraseRec(x->right, iv, removed);
        else if (iv.hi != x->hi) x->right = eraseRec(x->right, iv, removed);
        else {
            removed = true;
            if (!x->left) { Node* r = x->right; delete x; return r; }
            if (!x->right) { Node* l = x->left; delete x; return l; }
            Node* s = x->right;  // two children: splice out the in-order successor
            while (s->left) s = s->left;
            x->lo = s->lo;
            x->hi = s->hi;
            x->right = eraseRec(x->right, Interval{s->lo, s->hi}, removed);
        }
        pull(x);
        return x;
    }

    void collect(Node* x, int p, std::vector<Interval>& out) const {
        if (!x || x->maxHi < p) return;  // subtree cannot reach p
        collect(x->left, p, out);
        if (x->lo <= p && p <= x->hi) out.push_back(Interval{x->lo, x->hi});
        if (x->right && p >= x->lo) collect(x->right, p, out);
    }

    void freeTree(Node* x) {
        if (!x) return;
        freeTree(x->left);
        freeTree(x->right);
        delete x;
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { freeTree(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) {
        assert(iv.lo <= iv.hi);
        root_ = insertRec(root_, iv);
        ++size_;
    }

    bool erase(const Interval& iv) {
        bool removed = false;
        root_ = eraseRec(root_, iv, removed);
        if (removed) --size_;
        return removed;
    }

    // All intervals [lo, hi] with lo <= p <= hi (touching endpoints count).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
};

namespace {

std::vector<Interval> at(const IntervalTree& t, int p) {  // sorted query result
    std::vector<Interval> v = t.query(p);
    std::sort(v.begin(), v.end());
    return v;
}

bool has(const std::vector<Interval>& v, int lo, int hi) {
    return std::binary_search(v.begin(), v.end(), Interval{lo, hi});
}

}  // namespace

int main() {
    // --- Empty tree ---
    IntervalTree t;
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(0).empty());
    assert(!t.erase(Interval{1, 2}));  // erase from empty tree: no-op
    assert(t.empty());

    t.insert(Interval{1, 5});
    t.insert(Interval{2, 3});
    t.insert(Interval{4, 8});
    t.insert(Interval{6, 6});
    t.insert(Interval{10, 12});
    assert(t.size() == 5);

    // --- Overlaps ---
    auto v = at(t, 2);
    assert(v.size() == 2 && has(v, 1, 5) && has(v, 2, 3));
    v = at(t, 6);
    assert(v.size() == 2 && has(v, 4, 8) && has(v, 6, 6));
    assert(at(t, 9).empty());  // gap between 8 and 10

    // --- Touching endpoints (closed intervals) ---
    v = at(t, 1);              // left endpoint of [1,5]
    assert(v.size() == 1 && has(v, 1, 5));
    v = at(t, 5);              // right endpoint of [1,5]
    assert(v.size() == 1 && has(v, 1, 5));
    v = at(t, 12);             // right endpoint of [10,12]
    assert(v.size() == 1 && has(v, 10, 12));
    assert(at(t, 0).empty());

    // --- Erase ---
    assert(t.erase(Interval{2, 3}));
    assert(!t.erase(Interval{2, 3}));  // already gone
    assert(!t.erase(Interval{5, 5}));  // never existed
    assert(t.size() == 4);
    v = at(t, 2);
    assert(v.size() == 1 && has(v, 1, 5));

    assert(t.erase(Interval{10, 12}));
    assert(at(t, 12).empty());

    assert(t.erase(Interval{1, 5}));   // erase the root
    assert(t.size() == 2);
    v = at(t, 4);
    assert(v.size() == 1 && has(v, 4, 8));

    assert(t.erase(Interval{4, 8}));
    assert(t.erase(Interval{6, 6}));
    assert(t.empty());
    assert(t.query(5).empty());

    // --- Two-child erase with successor splicing ---
    IntervalTree u;
    u.insert(Interval{4, 8});
    u.insert(Interval{2, 3});
    u.insert(Interval{6, 6});
    u.insert(Interval{5, 9});
    assert(u.erase(Interval{4, 8}));  // root has two children
    assert(u.size() == 3);
    auto w = at(u, 5);
    assert(w.size() == 1 && has(w, 5, 9));
    w = at(u, 6);
    assert(w.size() == 2 && has(w, 5, 9) && has(w, 6, 6));
    w = at(u, 2);
    assert(w.size() == 1 && has(w, 2, 3));

    std::puts("All interval-tree tests passed.");
    return 0;
}
