#include <cassert>
#include <algorithm>
#include <iostream>
#include <vector>

struct Interval {
    long long lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    struct Node {
        long long lo, hi, maxHi;
        Node* left; Node* right;
        Node(long long l, long long h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };
    Node* root = nullptr;
    size_t cnt = 0;

    static long long computeMax(Node* n) {
        long long m = n->hi;
        if (n->left)  m = std::max(m, n->left->maxHi);
        if (n->right) m = std::max(m, n->right->maxHi);
        return m;
    }
    Node* insert(Node* node, Interval iv) {
        if (!node) return new Node(iv.lo, iv.hi);
        if (iv.lo < node->lo) node->left = insert(node->left, iv);
        else                  node->right = insert(node->right, iv);
        node->maxHi = std::max(node->maxHi, iv.hi);
        return node;
    }
    void query(Node* node, long long p, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxHi < p) return;                 // prune subtree
        if (node->lo > p) { query(node->left, p, out); return; } // right all low>p
        query(node->left, p, out);
        if (node->lo <= p && p <= node->hi) out.push_back({node->lo, node->hi});
        query(node->right, p, out);
    }
    Node* erase(Node* node, Interval iv, bool& found) {
        if (!node) return nullptr;
        if (iv.lo < node->lo)      node->left  = erase(node->left, iv, found);
        else if (node->lo < iv.lo) node->right = erase(node->right, iv, found);
        else if (node->hi == iv.hi) {
            found = true;
            if (!node->left)  { Node* r = node->right; delete node; return r; }
            if (!node->right) { Node* l = node->left;  delete node; return l; }
            Node* s = node->right; while (s->left) s = s->left;
            node->lo = s->lo; node->hi = s->hi;
            node->right = erase(node->right, {s->lo, s->hi}, found);
        } else node->right = erase(node->right, iv, found);
        node->maxHi = computeMax(node);
        return node;
    }
    void clear(Node* n) { if (!n) return; clear(n->left); clear(n->right); delete n; }

public:
    IntervalTree() = default;
    ~IntervalTree() { clear(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) { root = insert(root, iv); ++cnt; }
    bool erase(Interval iv) { bool f = false; root = erase(root, iv, f); if (f) --cnt; return f; }
    std::vector<Interval> query(long long p) const { std::vector<Interval> o; query(root, p, o); return o; }
    bool empty() const { return root == nullptr; }
    size_t size() const { return cnt; }
};

int main() {
    // empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        assert(t.query(0).empty());
        assert(!t.erase({3, 7}));
    }
    // overlaps
    {
        IntervalTree t;
        t.insert({1, 5}); t.insert({2, 8}); t.insert({10, 12}); t.insert({14, 20});
        assert(!t.empty()); assert(t.size() == 4);
        assert(t.query(3).size() == 2);          // [1,5],[2,8]
        auto r = t.query(11);
        assert(r.size() == 1 && r[0] == Interval{10, 12});
        assert(t.query(100).empty());
    }
    // touching endpoints (closed intervals: endpoint counts as overlap)
    {
        IntervalTree t;
        t.insert({1, 5}); t.insert({6, 9});
        auto a = t.query(5); assert(a.size() == 1 && a[0] == Interval{1, 5});
        auto b = t.query(6); assert(b.size() == 1 && b[0] == Interval{6, 9});
        assert(t.query(20).empty());
    }
    // erase
    {
        IntervalTree t;
        t.insert({1, 5}); t.insert({2, 8}); t.insert({10, 12});
        assert(t.size() == 3);
        assert(t.erase({2, 8}));  assert(t.size() == 2);
        auto r = t.query(3); assert(r.size() == 1 && r[0] == Interval{1, 5});
        assert(!t.erase({100, 200}));           // not present
        assert(t.erase({1, 5}));  assert(t.size() == 1);
        assert(t.query(3).empty());
    }
    std::cout << "All tests passed\n";
    return 0;
}
