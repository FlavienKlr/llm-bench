// Interval tree (augmented BST): insert, erase, query all intervals covering a point.
// Build: g++ -std=c++17 -O2 -Wall tree.cpp && ./a.out
#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <random>
#include <vector>

namespace itree {

struct Interval {
    int lo = 0, hi = 0;
    bool covers(int p) const { return lo <= p && p <= hi; }
};

// Lexicographic (lo, hi) ordering; identical intervals compare equal.
static bool less(const Interval& a, const Interval& b) {
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}
static bool same(const Interval& a, const Interval& b) { return !less(a, b) && !less(b, a); }

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;  // largest hi in this subtree
        int count;  // number of nodes in this subtree
        Node *left, *right;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi), count(1), left(nullptr), right(nullptr) {}
    };
    Node* root_ = nullptr;

    static int cnt(Node* x) { return x ? x->count : 0; }
    static int topHi(Node* x) { return x ? x->maxHi : INT_MIN; }
    static void destroy(Node* x) { if (!x) return; destroy(x->left); destroy(x->right); delete x; }

    static void pull(Node* x) {  // refresh cached aggregates
        x->count = 1 + cnt(x->left) + cnt(x->right);
        x->maxHi = std::max(x->iv.hi, std::max(topHi(x->left), topHi(x->right)));
    }

    Node* insert(Node* x, const Interval& iv) {
        if (!x) return new Node(iv);
        if (less(iv, x->iv)) x->left = insert(x->left, iv);
        else x->right = insert(x->right, iv);  // equal keys go right: duplicates survive
        pull(x);
        return x;
    }

    static Node* eraseMin(Node* x) {  // drop the leftmost node of a subtree
        if (!x->left) { Node* r = x->right; delete x; return r; }
        x->left = eraseMin(x->left);
        pull(x);
        return x;
    }

    Node* eraseAt(Node* x, const Interval& k) {  // precondition: subtree contains k
        if (less(k, x->iv)) x->left = eraseAt(x->left, k);
        else if (less(x->iv, k)) x->right = eraseAt(x->right, k);
        else if (x->left && x->right) {
            Node* s = x->right;
            while (s->left) s = s->left;
            x->iv = s->iv;                  // successor takes this slot ...
            x->right = eraseMin(x->right);  // ... and is unlinked from below
        } else {
            Node* keep = x->left ? x->left : x->right;
            delete x;
            return keep;
        }
        pull(x);
        return x;
    }

    static void collect(Node* x, int p, std::vector<Interval>& out) {
        if (!x || x->maxHi < p) return;  // nothing in this subtree reaches p
        collect(x->left, p, out);
        if (x->iv.lo <= p && x->iv.hi >= p) out.push_back(x->iv);
        if (x->iv.lo <= p) collect(x->right, p, out);  // right keys are all >= x->iv.lo
    }

    static void flatten(Node* x, std::vector<Interval>& out) {
        if (!x) return;
        flatten(x->left, out);
        out.push_back(x->iv);
        flatten(x->right, out);
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root_ = insert(root_, Interval{lo, hi});
    }

    bool erase(const Interval& k) {  // false when k is not present
        Node* x = root_;
        while (x && !same(x->iv, k)) x = less(k, x->iv) ? x->left : x->right;
        if (!x) return false;
        root_ = eraseAt(root_, k);
        return true;
    }

    std::vector<Interval> query(int p) const {  // every interval with lo <= p <= hi
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }

    std::vector<Interval> all() const {  // in-order, sorted by (lo, hi)
        std::vector<Interval> out;
        flatten(root_, out);
        return out;
    }

    std::size_t size() const { return static_cast<std::size_t>(cnt(root_)); }
    bool empty() const { return cnt(root_) == 0; }
};

}  // namespace itree

using itree::Interval;
using itree::IntervalTree;

int main() {
    IntervalTree t;

    // Empty tree.
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(0).empty() && t.query(-100000).empty());
    assert(!t.erase(Interval{7, 9}));

    // Touching endpoints: [1,5] and [5,8] both cover 5.
    t.insert(1, 5);
    t.insert(5, 8);
    t.insert(-3, 0);
    t.insert(2, 4);
    t.insert(6, 6);
    t.insert(2, 4);  // exact duplicate
    assert(t.size() == 6);
    assert(t.query(5).size() == 2);
    assert(t.query(4).size() == 3);
    assert(t.query(6).size() == 2);
    assert(t.query(3).size() == 2);
    assert(t.query(0).size() == 1);
    assert(t.query(-3).size() == 1);
    assert(t.query(1).size() == 1);
    assert(t.query(100).empty() && t.query(-100).empty());
    assert(t.all().size() == 6);

    // Erase: one duplicate at a time, unknown keys fail.
    assert(t.erase(Interval{2, 4}));
    assert(t.size() == 5 && t.query(3).size() == 2);
    assert(t.erase(Interval{2, 4}));
    assert(!t.erase(Interval{2, 4}));
    assert(t.size() == 4 && t.query(3).size() == 1);
    assert(t.erase(Interval{6, 6}));
    assert(t.query(6).size() == 1);
    assert(!t.erase(Interval{6, 6}));

    // Drain the tree, then it is empty again.
    for (Interval iv : t.all()) assert(t.erase(iv));
    assert(t.empty() && t.query(0).empty());
    assert(!t.erase(Interval{0, 0}));

    // Stress test against a brute-force model.
    std::mt19937 rng(20240607u);
    IntervalTree s;
    std::vector<Interval> model;
    for (int i = 0; i < 500; ++i) {
        if (!model.empty() && (rng() % 3) == 0) {
            auto it = model.begin() + static_cast<long>(rng() % model.size());
            s.erase(*it);
            model.erase(it);
        } else {
            int lo = -static_cast<int>(rng() % 50);
            model.push_back(Interval{lo, lo + static_cast<int>(rng() % 20)});
            s.insert(model.back().lo, model.back().hi);
        }
        assert(s.size() == model.size());
    }
    for (int p = -60; p <= 60; ++p) {
        std::size_t want = 0;
        for (const Interval& iv : model) want += static_cast<std::size_t>(iv.covers(p));
        assert(s.query(p).size() == want);
    }
}
