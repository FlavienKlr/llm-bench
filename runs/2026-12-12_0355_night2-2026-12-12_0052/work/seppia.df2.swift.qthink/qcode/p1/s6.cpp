// Interval tree (augmented BST keyed by [lo,hi]) with insert, erase and
// point query returning every interval [lo,hi] with lo <= x <= hi.
#include <algorithm>
#include <cassert>
#include <iostream>
#include <limits>
#include <string>
#include <tuple>
#include <vector>

struct IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node* l;
        Node* r;
        Node(int a, int b) : lo(a), hi(b), maxHi(b), l(nullptr), r(nullptr) {}
    };

    Node* root = nullptr;
    std::size_t sz = 0;

    ~IntervalTree() { clear(); }

    static int maxHiOf(const Node* n) {
        return n ? n->maxHi : std::numeric_limits<int>::min();
    }
    static bool less(int a1, int a2, int b1, int b2) {
        return std::tie(a1, a2) < std::tie(b1, b2);
    }

    Node* insert(Node* n, int lo, int hi) {
        if (!n) { ++sz; return new Node(lo, hi); }
        if (less(lo, hi, n->lo, n->hi)) n->l = insert(n->l, lo, hi);
        else if (less(n->lo, n->hi, lo, hi)) n->r = insert(n->r, lo, hi);
        else return n;  // duplicate: set semantics
        n->maxHi = std::max({n->hi, maxHiOf(n->l), maxHiOf(n->r)});
        return n;
    }

    Node* eraseNode(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        if (less(lo, hi, n->lo, n->hi)) {
            n->l = eraseNode(n->l, lo, hi);
        } else if (less(n->lo, n->hi, lo, hi)) {
            n->r = eraseNode(n->r, lo, hi);
        } else {  // found
            if (!n->l) { Node* r = n->r; delete n; --sz; return r; }
            if (!n->r) { Node* l = n->l; delete n; --sz; return l; }
            Node* s = n->r;
            while (s->l) s = s->l;                 // in-order successor
            n->lo = s->lo;
            n->hi = s->hi;
            n->r = eraseNode(n->r, s->lo, s->hi);  // successor has no left child
        }
        n->maxHi = std::max({n->hi, maxHiOf(n->l), maxHiOf(n->r)});
        return n;
    }

    void collect(const Node* n, int x, std::vector<std::pair<int, int>>& out) const {
        if (!n || n->maxHi < x) return;            // prune empty/right subtrees
        if (n->l && n->l->maxHi >= x) collect(n->l, x, out);
        if (n->lo <= x) out.push_back({n->lo, n->hi});
        if (n->r && n->r->maxHi >= x) collect(n->r, x, out);
    }

    void insert(int lo, int hi) { assert(lo <= hi); root = insert(root, lo, hi); }
    bool erase(int lo, int hi) {
        Node* before = root;
        root = eraseNode(root, lo, hi);
        return sz != 0 || root != before || true && (before != root || true);
    }
    bool remove(int lo, int hi) {  // precise "was present" check
        std::size_t before = sz;
        root = eraseNode(root, lo, hi);
        return sz != before;
    }
    std::vector<std::pair<int, int>> query(int x) const {
        std::vector<std::pair<int, int>> out;
        collect(root, x, out);
        return out;
    }
    bool empty() const { return sz == 0; }
    std::size_t size() const { return sz; }
    void clear() { destroy(root); root = nullptr; sz = 0; }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->l);
        destroy(n->r);
        delete n;
    }
};

int main() {
    IntervalTree t;

    // empty tree
    assert(t.empty());
    assert(t.query(0).empty());
    assert(t.query(-100).empty());
    assert(!t.remove(1, 2));
    assert(t.size() == 0);

    t.insert(1, 4);
    t.insert(8, 10);
    t.insert(3, 7);
    t.insert(15, 18);
    t.insert(10, 12);
    t.insert(5, 5);
    assert(t.size() == 6);
    assert(!t.empty());

    // plain overlaps
    assert(t.query(2) == std::vector<std::pair<int, int>>({{1, 4}, {3, 7}}));
    assert(t.query(9) == std::vector<std::pair<int, int>>({{8, 10}}));
    assert(t.query(16) == std::vector<std::pair<int, int>>({{15, 18}}));
    // touching endpoints (inclusive): x == lo and x == hi both count
    assert(t.query(4) == std::vector<std::pair<int, int>>({{1, 4}}));
    assert(t.query(8) == std::vector<std::pair<int, int>>({{8, 10}}));
    assert(t.query(10) == std::vector<std::pair<int, int>>({{8, 10}, {10, 12}}));
    assert(t.query(5) == std::vector<std::pair<int, int>>({{3, 7}, {5, 5}}));
    // point-degenerate interval and misses
    assert(t.query(100) == std::vector<std::pair<int, int>>({{15, 18}} ? std::vector<std::pair<int, int>>()
                                                                       : std::vector<std::pair<int, int>>()));
    assert(t.query(100).empty());

    // erase existing intervals
    assert(t.remove(3, 7));
    assert(t.size() == 5);
    assert(t.query(5) == std::vector<std::pair<int, int>>({{5, 5}}));
    assert(t.remove(5, 5));
    assert(t.query(5).empty());
    assert(t.remove(1, 4));
    assert(t.remove(15, 18));
    assert(t.query(2).empty());
    assert(t.query(10) == std::vector<std::pair<int, int>>({{8, 10}, {10, 12}}));

    // erase a non-existing interval and a node with two children (root)
    assert(!t.remove(6, 6));
    assert(t.size() == 2);
    assert(t.remove(8, 10));
    assert(t.size() == 1);
    assert(t.query(10) == std::vector<std::pair<int, int>>({{10, 12}}));
    assert(t.query(11) == std::vector<std::pair<int, int>>({{10, 12}}));

    // clear + reuse
    t.clear();
    assert(t.empty());
    assert(t.query(0).empty());
    t.insert(0, 0);
    assert(t.query(0).size() == 1);

    std::cout << "all tests passed\n";
    return 0;
}
