#include <cassert>
#include <climits>
#include <algorithm>
#include <iostream>
#include <vector>

// Closed interval [lo, hi]. A point p overlaps it iff lo <= p <= hi,
// so points touching an endpoint count as overlapping.
struct Interval {
    int lo;
    int hi;
};

inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}

namespace {

struct Node {
    Interval iv;
    int maxHi;                 // maximum hi over this node's subtree
    Node* left = nullptr;
    Node* right = nullptr;
    explicit Node(const Interval& i) : iv(i), maxHi(i.hi) {}
};

inline int hiOf(const Node* n) { return n ? n->maxHi : INT_MIN; }

// Total order on intervals (by lo, then hi); equal intervals share one key.
inline bool before(const Interval& a, const Interval& b) {
    return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}

bool has(const std::vector<Interval>& v, Interval iv) {
    return std::find(v.begin(), v.end(), iv) != v.end();
}

} // namespace

// Augmented BST keyed by (lo, hi); each node stores the maximum hi in its
// subtree so queries can skip intervals that cannot reach the point.
class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insert(root_, iv); } // set semantics
    void erase(const Interval& iv) { root_ = erase(root_, iv); }   // no-op if absent

    // Returns every interval [lo, hi] with lo <= p <= hi.
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }

private:
    Node* root_ = nullptr;

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    static void refresh(Node* t) {
        t->maxHi = std::max(t->iv.hi, std::max(hiOf(t->left), hiOf(t->right)));
    }

    static Node* insert(Node* t, const Interval& iv) {
        if (!t) return new Node(iv);
        if (before(iv, t->iv))      t->left  = insert(t->left, iv);
        else if (before(t->iv, iv)) t->right = insert(t->right, iv);
        refresh(t);
        return t;
    }

    static Node* erase(Node* t, const Interval& iv) {
        if (!t) return nullptr;
        if (before(iv, t->iv))      t->left  = erase(t->left, iv);
        else if (before(t->iv, iv)) t->right = erase(t->right, iv);
        else if (!t->left)  { Node* next = t->right; delete t; return next; }
        else if (!t->right) { Node* next = t->left;  delete t; return next; }
        else {
            Node* succ = t->right;               // in-order successor
            while (succ->left) succ = succ->left;
            t->iv = succ->iv;
            t->right = erase(t->right, succ->iv);
        }
        refresh(t);
        return t;
    }

    static void collect(const Node* t, int p, std::vector<Interval>& out) {
        if (!t) return;
        // A hit in the left subtree requires some hi >= p there.
        if (t->left && t->left->maxHi >= p) collect(t->left, p, out);
        if (t->iv.lo <= p && p <= t->iv.hi) out.push_back(t->iv);
        // Every right-subtree interval has lo >= t->iv.lo, so if p < t->iv.lo
        // the right subtree cannot contain a hit.
        if (t->right && p >= t->iv.lo) collect(t->right, p, out);
    }
};

int main() {
    // Empty tree.
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(t.query(-100).empty());
        t.erase({7, 9}); // erasing from an empty tree is a no-op
        assert(t.empty());
        assert(t.query(7).empty());
    }

    // Single interval: touching endpoints overlap.
    {
        IntervalTree t;
        t.insert({1, 3});
        assert(!t.empty());
        assert(t.query(1).size() == 1); // left endpoint
        assert(t.query(2).size() == 1);
        assert(t.query(3).size() == 1); // right endpoint
        assert(t.query(0).empty());
        assert(t.query(4).empty());
        t.erase({1, 3});
        assert(t.empty());
        assert(t.query(2).empty());
        t.insert({5, 5}); // point interval
        assert(t.query(5).size() == 1);
        assert(t.query(4).empty() && t.query(6).empty());
        t.erase({5, 5});
        assert(t.empty());
    }

    // Several overlapping intervals.
    {
        IntervalTree t;
        for (Interval iv : {Interval{1, 5}, Interval{2, 6}, Interval{6, 6},
                            Interval{10, 12}, Interval{12, 20}})
            t.insert(iv);

        std::vector<Interval> r = t.query(3);
        assert(r.size() == 2 && has(r, {1, 5}) && has(r, {2, 6}));
        r = t.query(6); // [2,6] and [6,6] touch at 6
        assert(r.size() == 2 && has(r, {2, 6}) && has(r, {6, 6}));
        r = t.query(10);
        assert(r.size() == 1 && has(r, {10, 12}));
        r = t.query(12); // [10,12] and [12,20] touch at 12
        assert(r.size() == 2 && has(r, {10, 12}) && has(r, {12, 20}));
        r = t.query(20);
        assert(r.size() == 1 && has(r, {12, 20}));
        assert(t.query(0).empty());
        assert(t.query(7).empty());
        assert(t.query(21).empty());

        // Erase a middle interval and a missing one.
        t.erase({2, 6});
        t.erase({99, 99});
        r = t.query(3);
        assert(r.size() == 1 && has(r, {1, 5}));
        r = t.query(6);
        assert(r.size() == 1 && has(r, {6, 6}));
        r = t.query(10);
        assert(r.size() == 1 && has(r, {10, 12}));

        // Erase the root, then drain the tree.
        t.erase({1, 5});
        assert(t.query(3).empty());
        r = t.query(6);
        assert(r.size() == 1 && has(r, {6, 6}));
        t.erase({6, 6});
        t.erase({12, 20});
        assert(t.empty());
        assert(t.query(12).empty());
    }

    // Identical intervals behave like a set.
    {
        IntervalTree t;
        t.insert({4, 4});
        t.insert({4, 4});
        assert(t.query(4).size() == 1);
        t.erase({4, 4});
        assert(t.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
