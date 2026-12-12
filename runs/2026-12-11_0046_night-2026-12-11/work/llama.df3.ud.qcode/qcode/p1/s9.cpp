#include <algorithm>
#include <cassert>
#include <iostream>
#include <set>
#include <vector>

struct Interval {
    int lo, hi;
};

struct IntervalTree {
    std::vector<Interval> ivs;  // sorted by lo
    // augmented balanced BST stored as sorted vector with max-hi tracking

    // We'll use a simple approach: sorted set of intervals with a max-heap concept
    // Actually, let's implement a proper augmented BST using a node-based approach.

    struct Node {
        Interval iv;
        int maxHi;
        Node* left;
        Node* right;
        Node(Interval i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };

    Node* root;

    int nodeMaxHi(Node* n) { return n ? n->maxHi : -1; }

    void update(Node* n) {
        if (n) {
            n->maxHi = n->iv.hi;
            if (n->left) n->maxHi = std::max(n->maxHi, n->left->maxHi);
            if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
        }
    }

    // Simple BST insert (unbalanced, but works for testing)
    Node* insertNode(Node* n, Interval iv) {
        if (!n) return new Node(iv);
        if (iv.lo <= n->iv.lo) n->left = insertNode(n->left, iv);
        else n->right = insertNode(n->right, iv);
        update(n);
        return n;
    }

    // Find all intervals overlapping point p
    void queryNode(Node* n, int p, std::vector<Interval>& res) const {
        if (!n) return;
        if (n->iv.lo <= p && p <= n->iv.hi)
            res.push_back(n->iv);
        if (n->left && n->left->maxHi >= p)
            queryNode(n->left, p, res);
        if (n->right && n->iv.lo <= p)
            queryNode(n->right, p, res);
    }

    Node* eraseNode(Node* n, Interval iv) {
        if (!n) return nullptr;
        if (n->iv.lo == iv.lo && n->iv.hi == iv.hi) {
            if (!n->left) { auto* r = n->right; delete n; return r; }
            if (!n->right) { auto* r = n->left; delete n; return r; }
            // Find in-order successor
            Node* par = n;
            Node* succ = n->right;
            while (succ->left) { par = succ; succ = succ->left; }
            n->iv = succ->iv;
            if (par == n) n->right = eraseNode(n->right, succ->iv);
            else par->left = eraseNode(par->left, succ->iv);
        } else if (iv.lo <= n->iv.lo) {
            n->left = eraseNode(n->left, iv);
        } else {
            n->right = eraseNode(n->right, iv);
        }
        update(n);
        return n;
    }

    void free(Node* n) { if (n) { free(n->left); free(n->right); delete n; } }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { free(root); }

    void insert(int lo, int hi) { root = insertNode(root, {lo, hi}); }

    void erase(int lo, int hi) { root = eraseNode(root, {lo, hi}); }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> res;
        queryNode(root, point, res);
        std::sort(res.begin(), res.end());
        return res;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());

    // Insert intervals
    t.insert(15, 20);
    t.insert(10, 30);
    t.insert(5, 12);
    t.insert(25, 28);

    // Query overlapping point 10 -> [5,12], [10,30], [15,20]? no 15>10? 15<=10 false
    // [15,20] overlaps 10? 15<=10 && 10<=20 => no. [10,30]: yes. [5,12]: yes. [25,28]: no.
    {
        auto r = t.query(10);
        assert(r.size() == 2);
        assert((r[0] == Interval{5,12} && r[1] == Interval{10,30}));
    }

    // Query point 26 -> [10,30], [25,28]
    {
        auto r = t.query(26);
        assert(r.size() == 2);
        assert((r[0] == Interval{10,30} && r[1] == Interval{25,28}));
    }

    // Touching endpoints: point 20 is endpoint of [15,20] and [10,30]
    {
        auto r = t.query(20);
        assert(r.size() == 2);
        assert((r[0] == Interval{10,30} && r[1] == Interval{15,20}));
    }

    // Point outside all intervals
    assert(t.query(100).empty());
    assert(t.query(0).empty());

    // Erase [10,30]
    t.erase(10, 30);

    // Query 10 -> only [5,12]
    {
        auto r = t.query(10);
        assert(r.size() == 1);
        assert(r[0] == Interval{5,12});
    }

    // Query 26 -> only [25,28]
    {
        auto r = t.query(26);
        assert(r.size() == 1);
        assert(r[0] == Interval{25,28});
    }

    // Erase all
    t.erase(15, 20);
    t.erase(5, 12);
    t.erase(25, 28);
    assert(t.empty());
    assert(t.query(10).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
