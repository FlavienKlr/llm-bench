#include <algorithm>
#include <cassert>
#include <climits>
#include <iostream>
#include <utility>
#include <vector>

using IV = std::vector<std::pair<int, int>>;  // stored intervals [lo, hi]

// Augmented BST interval tree. Each node stores an interval plus the maximum
// "hi" of its subtree, so point queries can prune whole subtrees.
struct IntervalTree {
    struct Node {
        int lo, hi, mx;            // mx = max hi in subtree rooted here
        Node *l, *r;
    };

    Node* root = nullptr;
    int sz = 0;

    IntervalTree() = default;
    ~IntervalTree() { destroy(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    int  size()  const { return sz; }
    bool empty() const { return sz == 0; }

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root = ins(root, lo, hi);
    }

    bool erase(int lo, int hi) {           // removes one copy, if present
        const int before = sz;
        root = er(root, lo, hi);
        return sz < before;
    }

    IV query(int p) const {                // every [l,h] with l <= p <= h
        IV out;
        qrec(root, p, out);
        return out;
    }

private:
    static int  mxOf(const Node* n) { return n ? n->mx : INT_MIN; }
    static Node* minNode(Node* n)   { while (n->l) n = n->l; return n; }
    static bool less(int a1, int a2, int b1, int b2) {
        return a1 < b1 || (a1 == b1 && a2 < b2);    // lexicographic
    }
    static void fixUp(Node* n) {
        n->mx = std::max(n->hi, std::max(mxOf(n->l), mxOf(n->r)));
    }
    static void destroy(Node* n) {
        if (n) { destroy(n->l); destroy(n->r); delete n; }
    }

    Node* ins(Node* n, int lo, int hi) {
        if (!n) { ++sz; return new Node{lo, hi, hi, nullptr, nullptr}; }
        if (less(lo, hi, n->lo, n->hi)) n->l = ins(n->l, lo, hi);
        else n->r = ins(n->r, lo, hi);   // duplicates go right
        fixUp(n);
        return n;
    }

    Node* er(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        if (n->lo == lo && n->hi == hi) {
            if (!n->l)      { Node* r = n->r; delete n; --sz; return r; }
            else if (!n->r) { Node* l = n->l; delete n; --sz; return l; }
            Node* s = minNode(n->r);     // two children: splice in successor
            n->lo = s->lo;
            n->hi = s->hi;
            n->r = er(n->r, s->lo, s->hi);
        } else if (less(lo, hi, n->lo, n->hi)) {
            n->l = er(n->l, lo, hi);
        } else {
            n->r = er(n->r, lo, hi);
        }
        fixUp(n);
        return n;
    }

    void qrec(const Node* n, int p, IV& out) const {
        if (!n) return;
        if (n->lo > p) {                         // overlaps only possible left
            if (mxOf(n->l) >= p) qrec(n->l, p, out);
            return;
        }
        if (mxOf(n->l) >= p) qrec(n->l, p, out);
        if (n->hi >= p) out.push_back({n->lo, n->hi});   // overlaps p
        if (mxOf(n->r) >= p) qrec(n->r, p, out);
    }
};

int main() {
    IntervalTree t;

    // ---- empty tree ----
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(42).empty());
    assert(!t.erase(1, 5));

    // ---- overlaps ----
    t.insert(5, 10);
    t.insert(1, 3);
    t.insert(3, 8);
    t.insert(12, 20);
    t.insert(5, 10);   // exact duplicate
    assert(t.size() == 5);

    auto q = t.query(7);                       // interior point
    std::sort(q.begin(), q.end());
    IV want{{3, 8}, {5, 10}, {5, 10}};
    assert(q == want);

    q = t.query(2);                            // only [1,3]
    assert(q == IV{{1, 3}});

    // ---- touching endpoints (closed intervals) ----
    q = t.query(3);                            // low endpoint touch
    std::sort(q.begin(), q.end());
    assert(q == (IV{{1, 3}, {3, 8}}));

    q = t.query(10);                           // high endpoint touch
    std::sort(q.begin(), q.end());
    assert(q == (IV{{5, 10}, {5, 10}}));

    // ---- gaps / outside ----
    assert(t.query(0).empty());
    assert(t.query(11).empty());               // between [5,10] and [12,20]
    assert(t.query(21).empty());

    // ---- erase ----
    assert(t.erase(3, 8));                     // existing interval
    assert(t.size() == 4);
    assert(!t.erase(3, 8));                    // already removed
    assert(t.query(4).empty());                // [3,8] gone, subtree maxes fixed

    assert(t.erase(5, 10));                    // remove one duplicate
    q = t.query(7);
    assert(q == IV{{5, 10}});

    assert(t.erase(1, 3));
    assert(t.erase(12, 20));                   // node with a child subtree
    assert(t.size() == 1);
    q = t.query(9);
    assert(q == IV{{5, 10}});

    assert(t.erase(5, 10));                    // erase the last node
    assert(t.empty());
    assert(t.query(7).empty());

    // ---- bulk insert / partial erase ----
    for (int i = 0; i < 50; ++i) t.insert(i, i + 5);
    assert(t.size() == 50);
    q = t.query(25);                           // i in [20,25] -> 6 hits
    assert((int)q.size() == 6);
    for (int i = 0; i < 50; i += 2) assert(t.erase(i, i + 5));
    assert(t.size() == 25);
    q = t.query(25);                           // odd i in [20,25]: 21,23,25
    assert((int)q.size() == 3);
    for (int i = 1; i < 50; i += 2) assert(t.erase(i, i + 5));
    assert(t.empty());

    std::cout << "All tests passed\n";
    return 0;
}
