#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <tuple>
#include <vector>

struct Interval {
    int s, e;  // closed interval [s, e]
    bool operator<(const Interval& o) const { return std::tie(s, e) < std::tie(o.s, o.e); }
    bool operator==(const Interval& o) const { return s == o.s && e == o.e; }
};

// Interval tree: BST keyed by (start, end), augmented with the subtree-wide
// max right endpoint and min left endpoint so queries can prune aggressively.
// query(p) returns every stored [s, e] with s <= p <= e (endpoints count).
class IntervalTree {
public:
    void insert(const Interval& iv) { insert(root_, iv); }
    bool erase(const Interval& iv) { return erase(root_, iv); }
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end());  // deterministic order for tests
        return out;
    }
    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    ~IntervalTree() { destroy(root_); }

private:
    struct Node {
        Interval iv;
        int maxEnd, minStart;  // bounds over this subtree's intervals
        Node *l = nullptr, *r = nullptr;
        explicit Node(const Interval& i) : iv(i), maxEnd(i.e), minStart(i.s) {}
    };
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static void pull(Node* n) {
        n->maxEnd = std::max({n->iv.e, n->l ? n->l->maxEnd : INT_MIN,
                              n->r ? n->r->maxEnd : INT_MIN});
        n->minStart = std::min({n->iv.s, n->l ? n->l->minStart : INT_MAX,
                                n->r ? n->r->minStart : INT_MAX});
    }

    void insert(Node*& n, const Interval& iv) {
        if (!n) { n = new Node(iv); ++size_; return; }
        if (iv < n->iv) insert(n->l, iv); else insert(n->r, iv);
        pull(n);
    }

    static Node* eraseMin(Node*& n) {
        if (!n->l) { Node* v = n; n = n->r; delete v; return n; }
        n->l = eraseMin(n->l);
        pull(n);
        return n;
    }

    bool erase(Node*& n, const Interval& iv) {
        if (!n) return false;
        if (iv < n->iv) { if (erase(n->l, iv)) { pull(n); return true; } return false; }
        if (n->iv < iv) { if (erase(n->r, iv)) { pull(n); return true; } return false; }
        Node* victim = n;
        if (!n->l) n = n->r;
        else if (!n->r) n = n->l;
        else {  // two children: copy in-order successor's interval up, delete it
            Node* succ = n->r;
            while (succ->l) succ = succ->l;
            n->iv = succ->iv;
            eraseMin(n->r);
        }
        delete victim;
        --size_;
        if (n) pull(n);
        return true;
    }

    void collect(Node* n, int p, std::vector<Interval>& out) const {
        if (!n || n->maxEnd < p || n->minStart > p) return;  // subtree cannot reach p
        if (n->iv.s <= p && n->iv.e >= p) out.push_back(n->iv);
        collect(n->l, p, out);
        collect(n->r, p, out);
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->l); destroy(n->r); delete n;
    }
};

int main() {
    using V = std::vector<Interval>;

    // ---- empty tree ----
    {
        IntervalTree t;
        assert(t.empty() && t.size() == 0);
        assert(t.query(0).empty());
        assert(t.query(1000).empty());
        assert(!t.erase({42, 99}));
    }

    // ---- overlaps, touching endpoints, misses, duplicates, erases ----
    {
        IntervalTree t;
        t.insert({1, 5}); t.insert({6, 7}); t.insert({8, 10});
        t.insert({12, 15}); t.insert({3, 3}); t.insert({2, 20});
        assert(t.size() == 6);
        assert(t.query(4)  == (V{{1, 5}, {2, 20}}));          // interior overlap
        assert(t.query(3)  == (V{{1, 5}, {2, 20}, {3, 3}}));
        assert(t.query(1)  == (V{{1, 5}, {2, 20}}));          // p == a start
        assert(t.query(5)  == (V{{1, 5}, {2, 20}}));          // p == an end, not [6,7]
        assert(t.query(6)  == (V{{2, 20}, {6, 7}}));          // p == next start, not [1,5]
        assert(t.query(10) == (V{{2, 20}, {8, 10}}));
        assert(t.query(20) == (V{{2, 20}}));                  // p == end of widest interval
        assert(t.query(0).empty());                           // before everything
        assert(t.query(11).empty());                          // gap between 10 and 12
        assert(t.query(21).empty());                          // after everything
        t.insert({3, 3});                                     // duplicate
        assert(t.size() == 7);
        assert(t.query(3) == (V{{1, 5}, {2, 20}, {3, 3}, {3, 3}}));
        assert(t.erase({3, 3}));                              // removes one copy
        assert(t.size() == 6);
        assert(t.query(3) == (V{{1, 5}, {2, 20}, {3, 3}}));
        assert(!t.erase({100, 200}));                         // absent
        assert(t.erase({6, 7}));                              // internal node: successor swap
        assert(t.query(6) == (V{{2, 20}}));
        assert(t.query(9) == (V{{2, 20}, {8, 10}}));
        assert(t.erase({2, 20}));
        assert(t.query(4) == (V{{1, 5}}));
        assert(t.query(20).empty());
        assert(t.erase({1, 5}) && t.erase({8, 10}) && t.erase({12, 15}) && t.erase({3, 3}));
        assert(t.empty() && t.size() == 0);
        assert(t.query(3).empty());
        assert(!t.erase({1, 5}));
    }

    // ---- erasing the root (two-children case) ----
    {
        IntervalTree s;
        for (auto iv : {Interval{5, 5}, Interval{3, 3}, Interval{7, 7},
                        Interval{1, 1}, Interval{9, 9}})
            s.insert(iv);
        assert(s.query(5) == (V{{5, 5}}));
        assert(s.erase({5, 5}));  // root deletion
        assert(s.size() == 4);
        assert(s.query(5).empty());
        assert(s.query(1) == (V{{1, 1}}));
        assert(s.query(9) == (V{{9, 9}}));
        assert(s.erase({3, 3}) && s.erase({1, 1}));
        assert(s.query(3).empty() && s.query(1).empty());
        assert(!s.erase({5, 5}));
    }

    // ---- many intervals: erase every other one, keep querying ----
    {
        IntervalTree t;
        for (int i = 0; i < 20; ++i) t.insert({i, i + 9});
        assert(t.query(5).size() == 6);                       // starts 0..5 reach 5
        for (int i = 0; i < 20; i += 2) assert(t.erase({i, i + 9}));
        assert(t.size() == 10);
        assert(t.query(5).size() == 3);                       // starts 1,3,5
        assert(t.query(9).size() == 5);                       // starts 1,3,5,7,9
        assert(t.query(0).empty());                           // only start 0 hit 0, now gone
        assert(t.query(28) == (V{{19, 28}}));
        for (int i = 1; i < 20; i += 2) assert(t.erase({i, i + 9}));
        assert(t.empty() && t.query(5).empty());
    }

    return 0;  // all assertions passed
}
