#include <vector>
#include <algorithm>
#include <cassert>
#include <iostream>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    Interval iv;
    int maxHi;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;
    int updateMax(Node* n) {
        int m = n->iv.hi;
        if (n->left)  m = std::max(m, n->left->maxHi);
        if (n->right) m = std::max(m, n->right->maxHi);
        return n->maxHi = m;
    }
    Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv.lo <= n->iv.lo) {
            n->left = insert(n->left, iv);
        } else {
            n->right = insert(n->right, iv);
        }
        updateMax(n);
        return n;
    }
    void collect(Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (n->maxHi < pt) return;
        collect(n->left, pt, out);
        if (n->iv.lo <= pt && pt <= n->iv.hi) out.push_back(n->iv);
        collect(n->right, pt, out);
    }
    Node* erase(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (!(iv.lo == n->iv.lo && iv.hi == n->iv.hi && !n->left && !n->right)) {
            // just match on endpoints
        }
        if (iv.lo < n->iv.lo) {
            n->left = erase(n->left, iv);
        } else if (iv.lo > n->iv.lo) {
            n->right = erase(n->right, iv);
        } else {
            // found node with matching lo
            if (iv.hi == n->iv.hi) {
                if (!n->left) { Node* r = n->right; delete n; return r; }
                if (!n->right) { Node* l = n->left; delete n; return l; }
                // find in-order successor
                Node* succ = n->right;
                while (succ->left) succ = succ->left;
                n->iv = succ->iv;
                n->right = erase(n->right, succ->iv);
            } else {
                n->right = erase(n->right, iv);
            }
        }
        if (n) updateMax(n);
        return n;
    }
    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }
    void insert(const Interval& iv) { root = insert(root, iv); }
    void erase(const Interval& iv) { root = erase(root, iv); }
    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        collect(root, pt, out);
        return out;
    }
    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());

    // Basic overlaps
    t.insert({1, 5});
    t.insert({2, 8});
    t.insert({6, 10});
    t.insert({12, 15});
    assert(!t.empty());

    auto res = t.query(3);
    assert(res.size() == 2); // [1,5] and [2,8]

    res = t.query(7);
    assert(res.size() == 2); // [2,8] and [6,10]

    res = t.query(1);
    assert(res.size() == 1); // [1,5]

    res = t.query(13);
    assert(res.size() == 1); // [12,15]

    // Point not covered
    res = t.query(0);
    assert(res.empty());
    res = t.query(11);
    assert(res.empty());

    // Touching endpoints (closed intervals: point on boundary counts)
    t.insert({10, 10});
    res = t.query(10); // [6,10] and [10,10]
    assert(res.size() == 2);

    // Erase
    t.erase({10, 10});
    res = t.query(10);
    assert(res.size() == 1); // only [6,10]

    t.erase({6, 10});
    res = t.query(7);
    assert(res.size() == 1); // only [2,8]

    t.erase({1, 5});
    t.erase({2, 8});
    t.erase({12, 15});
    assert(t.empty());
    assert(t.query(5).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
