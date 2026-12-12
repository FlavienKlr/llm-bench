// Interval tree: insert, erase, and query (all intervals containing a point).
// Intervals are closed [lo, hi]; a point p overlaps [lo, hi] iff lo <= p <= hi,
// so touching an endpoint counts as overlap. C++17, assert-based tests in main().
#include <algorithm>
#include <cassert>
#include <climits>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

static bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}
// Total order used by the BST: by lo, then by hi. Equal intervals may repeat.
static bool less(const Interval& a, const Interval& b) {
    return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}

class IntervalTree {
    struct Node {
        Interval iv;
        int maxEnd;  // maximum hi over the subtree rooted here
        Node *l = nullptr, *r = nullptr;
        explicit Node(Interval i) : iv(i), maxEnd(i.hi) {}
    };
    Node* root_ = nullptr;
    size_t size_ = 0;

    static int subtreeMax(const Node* n) { return n ? n->maxEnd : INT_MIN; }

    static bool contains(Node* t, const Interval& iv) {
        while (t) {
            if (!less(iv, t->iv) && !less(t->iv, iv)) return true;
            t = less(iv, t->iv) ? t->l : t->r;
        }
        return false;
    }

    static void collect(const Node* t, int p, std::vector<Interval>& out) {
        if (!t || t->maxEnd < p) return;  // no interval here reaches p
        collect(t->l, p, out);
        if (t->iv.lo <= p && p <= t->iv.hi) out.push_back(t->iv);
        if (t->iv.lo <= p) collect(t->r, p, out);  // right subtree has lo >= t->iv.lo
    }

    Node* eraseRec(Node* t, const Interval& iv) {
        if (!t) return nullptr;
        if (less(iv, t->iv))      t->l = eraseRec(t->l, iv);
        else if (less(t->iv, iv)) t->r = eraseRec(t->r, iv);
        else if (!t->l) { Node* r = t->r; delete t; return r; }
        else if (!t->r) { Node* l = t->l; delete t; return l; }
        else {
            Node* s = t->r;  // in-order successor: min of right subtree
            while (s->l) s = s->l;
            t->iv = s->iv;
            t->r = eraseRec(t->r, s->iv);
        }
        t->maxEnd = std::max({t->iv.hi, subtreeMax(t->l), subtreeMax(t->r)});
        return t;
    }

    static void freeTree(Node* t) {
        if (!t) return;
        freeTree(t->l);
        freeTree(t->r);
        delete t;
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { freeTree(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    void insert(Interval iv) {
        assert(iv.lo <= iv.hi);
        Node** cur = &root_;
        while (*cur) {
            Node* n = *cur;
            n->maxEnd = std::max(n->maxEnd, iv.hi);
            cur = less(iv, n->iv) ? &n->l : &n->r;
        }
        *cur = new Node(iv);
        ++size_;
    }

    // Removes one stored copy; returns false if iv is absent.
    bool erase(Interval iv) {
        if (!contains(root_, iv)) return false;
        root_ = eraseRec(root_, iv);
        --size_;
        return true;
    }

    // Every stored interval containing the point p (closed endpoints).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }

    void clear() { freeTree(root_); root_ = nullptr; size_ = 0; }
};

static bool has(const std::vector<Interval>& v, int lo, int hi) {
    for (const Interval& it : v)
        if (it == Interval{lo, hi}) return true;
    return false;
}

int main() {
    // ---------- empty tree ----------
    {
        IntervalTree t;
        assert(t.empty() && t.size() == 0);
        assert(t.query(0).empty() && t.query(1000).empty());
        assert(!t.erase({7, 9}));  // erase from empty is a no-op
        t.insert({3, 7});
        assert(!t.empty() && t.size() == 1);
        auto r = t.query(3);       // touches lo
        assert(r.size() == 1 && has(r, 3, 7));
        r = t.query(7);            // touches hi
        assert(r.size() == 1 && has(r, 3, 7));
    }

    IntervalTree t;
    for (Interval iv : {Interval{1, 4}, Interval{10, 20}, Interval{5, 8},
                        Interval{12, 12}, Interval{15, 30}, Interval{5, 6},
                        Interval{100, 100}})
        t.insert(iv);
    assert(t.size() == 7);

    // ---------- strict overlaps ----------
    {
        auto r = t.query(6);  // inside [5,8] and [5,6]
        assert(r.size() == 2 && has(r, 5, 8) && has(r, 5, 6));
        r = t.query(15);      // inside [10,20] and [15,30]
        assert(r.size() == 2 && has(r, 10, 20) && has(r, 15, 30));
        r = t.query(2);
        assert(r.size() == 1 && has(r, 1, 4));
    }

    // ---------- touching endpoints count as overlap ----------
    {
        auto r = t.query(4);   // hi endpoint of [1,4]
        assert(r.size() == 1 && has(r, 1, 4));
        r = t.query(5);        // lo endpoints of [5,8] and [5,6]
        assert(r.size() == 2 && has(r, 5, 8) && has(r, 5, 6));
        r = t.query(30);       // hi endpoint of [15,30]
        assert(r.size() == 1 && has(r, 15, 30));
        r = t.query(12);       // degenerate [12,12], plus inside [10,20]
        assert(r.size() == 2 && has(r, 12, 12) && has(r, 10, 20));
        r = t.query(100);      // degenerate [100,100]
        assert(r.size() == 1 && has(r, 100, 100));
    }

    // ---------- points with no overlap ----------
    assert(t.query(0).empty());
    assert(t.query(9).empty());   // gap between [5,8] and [10,20]
    assert(t.query(99).empty());
    assert(t.query(1000).empty());

    // ---------- erase ----------
    assert(t.erase({5, 8}));
    assert(!t.erase({5, 8}));     // second erase finds nothing
    assert(t.size() == 6);
    {
        auto r = t.query(6);      // [5,8] gone, only [5,6] remains near 6
        assert(r.size() == 1 && has(r, 5, 6));
    }
    assert(t.erase({1, 4}));      // erase the root (two children)
    assert(t.query(2).empty());
    assert(t.erase({12, 12}));    // erase a node with a single child
    {
        auto r = t.query(12);
        assert(r.size() == 1 && has(r, 10, 20));
    }
    assert(t.erase({10, 20}));
    assert(t.erase({15, 30}));
    assert(t.erase({5, 6}));
    assert(t.erase({100, 100}));
    assert(t.empty());
    assert(t.query(15).empty() && t.query(0).empty());
    assert(!t.erase({1, 1}));

    // ---------- duplicates ----------
    t.insert({2, 3});
    t.insert({2, 3});
    assert(t.size() == 2);
    assert(t.query(2).size() == 2 && t.query(3).size() == 2);
    assert(t.erase({2, 3}));
    assert(t.size() == 1 && t.query(3).size() == 1);
    t.clear();
    assert(t.empty() && t.query(3).empty() && !t.erase({2, 3}));

    std::cout << "All tests passed.\n";
    return 0;
}
