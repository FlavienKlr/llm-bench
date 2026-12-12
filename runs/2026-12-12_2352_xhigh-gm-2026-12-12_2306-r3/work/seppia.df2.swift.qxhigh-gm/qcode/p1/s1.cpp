#include <algorithm>
#include <cassert>
#include <cstdio>
#include <vector>

struct Interval {
    int lo, hi;
};

bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}

// Interval tree: BST keyed lexicographically by (lo, hi), augmented with the
// maximum hi endpoint in each subtree. Closed intervals; a point p overlaps
// [lo, hi] iff lo <= p <= hi (touching endpoints count).
class IntervalTree {
public:
    ~IntervalTree() { destroy(root); }

    void insert(int lo, int hi) { insert(root, lo, hi); }  // duplicates ignored
    bool erase(int lo, int hi) {                           // true iff removed
        erased = false;
        root = eraseNode(root, lo, hi);
        return erased;
    }
    // All intervals containing point p, sorted lexicographically by (lo, hi).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root, p, out);
        return out;
    }
    bool empty() const { return root == nullptr; }

private:
    struct Node {
        int lo, hi, maxHi;
        Node *l, *r;
        Node(int a, int b) : lo(a), hi(b), maxHi(b), l(nullptr), r(nullptr) {}
    };
    Node* root = nullptr;
    bool erased = false;

    static int cmp(const Node& n, int lo, int hi) {
        if (n.lo != lo) return n.lo < lo ? -1 : 1;
        if (n.hi != hi) return n.hi < hi ? -1 : 1;
        return 0;
    }
    static int subtreeMaxHi(const Node* n) {
        int m = n->maxHi;
        if (n->l && n->l->maxHi > m) m = n->l->maxHi;
        if (n->r && n->r->maxHi > m) m = n->r->maxHi;
        return m;
    }
    static void refresh(Node* n) { n->maxHi = subtreeMaxHi(n); }

    static void insert(Node*& n, int lo, int hi) {
        if (!n) { n = new Node(lo, hi); return; }
        int c = cmp(*n, lo, hi);
        if (c < 0) insert(n->l, lo, hi);
        else if (c > 0) insert(n->r, lo, hi);  // c == 0: duplicate, ignore
        refresh(n);
    }

    static void collect(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHi < p) return;             // no hi in subtree reaches p
        collect(n->l, p, out);
        if (n->lo <= p && p <= n->hi) out.push_back({n->lo, n->hi});
        if (n->lo <= p) collect(n->r, p, out);     // right subtree has lo >= n->lo
    }

    Node* eraseNode(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        int c = cmp(*n, lo, hi);
        if (c < 0)       n->l = eraseNode(n->l, lo, hi);
        else if (c > 0)  n->r = eraseNode(n->r, lo, hi);
        else {
            erased = true;
            if (!n->l) { Node* t = n->r; delete n; return t; }
            if (!n->r) { Node* t = n->l; delete n; return t; }
            Node* s = n->r;                        // two children: promote successor
            while (s->l) s = s->l;
            n->lo = s->lo; n->hi = s->hi;
            n->r = eraseNode(n->r, s->lo, s->hi);
        }
        refresh(n);
        return n;
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->l);
        destroy(n->r);
        delete n;
    }
};

int main() {
    // Empty tree.
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(!t.erase(1, 2));
        t.insert(4, 4);
        assert(t.query(4) == std::vector<Interval>{{4, 4}});
        assert(t.erase(4, 4));
        assert(t.empty());
    }

    IntervalTree t;
    for (Interval iv : {Interval{1, 5}, Interval{2, 3}, Interval{3, 3}, Interval{6, 9},
                        Interval{8, 10}, Interval{0, 1}, Interval{5, 5}})
        t.insert(iv.lo, iv.hi);

    // Overlaps strictly inside.
    assert(t.query(3) == std::vector<Interval>{{1, 5}, {2, 3}, {3, 3}});

    // Touching endpoints: p == lo or p == hi counts as overlap.
    assert(t.query(5) == std::vector<Interval>{{1, 5}, {5, 5}});
    assert(t.query(0) == std::vector<Interval>{{0, 1}});
    assert(t.query(8) == std::vector<Interval>{{6, 9}, {8, 10}});

    // Nothing outside all intervals.
    assert(t.query(-1).empty());
    assert(t.query(11).empty());

    // Erase a leaf, then a two-child node (successor is promoted).
    assert(t.erase(2, 3));
    assert(!t.erase(2, 3));                                   // second erase fails
    assert(t.query(3) == std::vector<Interval>{{1, 5}, {3, 3}});
    assert(t.erase(6, 9));
    assert(t.query(9) == std::vector<Interval>{{8, 10}});
    assert(t.query(7).empty());

    // Reinsert after erase.
    t.insert(6, 9);
    assert(t.query(8) == std::vector<Interval>{{6, 9}, {8, 10}});
    assert(t.query(10) == std::vector<Interval>{{8, 10}});    // touches hi endpoint

    // Erase the root, then drain the rest.
    assert(t.erase(1, 5));
    assert(t.query(1) == std::vector<Interval>{{0, 1}});
    assert(t.erase(0, 1)); assert(t.erase(3, 3)); assert(t.erase(5, 5));
    assert(t.erase(8, 10)); assert(t.erase(6, 9));
    assert(t.empty());
    assert(t.query(0).empty());

    // Duplicate inserts are ignored.
    t.insert(2, 7); t.insert(2, 7);
    assert(t.query(7) == std::vector<Interval>{{2, 7}});
    assert(t.erase(2, 7));

    std::puts("all tests passed");
    return 0;
}
