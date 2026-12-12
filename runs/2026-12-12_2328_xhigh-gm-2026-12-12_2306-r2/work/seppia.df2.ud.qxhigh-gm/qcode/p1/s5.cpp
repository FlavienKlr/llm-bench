#include <cassert>
#include <algorithm>
#include <climits>
#include <cstddef>
#include <vector>

// Closed intervals [lo, hi]; touching endpoints count as overlapping.
struct Interval { int lo, hi; };
inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}
inline bool operator==(const Interval& a, const Interval& b) {
    return !(a < b) && !(b < a);
}

namespace {
struct Node {
    Interval iv;
    int maxEnd;              // max hi over the whole subtree
    Node *l, *r;
    explicit Node(const Interval& i) : iv(i), maxEnd(i.hi), l(nullptr), r(nullptr) {}
};
}  // namespace

// Augmented BST (key = (lo, hi)); each node caches the max hi of its subtree.
class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool insert(const Interval& iv) {            // false if exact duplicate
        if (!insertRec(root_, iv)) return false;
        ++size_;
        return true;
    }
    bool erase(const Interval& iv) {             // false if not found
        if (!eraseRec(root_, iv)) return false;
        --size_;
        return true;
    }
    std::vector<Interval> query(int p) const {   // every interval with lo <= p <= hi
        std::vector<Interval> out;
        queryRec(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }

private:
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static int maxOf(const Node* n) { return n ? n->maxEnd : INT_MIN; }
    static void pull(Node* n) {
        n->maxEnd = std::max(n->iv.hi, std::max(maxOf(n->l), maxOf(n->r)));
    }
    static void destroy(Node* x) {
        if (x) { destroy(x->l); destroy(x->r); delete x; }
    }

    bool insertRec(Node*& x, const Interval& iv) {
        if (!x) { x = new Node(iv); return true; }
        if (iv == x->iv) return false;
        Node*& c = (x->iv < iv) ? x->r : x->l;
        if (insertRec(c, iv)) pull(x);
        return true;
    }

    bool eraseRec(Node*& x, const Interval& iv) {
        if (!x) return false;
        if (iv < x->iv) { bool h = eraseRec(x->l, iv); if (h) pull(x); return h; }
        if (x->iv < iv) { bool h = eraseRec(x->r, iv); if (h) pull(x); return h; }
        Node* dead = x;
        if (!x->l)      x = x->r;
        else if (!x->r) x = x->l;
        else {                                    // two children: splice via successor
            Node* s = x->r;
            while (s->l) s = s->l;
            x->iv = s->iv;
            eraseRec(x->r, s->iv);
        }
        delete dead;
        if (x) pull(x);
        return true;
    }

    void queryRec(const Node* x, int p, std::vector<Interval>& out) const {
        if (!x || x->maxEnd < p) return;          // nothing in this subtree reaches p
        queryRec(x->l, p, out);
        if (x->iv.lo <= p && p <= x->iv.hi) out.push_back(x->iv);
        if (p < x->iv.lo) return;                 // right subtree starts past p
        queryRec(x->r, p, out);
    }
};

int main() {
    {   // empty tree
        IntervalTree t;
        assert(t.empty() && t.size() == 0);
        assert(t.query(-5).empty() && t.query(99).empty());
        assert(!t.erase({7, 9}));
        assert(t.empty());
    }

    IntervalTree t;
    assert(t.insert({1, 5}));
    assert(t.insert({5, 9}));
    assert(t.insert({2, 3}));
    assert(t.insert({10, 20}));
    assert(!t.insert({1, 5}));                    // exact duplicate rejected
    assert(t.size() == 4);

    {   // interior hits
        auto r = t.query(2);
        assert(r.size() == 2 && r[0] == Interval{1, 5} && r[1] == Interval{2, 3});
        auto s = t.query(3);
        assert(s.size() == 2 && s[1] == Interval{2, 3});
    }
    {   // touching endpoint: 5 lies in both [1,5] and [5,9]
        auto r = t.query(5);
        assert(r.size() == 2 && r[0] == Interval{1, 5} && r[1] == Interval{5, 9});
    }
    assert(t.query(9).size() == 1 && t.query(9)[0] == Interval{5, 9});
    assert(t.query(10).size() == 1 && t.query(10)[0] == Interval{10, 20});
    assert(t.query(0).empty() && t.query(21).empty());

    // erase paths: interior node, remaining nodes, down to empty
    assert(t.erase({2, 3}));
    assert(t.size() == 3 && t.query(2).size() == 1);
    assert(t.query(2)[0] == Interval{1, 5});
    assert(t.erase({1, 5}));
    assert(t.erase({10, 20}));
    assert(t.query(5).size() == 1 && t.query(5)[0] == Interval{5, 9});
    assert(t.erase({5, 9}));
    assert(t.empty() && t.query(5).empty());
    assert(!t.erase({5, 9}));                     // second erase fails

    {   // removing a node with two children via successor splice
        IntervalTree u;
        u.insert({5, 9}); u.insert({2, 3}); u.insert({7, 8}); u.insert({1, 6});
        assert(u.erase({5, 9}));
        assert(u.size() == 3);
        auto r2 = u.query(2);
        assert(r2.size() == 2 && r2[0] == Interval{1, 6} && r2[1] == Interval{2, 3});
        auto r6 = u.query(6);
        assert(r6.size() == 1 && r6[0] == Interval{1, 6});
        auto r7 = u.query(7);
        assert(r7.size() == 1 && r7[0] == Interval{7, 8});
        assert(!u.erase({5, 9}));
    }

    {   // endpoints touching on both sides
        IntervalTree v;
        v.insert({2, 3}); v.insert({3, 4});
        auto r = v.query(3);
        assert(r.size() == 2 && r[0] == Interval{2, 3} && r[1] == Interval{3, 4});
        assert(v.query(2).size() == 1 && v.query(4).size() == 1);
        assert(v.query(1).empty() && v.query(5).empty());
    }

    return 0;
}
