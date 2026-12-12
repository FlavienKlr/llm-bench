// Simple augmented BST interval tree: insert, erase, query(point).
// An interval [lo, hi] overlaps point x iff lo <= x <= hi (endpoints inclusive).
#include <cassert>
#include <vector>
#include <iostream>

struct Interval {
    long lo, hi;
};
inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}
inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}

class IntervalTree {
    struct Node {
        Interval iv;
        long max;  // max hi in this subtree
        Node* l = nullptr;
        Node* r = nullptr;
        explicit Node(Interval i) : iv(i), max(i.hi) {}
    };

public:
    ~IntervalTree() { clear(root_); }
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) { root_ = ins(root_, iv); }

    // Returns true if an identical interval was found and removed.
    bool erase(Interval iv) {
        bool found = contains(root_, iv);
        if (found) root_ = erase_(root_, iv);
        return found;
    }

    // All stored intervals overlapping point x, order unspecified.
    std::vector<Interval> query(long x) const {
        std::vector<Interval> out;
        queryRec(root_, x, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }
    std::size_t size() const { return sz_; }

private:
    Node* root_ = nullptr;
    std::size_t sz_ = 0;

    static long mx(long a, long b) { return a > b ? a : b; }

    static Node* upd(Node* n) {
        n->max = n->iv.hi;
        if (n->l) n->max = mx(n->max, n->l->max);
        if (n->r) n->max = mx(n->max, n->r->max);
        return n;
    }

    static Node* ins(Node* n, Interval iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->l = ins(n->l, iv);
        else n->r = ins(n->r, iv);
        return upd(n);
    }

    static bool contains(Node* n, Interval iv) {
        while (n) {
            if (n->iv == iv) return true;
            n = (iv < n->iv) ? n->l : n->r;
        }
        return false;
    }

    static Node* minNode(Node* n) {
        while (n->l) n = n->l;
        return n;
    }

    static Node* erase_(Node* n, Interval iv) {
        if (!n) return nullptr;
        if (iv == n->iv) {
            if (!n->l) { Node* r = n->r; delete n; return r; }
            if (!n->r) { Node* l = n->l; delete n; return l; }
            Node* s = minNode(n->r);
            n->iv = s->iv;
            n->r = erase_(n->r, s->iv);
            return upd(n);
        }
        if (iv < n->iv) n->l = erase_(n->l, iv);
        else n->r = erase_(n->r, iv);
        return upd(n);
    }

    static void queryRec(Node* n, long x, std::vector<Interval>& out) {
        if (!n) return;
        if (n->max < x) return;             // nothing below can reach x
        if (x < n->iv.lo) { queryRec(n->l, x, out); return; }  // right subtree too far
        if (x <= n->iv.hi) out.push_back(n->iv);
        queryRec(n->l, x, out);
        queryRec(n->r, x, out);
    }

    static void clear(Node* n) {
        if (!n) return;
        clear(n->l); clear(n->r); delete n;
    }
};

int main() {
    // Empty tree.
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(t.query(-5).empty());
    assert(!t.erase({3, 4}));
    assert(t.empty());

    // Overlaps and endpoint touching.
    t.insert({1, 5});
    t.insert({5, 9});
    t.insert({7, 7});
    t.insert({-10, -3});
    t.insert({5, 5});
    assert(!t.empty());
    assert(t.size() == 5);

    auto at = [&](long x) {
        auto v = t.query(x);
        for (Interval iv : v) assert(iv.lo <= x && x <= iv.hi);
        return v;
    };
    assert(at(-10).size() == 1);   // left endpoint of [-10,-3]
    assert(at(-3).size() == 1);    // right endpoint of [-10,-3]
    assert(at(-4).size() == 1);
    assert(at(0).empty());         // gap between -3 and 1
    assert(at(1).size() == 1);     // [1,5]
    assert(at(5).size() == 3);     // [1,5],[5,9],[5,5] -- touching endpoints count
    assert(at(7).size() == 2);     // [5,9],[7,7]
    assert(at(9).size() == 1);
    assert(at(100).empty());
    assert(at(-1000).empty());

    // Duplicate insert is allowed (multiset-like), size grows.
    t.insert({7, 7});
    assert(t.size() == 6);
    assert(t.query(7).size() == 3);

    // Erase.
    assert(t.erase({1, 5}));
    assert(t.size() == 5);
    assert(t.query(1).empty());
    assert(t.query(5).size() == 2);  // [5,9],[5,5]
    assert(!t.erase({1, 5}));        // already gone
    assert(t.erase({7, 7}));
    assert(t.query(7).size() == 1);  // [5,9]
    assert(t.erase({5, 9}));
    assert(t.erase({5, 5}));
    assert(t.erase({-10, -3}));
    assert(t.size() == 1);
    assert(t.query(-3).size() == 1);

    // Erase everything -> empty tree behaves again.
    assert(t.erase({-10, -3}));
    assert(t.empty());
    assert(t.query(0).empty());

    // Larger random-ish sanity check against brute force.
    IntervalTree big;
    std::vector<Interval> all;
    long seed = 12345;
    for (int i = 0; i < 200; ++i) {
        seed = seed * 1103515245 % 2147483648;
        long a = seed % 50;
        seed = seed * 1103515245 % 2147483648;
        long b = a + seed % 20;
        big.insert({a, b});
        all.push_back({a, b});
    }
    for (long x = -1; x <= 80; ++x) {
        long expect = 0;
        for (Interval iv : all) if (iv.lo <= x && x <= iv.hi) ++expect;
        assert((long)big.query(x).size() == expect);
    }
    for (std::size_t i = 0; i < all.size(); ++i)
        assert(big.erase(all[i]));
    assert(big.empty());
    assert(big.query(10).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
