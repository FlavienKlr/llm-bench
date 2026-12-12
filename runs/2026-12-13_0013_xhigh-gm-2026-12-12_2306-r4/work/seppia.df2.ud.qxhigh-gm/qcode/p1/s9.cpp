#include <algorithm>
#include <cassert>
#include <cstddef>
#include <initializer_list>
#include <tuple>
#include <vector>

struct Interval {
    int lo, hi;
};

inline bool operator<(const Interval& a, const Interval& b) {
    return std::tie(a.lo, a.hi) < std::tie(b.lo, b.hi);
}
inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}

// Interval tree: a BST keyed by (lo, hi), augmented in every node with the
// maximum 'hi' of its subtree so point queries can prune whole subtrees.
class IntervalTree {
public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { destroy(root_); }

    void insert(const Interval& iv) { root_ = insert(root_, iv); }

    // Removes one stored copy of iv; returns true if it was present.
    bool erase(const Interval& iv) {
        std::size_t before = size_;
        root_ = erase(root_, iv);
        return size_ != before;
    }

    // All stored intervals with lo <= p <= hi (touching endpoints count).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

private:
    struct Node {
        Interval iv;
        int maxHi;               // maximum hi stored in this subtree
        Node *left, *right;
        explicit Node(const Interval& i)
            : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };

    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static void pull(Node* n) {          // recompute n->maxHi from children
        int m = n->iv.hi;
        if (n->left && n->left->maxHi > m) m = n->left->maxHi;
        if (n->right && n->right->maxHi > m) m = n->right->maxHi;
        n->maxHi = m;
    }

    Node* insert(Node* x, const Interval& iv) {
        if (!x) { ++size_; return new Node(iv); }
        if (iv < x->iv) x->left  = insert(x->left, iv);
        else            x->right = insert(x->right, iv);
        if (iv.hi > x->maxHi) x->maxHi = iv.hi;
        return x;
    }

    Node* erase(Node* x, const Interval& iv) {   // returns updated subtree
        if (!x) return nullptr;
        if (iv < x->iv) { x->left  = erase(x->left, iv);  pull(x); return x; }
        if (x->iv < iv) { x->right = erase(x->right, iv); pull(x); return x; }
        if (!x->left)  { Node* r = x->right; delete x; --size_; return r; }
        if (!x->right) { Node* l = x->left;  delete x; --size_; return l; }
        Node* s = x->right;               // in-order successor replaces x
        while (s->left) s = s->left;
        x->iv = s->iv;
        x->right = erase(x->right, s->iv);
        pull(x);
        return x;
    }

    void collect(Node* x, int p, std::vector<Interval>& out) const {
        if (!x || x->maxHi < p) return;   // whole subtree ends before p
        collect(x->left, p, out);
        if (x->iv.lo <= p) {              // else the right side starts after p
            if (p <= x->iv.hi) out.push_back(x->iv);
            collect(x->right, p, out);
        }
    }

    static void destroy(Node* x) {
        if (!x) return;
        destroy(x->left);
        destroy(x->right);
        delete x;
    }
};

static std::vector<Interval> sorted(std::vector<Interval> v) {
    std::sort(v.begin(), v.end());
    return v;
}
static std::vector<Interval> IVs(std::initializer_list<Interval> xs) {
    return std::vector<Interval>(xs);
}

int main() {
    IntervalTree t;

    // Empty tree.
    assert(t.empty() && t.size() == 0);
    assert(t.query(-5).empty() && t.query(0).empty());
    assert(!t.erase(Interval{2, 6}));

    t.insert(Interval{1, 4});    // A
    t.insert(Interval{2, 6});    // B
    t.insert(Interval{3, 8});    // C
    t.insert(Interval{5, 5});    // D
    t.insert(Interval{8, 10});   // E
    assert(t.size() == 5);

    // Before / after everything, interior overlaps, touching endpoints.
    assert(t.query(0).empty() && t.query(11).empty());
    assert(sorted(t.query(1)) == IVs({Interval{1, 4}}));
    assert(sorted(t.query(3)) == IVs({Interval{1, 4}, Interval{2, 6}, Interval{3, 8}}));
    assert(sorted(t.query(5)) == IVs({Interval{2, 6}, Interval{3, 8}, Interval{5, 5}}));
    assert(sorted(t.query(8)) == IVs({Interval{3, 8}, Interval{8, 10}})); // C ends, E starts at 8
    assert(sorted(t.query(10)) == IVs({Interval{8, 10}}));

    // Erase; subtree maxima must be repaired so later queries stay correct.
    assert(t.erase(Interval{3, 8}));              // C gone
    assert(t.size() == 4);
    assert(sorted(t.query(5)) == IVs({Interval{2, 6}, Interval{5, 5}}));
    assert(sorted(t.query(8)) == IVs({Interval{8, 10}}));
    assert(!t.erase(Interval{3, 8}));             // already gone
    assert(t.erase(Interval{5, 5}));              // D gone
    assert(t.erase(Interval{2, 6}));              // B gone
    assert(t.size() == 2);
    assert(t.query(5).empty());
    assert(sorted(t.query(2)) == IVs({Interval{1, 4}}));
    assert(sorted(t.query(8)) == IVs({Interval{8, 10}}));

    // Empty the tree out again.
    assert(t.erase(Interval{1, 4}));
    assert(t.erase(Interval{8, 10}));
    assert(t.empty() && t.query(3).empty());
    assert(!t.erase(Interval{1, 4}));

    // Duplicate intervals are kept as separate entries.
    t.insert(Interval{7, 7});
    t.insert(Interval{7, 7});
    assert(t.size() == 2);
    assert(sorted(t.query(7)) == IVs({Interval{7, 7}, Interval{7, 7}}));
    assert(t.erase(Interval{7, 7}));
    assert(sorted(t.query(7)) == IVs({Interval{7, 7}}));
    assert(t.erase(Interval{7, 7}));
    assert(t.empty());

    return 0;
}
