#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
    bool overlaps(int pt) const { return lo <= pt && pt <= hi; }
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        Node* left;
        Node* right;
        int size;
        Node(Interval i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr), size(1) {}
    };

    Node* root;

    static int sz(Node* n) { return n ? n->size : 0; }
    static int mx(Node* n) { return n ? n->maxHi : INT32_MIN; }

    void pull(Node* n) {
        n->size = 1 + sz(n->left) + sz(n->right);
        n->maxHi = n->iv.hi;
        if (n->left) n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }

    Node* rotateRight(Node* y) {
        Node* x = y->left;
        Node* t = x->right;
        x->right = y;
        y->left = t;
        pull(y);
        pull(x);
        return x;
    }

    Node* rotateLeft(Node* x) {
        Node* y = x->right;
        Node* t = y->left;
        y->left = x;
        x->right = t;
        pull(x);
        pull(y);
        return y;
    }

    int balanceFactor(Node* n) { return sz(n->left) - sz(n->right); }

    Node* rebalance(Node* n) {
        pull(n);
        int bf = balanceFactor(n);
        if (bf > 1) {
            if (balanceFactor(n->left) < 0) n->left = rotateLeft(n->left);
            return rotateRight(n);
        }
        if (bf < -1) {
            if (balanceFactor(n->right) > 0) n->right = rotateRight(n->right);
            return rotateLeft(n);
        }
        return n;
    }

    Node* insert(Node* node, Interval iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv) node->left = insert(node->left, iv);
        else node->right = insert(node->right, iv);
        return rebalance(node);
    }

    void inorder(Node* node, std::vector<Interval>& out) const {
        if (!node) return;
        inorder(node->left, out);
        out.push_back(node->iv);
        inorder(node->right, out);
    }

    void collect(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (mx(node) < pt) return;
        collect(node->left, pt, out);
        if (node->iv.overlaps(pt)) out.push_back(node->iv);
        if (pt <= node->iv.lo)
            collect(node->right, pt, out);
        else
            collect(node->right, pt, out);
    }

    void collectSmart(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (mx(node) < pt) return;
        if (node->iv.lo > pt) {
            collectSmart(node->left, pt, out);
            return;
        }
        collectSmart(node->left, pt, out);
        if (node->iv.overlaps(pt)) out.push_back(node->iv);
        collectSmart(node->right, pt, out);
    }

    Node* erase(Node* node, Interval iv) {
        if (!node) return nullptr;
        if (iv < node->iv) node->left = erase(node->left, iv);
        else if (node->iv < iv) node->right = erase(node->right, iv);
        else {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto l = node->left; delete node; return l; }
            Node* succ = node->right;
            while (succ->left) succ = succ->left;
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        }
        return rebalance(node);
    }

    void destroy(Node* n) { if (n) { destroy(n->left); destroy(n->right); delete n; } }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) { root = insert(root, iv); }
    void erase(Interval iv) { root = erase(root, iv); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        collectSmart(root, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    std::vector<Interval> sortedIntervals() const {
        std::vector<Interval> out;
        inorder(root, out);
        return out;
    }

    bool empty() const { return root == nullptr; }
    int size() const { return sz(root); }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(0).empty());

    // Insert intervals: [1,5], [3,7], [8,10], [12,15], [14,20]
    t.insert({1, 5});
    t.insert({3, 7});
    t.insert({8, 10});
    t.insert({12, 15});
    t.insert({14, 20});
    assert(!t.empty());
    assert(t.size() == 5);

    // Query point 4: overlaps [1,5] and [3,7]
    {
        auto res = t.query(4);
        assert(res.size() == 2);
        assert(res[0].lo == 1 && res[0].hi == 5);
        assert(res[1].lo == 3 && res[1].hi == 7);
    }

    // Query point 9: only [8,10]
    {
        auto res = t.query(9);
        assert(res.size() == 1);
        assert(res[0].lo == 8 && res[0].hi == 10);
    }

    // Query point 14: overlaps [12,15] and [14,20]
    {
        auto res = t.query(14);
        assert(res.size() == 2);
    }

    // Touching endpoints: query at 5 (endpoint of [1,5])
    {
        auto res = t.query(5);
        assert(res.size() == 2); // [1,5] and [3,7]
    }

    // Touching endpoints: query at 10 (endpoint of [8,10])
    {
        auto res = t.query(10);
        assert(res.size() == 1); // [8,10]
    }

    // Query outside all intervals
    {
        auto res = t.query(0);
        assert(res.empty());
        res = t.query(25);
        assert(res.empty());
    }

    // Query at 3 (touching start of [3,7], inside [1,5])
    {
        auto res = t.query(3);
        assert(res.size() == 2); // [1,5] and [3,7]
    }

    // Erase [3,7]
    t.erase({3, 7});
    assert(t.size() == 4);

    // Query 4 now: only [1,5]
    {
        auto res = t.query(4);
        assert(res.size() == 1);
        assert(res[0].lo == 1 && res[0].hi == 5);
    }

    // Query 6: no overlap now ([3,7] erased)
    {
        auto res = t.query(6);
        assert(res.empty());
    }

    // Erase [14,20]
    t.erase({14, 20});
    assert(t.size() == 3);

    // Query 17: no overlap
    {
        auto res = t.query(17);
        assert(res.empty());
    }

    // Erase remaining intervals to get empty
    t.erase({1, 5});
    t.erase({8, 10});
    t.erase({12, 15});
    assert(t.empty());
    assert(t.query(5).empty());

    // Bulk insert and query
    IntervalTree t2;
    for (int i = 0; i < 100; ++i)
        t2.insert({i * 2, i * 2 + 3});
    assert(t2.size() == 100);

    // Point 10: intervals with lo <= 10 <= hi => lo in [7,10], i.e., i in {4,5}
    // i=4: [8,11], i=5: [10,13]
    {
        auto res = t2.query(10);
        assert(res.size() == 2);
    }

    // Point 1: only i=0: [0,3]
    {
        auto res = t2.query(1);
        assert(res.size() == 1);
        assert(res[0].lo == 0 && res[0].hi == 3);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
