#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

static bool operator==(const Interval& x, const Interval& y) {
    return x.lo == y.lo && x.hi == y.hi;
}

// Augmented BST keyed by interval low end; every node caches the maximum
// high end in its subtree so queries can prune whole branches.
class IntervalTree {
public:
    void insert(Interval iv) { root_ = insertNode(root_, iv); }
    bool erase(const Interval& iv) { return eraseNode(root_, iv); }

    // Calls fn(iv) for every stored interval with lo <= p <= hi (closed).
    template <class F>
    void query(int p, F fn) const { queryNode(root_, p, fn); }

    bool empty() const { return root_ == nullptr; }
    ~IntervalTree() { destroy(root_); }

private:
    struct Node {
        Interval iv;
        int maxHi;
        Node* left;
        Node* right;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };
    Node* root_ = nullptr;

    static Node* insertNode(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv.lo < n->iv.lo) n->left = insertNode(n->left, iv);
        else n->right = insertNode(n->right, iv);
        pull(n);
        return n;
    }

    static bool eraseNode(Node*& n, const Interval& iv) {
        if (!n) return false;
        if (iv.lo < n->iv.lo)  { const bool r = eraseNode(n->left,  iv); pull(n); return r; }
        if (n->iv.lo < iv.lo)  { const bool r = eraseNode(n->right, iv); pull(n); return r; }
        if (iv.hi != n->iv.hi) { const bool r = eraseNode(n->right, iv); pull(n); return r; }
        Node* victim = n;  // node n matches iv exactly; remove it
        if (!n->left)       n = n->right;
        else if (!n->right) n = n->left;
        else {  // two children: copy in-order successor, delete it from right subtree
            Node* succ = n->right;
            while (succ->left) succ = succ->left;
            n->iv = succ->iv;
            eraseNode(n->right, succ->iv);
        }
        delete victim;
        pull(n);  // n may be nullptr after promotion
        return true;
    }

    template <class F>
    static void queryNode(const Node* n, int p, F fn) {
        if (!n || n->maxHi < p) return;  // nothing in this subtree reaches p
        queryNode(n->left, p, fn);
        if (n->iv.lo <= p && p <= n->iv.hi) fn(n->iv);
        if (n->iv.lo <= p) queryNode(n->right, p, fn);  // right subtree has lo >= n->iv.lo
    }

    static void pull(Node* n) {
        if (!n) return;
        n->maxHi = n->iv.hi;
        if (n->left)  n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
};

static std::vector<Interval> overlaps(const IntervalTree& t, int p) {
    std::vector<Interval> out;
    t.query(p, [&out](const Interval& iv) { out.push_back(iv); });
    std::sort(out.begin(), out.end(), [](const Interval& x, const Interval& y) {
        return x.lo != y.lo ? x.lo < y.lo : x.hi < y.hi;
    });
    return out;
}

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(overlaps(t, 0).empty());     // query on empty tree
    assert(!t.erase(Interval{3, 7}));   // erase on empty tree is a no-op

    const Interval a{1, 5}, b{5, 9}, x{4, 4}, c{6, 6}, d{10, 12};
    for (const Interval& iv : {a, b, x, c, d}) t.insert(iv);
    assert(!t.empty());

    assert(overlaps(t, 5)  == std::vector<Interval>({a, b}));  // b starts at 5
    assert(overlaps(t, 6)  == std::vector<Interval>({b, c}));
    assert(overlaps(t, 9)  == std::vector<Interval>({b}));     // b ends at 9
    assert(overlaps(t, 11) == std::vector<Interval>({d}));     // deep in right subtree
    assert(overlaps(t, 0).empty());
    assert(overlaps(t, 13).empty());

    assert(t.erase(b));                        // node with two children
    assert(overlaps(t, 4) == std::vector<Interval>({a, x}));   // untouched neighbors
    assert(overlaps(t, 5) == std::vector<Interval>({a}));
    assert(overlaps(t, 6) == std::vector<Interval>({c}));      // successor took b's slot
    assert(!t.erase(Interval{5, 9}));          // already gone
    assert(!t.erase(Interval{1, 6}));          // wrong high end: no change
    assert(t.erase(Interval{6, 6}));           // erase by value
    assert(overlaps(t, 6).empty());
    assert(overlaps(t, 10) == std::vector<Interval>({d}));

    IntervalTree u;  // duplicates: erase removes exactly one copy
    const Interval e{2, 4};
    u.insert(e);
    u.insert(e);
    assert(overlaps(u, 3) == std::vector<Interval>({e, e}));
    assert(u.erase(e));
    assert(overlaps(u, 2) == std::vector<Interval>({e}));  // lo endpoint
    assert(overlaps(u, 4) == std::vector<Interval>({e}));  // hi endpoint
    assert(u.erase(e));
    assert(u.empty());

    assert(t.erase(a));                        // drain the tree completely
    assert(t.erase(Interval{10, 12}));
    assert(t.erase(x));
    assert(t.empty());
    assert(overlaps(t, 5).empty());

    std::cout << "All interval-tree tests passed.\n";
    return 0;
}
