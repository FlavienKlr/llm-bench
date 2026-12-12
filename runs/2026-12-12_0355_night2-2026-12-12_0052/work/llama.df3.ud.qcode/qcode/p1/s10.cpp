#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv;
    int maxHi;
    Node* left;
    Node* right;
    int sz;
    Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr), sz(1) {}
};

class IntervalTree {
    Node* root_;
    int height(Node* n) const { return n ? n->sz : 0; }
    int maxHi(Node* n) const { return n ? n->maxHi : INT32_MIN; }
    void upd(Node* n) {
        n->sz = 1 + height(n->left) + height(n->right);
        n->maxHi = std::max({n->iv.hi, maxHi(n->left), maxHi(n->right)});
    }
    void pull(Node* n) { upd(n); }

    static int balanceFactor(Node* n) { return height(n->left) - height(n->right); }

    Node* rotateRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        pull(y);
        pull(x);
        return x;
    }
    Node* rotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        pull(x);
        pull(y);
        return y;
    }
    Node* balance(Node* n) {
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

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        return balance(node);
    }

    Node* minNode(Node* n) const {
        while (n->left) n = n->left;
        return n;
    }

    Node* eraseNode(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (node->iv == iv) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto r = node->left; delete node; return r; }
            Node* tmp = minNode(node->right);
            node->iv = tmp->iv;
            node->right = eraseNode(node->right, tmp->iv);
        } else if (iv < node->iv) {
            node->left = eraseNode(node->left, iv);
        } else {
            node->right = eraseNode(node->right, iv);
        }
        return balance(node);
    }

    void query(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->iv.lo <= pt && pt <= node->iv.hi) out.push_back(node->iv);
        if (node->left && node->left->maxHi >= pt) query(node->left, pt, out);
        if (!node->left || node->iv.lo > pt) query(node->right, pt, out);
    }

    void clear(Node* n) { if (n) { clear(n->left); clear(n->right); delete n; } }

public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { clear(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insert(root_, iv); }
    void erase(const Interval& iv) { root_ = eraseNode(root_, iv); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        query(root_, pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }

    int size() const { return height(root_); }
    bool empty() const { return root_ == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(0).empty());

    // Basic insert and query
    t.insert({1, 5});
    t.insert({3, 7});
    t.insert({8, 10});
    t.insert({12, 15});
    assert(t.size() == 4);

    // Point inside multiple intervals
    auto r = t.query(4);
    assert(r.size() == 2);
    assert((r[0] == Interval{1, 5}) && (r[1] == Interval{3, 7}));

    // Point inside single interval
    r = t.query(9);
    assert(r.size() == 1);
    assert(r[0] == Interval{8, 10});

    // Point with no overlap
    r = t.query(0);
    assert(r.empty());
    r = t.query(11);
    assert(r.empty());

    // Touching endpoints: point 5 touches [1,5] and [3,7]
    r = t.query(5);
    assert(r.size() == 2);
    assert((r[0] == Interval{1, 5}));
    assert((r[1] == Interval{3, 7}));

    // Touching endpoint at 10 (right end of [8,10])
    r = t.query(10);
    assert(r.size() == 1);
    assert(r[0] == Interval{8, 10});

    // Touching endpoint at 12 (left end of [12,15])
    r = t.query(12);
    assert(r.size() == 1);
    assert(r[0] == Interval{12, 15});

    // Erase
    t.erase({1, 5});
    assert(t.size() == 3);
    r = t.query(4);
    assert(r.size() == 1);
    assert(r[0] == Interval{3, 7});

    t.erase({8, 10});
    assert(t.size() == 2);
    r = t.query(9);
    assert(r.empty());

    t.erase({3, 7});
    t.erase({12, 15});
    assert(t.empty());
    assert(t.query(5).empty());

    // Insert/erase with duplicates (same lo)
    t.insert({2, 4});
    t.insert({2, 6});
    assert(t.size() == 2);
    r = t.query(3);
    assert(r.size() == 2);
    assert((r[0] == Interval{2, 4}));
    assert((r[1] == Interval{2, 6}));
    t.erase({2, 4});
    r = t.query(3);
    assert(r.size() == 1);
    assert(r[0] == Interval{2, 6});

    // Single-element tree
    IntervalTree t2;
    t2.insert({10, 20});
    r = t2.query(15);
    assert(r.size() == 1);
    assert(r[0] == Interval{10, 20});
    r = t2.query(10);
    assert(r.size() == 1);
    r = t2.query(20);
    assert(r.size() == 1);
    r = t2.query(21);
    assert(r.empty());
    t2.erase({10, 20});
    assert(t2.empty());

    std::cout << "All tests passed." << std::endl;
    return 0;
}
