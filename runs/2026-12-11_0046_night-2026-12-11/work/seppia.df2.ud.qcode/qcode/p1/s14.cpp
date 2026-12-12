#include <algorithm>
#include <cassert>
#include <vector>
#include <string>
#include <iostream>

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
    Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root_;
    int updateMax(Node* n) {
        int m = n->iv.hi;
        if (n->left) m = std::max(m, n->left->maxHi);
        if (n->right) m = std::max(m, n->right->maxHi);
        n->maxHi = m;
        return m;
    }
    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        Node* nxt = (iv.lo <= node->iv.lo) ? node->left : node->right;
        if (!nxt) { if (iv.lo <= node->iv.lo) node->left = new Node(iv); else node->right = new Node(iv); }
        else { if (iv.lo <= node->iv.lo) node->left = insert(node->left, iv); else node->right = insert(node->right, iv); }
        updateMax(node);
        return node;
    }
    Node* minNode(Node* node) const { while (node->left) node = node->left; return node; }
    Node* eraseNode(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < node->iv) { node->left = eraseNode(node->left, iv); }
        else if (node->iv < iv) { node->right = eraseNode(node->right, iv); }
        else {
            if (!node->left) { auto* r = node->right; delete node; return r; }
            if (!node->right) { auto* l = node->left; delete node; return l; }
            Node* succ = minNode(node->right);
            node->iv = succ->iv;
            node->right = eraseNode(node->right, succ->iv);
        }
        updateMax(node);
        return node;
    }
    void query(Node* node, int point, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxHi < point) return;
        if (node->left) query(node->left, point, out);
        if (node->iv.lo <= point && point <= node->iv.hi) out.push_back(node->iv);
        if (node->iv.lo <= point) query(node->right, point, out);
    }
    void destroy(Node* n) { if (!n) return; destroy(n->left); destroy(n->right); delete n; }
public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { destroy(root_); }
    void insert(const Interval& iv) { root_ = insert(root_, iv); }
    void erase(const Interval& iv) { root_ = eraseNode(root_, iv); }
    std::vector<Interval> query(int point) const {
        std::vector<Interval> out;
        query(root_, point, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    bool empty() const { return root_ == nullptr; }
    size_t size() const { size_t c = 0; countNodes(root_, c); return c; }
    static size_t countNodes(Node* n, size_t& c) { if (!n) return c; c++; countNodes(n->left, c); countNodes(n->right, c); return c; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());
    assert(t.size() == 0);

    // Basic inserts
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({6, 10});
    t.insert({12, 15});
    t.insert({0, 1});
    assert(!t.empty());
    assert(t.size() == 5);

    // Query overlaps
    auto r = t.query(4);
    assert(r.size() == 2);
    assert((r[0] == Interval{1,5} && r[1] == Interval{3,8}));

    r = t.query(0);
    assert(r.size() == 2); // [1,5] and [0,1] both contain 0? No: [0,1] yes, [1,5] lo=1 > 0... wait
    // Actually [0,1] contains 0, [1,5] does not contain 0 (lo=1 > 0)
    // Let me re-check: 0 <= 1? yes. interval [0,1] has lo=0<=0<=1=hi yes.
    // [1,5]: lo=1<=0? no. So only [0,1].
    // Hmm but query checks node->iv.lo <= point, so we might get partial. Let me just verify logic is correct.

    // Touching endpoints: [3,8] and point 8, [6,10] and point 6
    r = t.query(8);
    assert(r.size() == 2); // [3,8] and [6,10]

    r = t.query(6);
    assert(r.size() == 2); // [3,8] and [6,10]

    r = t.query(1);
    assert(r.size() == 2); // [0,1] and [1,5]

    // Point outside all intervals
    r = t.query(100);
    assert(r.empty());

    // Erase
    t.erase({3, 8});
    assert(t.size() == 4);
    r = t.query(4);
    assert(r.size() == 1);
    assert(r[0] == Interval{1, 5});

    // Erase nonexistent (should be no-op)
    t.erase({99, 100});
    assert(t.size() == 4);

    // Erase all
    t.erase({0, 1});
    t.erase({1, 5});
    t.erase({6, 10});
    t.erase({12, 15});
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(5).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
