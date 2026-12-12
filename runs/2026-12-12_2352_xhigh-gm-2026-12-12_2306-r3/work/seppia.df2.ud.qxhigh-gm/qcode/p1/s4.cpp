#include <algorithm>   // std::max, std::sort
#include <cassert>
#include <climits>     // LLONG_MIN
#include <cstddef>     // std::size_t, std::ptrdiff_t
#include <iostream>
#include <random>
#include <tuple>
#include <vector>

// Interval tree = binary search tree keyed by (lo, hi), augmented with the
// maximum `hi` of each subtree so that queries can prune whole subtrees.
// Intervals are closed: [lo, hi] overlaps point p  <=>  lo <= p && p <= hi,
// hence touching endpoints (p == lo or p == hi) DO overlap.
class IntervalTree {
public:
    struct Interval {
        long long lo = 0;
        long long hi = 0;
        bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    };

    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { destroy(root_); }

    void insert(Interval iv) {                        // duplicates are allowed
        assert(iv.lo <= iv.hi && "reversed interval");
        root_ = insertNode(root_, iv);
        ++size_;
    }

    bool erase(Interval iv) {                         // true if an equal one was removed
        bool removed = false;
        root_ = eraseNode(root_, iv, &removed);
        if (removed) --size_;
        return removed;
    }

    std::vector<Interval> query(long long p) const {  // every interval containing p
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }
    void clear() { destroy(root_); root_ = nullptr; size_ = 0; }

private:
    struct Node {
        Interval iv;
        long long maxHi;
        Node *l, *r;
        explicit Node(Interval i) : iv(i), maxHi(i.hi), l(nullptr), r(nullptr) {}
    };

    using Key = std::tuple<long long, long long>;
    static Key keyOf(const Interval& i) { return Key{i.lo, i.hi}; }
    static long long maxHiOf(const Node* n) { return n ? n->maxHi : LLONG_MIN; }
    static void fix(Node* n) { n->maxHi = std::max({n->iv.hi, maxHiOf(n->l), maxHiOf(n->r)}); }

    static Node* insertNode(Node* n, Interval iv) {
        if (!n) return new Node(iv);
        if (keyOf(iv) < keyOf(n->iv)) n->l = insertNode(n->l, iv);
        else                          n->r = insertNode(n->r, iv);
        fix(n);
        return n;
    }

    static Node* eraseMin(Node* n, bool* removed) {
        if (!n->l) { Node* r = n->r; delete n; *removed = true; return r; }
        n->l = eraseMin(n->l, removed);
        fix(n);
        return n;
    }

    static Node* eraseNode(Node* n, Interval iv, bool* removed) {
        if (!n) return nullptr;
        if (keyOf(iv) < keyOf(n->iv))      n->l = eraseNode(n->l, iv, removed);
        else if (keyOf(n->iv) < keyOf(iv)) n->r = eraseNode(n->r, iv, removed);
        else {
            *removed = true;
            if (!n->l) { Node* r = n->r; delete n; return r; }
            if (!n->r) { Node* l = n->l; delete n; return l; }
            Node* s = n->r;                     // in-order successor replaces the node
            while (s->l) s = s->l;
            n->iv = s->iv;
            n->r = eraseMin(n->r, removed);
        }
        fix(n);                                 // cached maxima stay correct
        return n;
    }

    static void collect(const Node* n, long long p, std::vector<Interval>& out) {
        if (!n || n->iv.lo > p) return;            // whole subtree starts after p
        if (n->iv.hi >= p) out.push_back(n->iv);   // here lo <= p, so lo <= p <= hi
        if (n->l && n->l->maxHi >= p) collect(n->l, p, out);
        if (n->r && n->r->maxHi >= p) collect(n->r, p, out);
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->l); destroy(n->r); delete n;
    }

    Node* root_ = nullptr;
    std::size_t size_ = 0;
};

using Iv = IntervalTree::Interval;

static std::vector<Iv> sorted(std::vector<Iv> v) {
    std::sort(v.begin(), v.end(), [](const Iv& a, const Iv& b) {
        return std::tie(a.lo, a.hi) < std::tie(b.lo, b.hi);
    });
    return v;
}

int main() {
    // ---- 1) empty tree -------------------------------------------------
    {
        IntervalTree t;
        assert(t.empty() && t.size() == 0);
        assert(t.query(0).empty() && t.query(-999).empty() && t.query(999).empty());
        assert(!t.erase(Iv{3, 7}));           // erasing from an empty tree fails
        t.clear();
        assert(t.empty() && t.size() == 0);
    }

    // ---- 2) point queries: overlaps, touching endpoints, degenerate -----
    IntervalTree t;
    for (Iv iv : {Iv{1, 5}, Iv{6, 8}, Iv{3, 9}, Iv{10, 14}, Iv{0, 0}, Iv{-5, -1}})
        t.insert(iv);
    assert(t.size() == 6 && !t.empty());
    auto at = [&](long long p) { return sorted(t.query(p)); };

    assert(at(3)  == (std::vector<Iv>{Iv{1, 5}, Iv{3, 9}}));   // strict interior hits
    assert(at(5)  == (std::vector<Iv>{Iv{1, 5}, Iv{3, 9}}));   // shared endpoint -> both
    assert(at(9)  == (std::vector<Iv>{Iv{3, 9}}));             // lo endpoint overlaps
    assert(at(6)  == (std::vector<Iv>{Iv{3, 9}, Iv{6, 8}}));   // 5|6 touch nothing extra
    assert(at(1)  == (std::vector<Iv>{Iv{1, 5}}));
    assert(at(0)  == (std::vector<Iv>{Iv{0, 0}}));             // degenerate interval
    assert(at(-1) == (std::vector<Iv>{Iv{-5, -1}}));
    assert(at(-6).empty() && at(15).empty());                  // entirely outside

    // ---- 3) erase keeps the augmented maxima correct --------------------
    assert(!t.erase(Iv{7, 7}));                 // not present
    assert(t.erase(Iv{1, 5}) && t.size() == 5);
    assert(at(5) == (std::vector<Iv>{Iv{3, 9}}));   // [1,5] is gone
    assert(at(4) == (std::vector<Iv>{Iv{3, 9}}));
    assert(at(1).empty());
    for (Iv iv : {Iv{3, 9}, Iv{6, 8}, Iv{-5, -1}, Iv{0, 0}}) assert(t.erase(iv));
    assert(t.size() == 1 && at(12) == (std::vector<Iv>{Iv{10, 14}}));
    assert(at(5).empty() && at(0).empty() && at(-1).empty());
    assert(t.erase(Iv{10, 14}));
    assert(t.empty() && t.query(12).empty() && !t.erase(Iv{10, 14}));

    // ---- 4) duplicates --------------------------------------------------
    {
        IntervalTree d;
        d.insert(Iv{2, 4}); d.insert(Iv{2, 4});
        assert(d.size() == 2 && d.query(3).size() == 2);
        assert(d.erase(Iv{2, 4}) && d.erase(Iv{2, 4}) && !d.erase(Iv{2, 4}));
        assert(d.empty() && d.query(3).empty());
    }

    // ---- 5) randomized cross-check against a linear scan ----------------
    std::mt19937 rng(20240607u);
    IntervalTree rnd;
    std::vector<Iv> model;
    for (int step = 0; step < 5000; ++step) {
        if (model.empty() || rng() % 4 != 0) {
            Iv iv; iv.lo = static_cast<long long>(rng() % 41) - 10;
            iv.hi = iv.lo + static_cast<long long>(rng() % 13);
            rnd.insert(iv); model.push_back(iv);
        } else {
            std::size_t k = rng() % model.size();
            assert(rnd.erase(model[k]));
            model.erase(model.begin() + static_cast<std::ptrdiff_t>(k));
        }
        long long p = static_cast<long long>(rng() % 61) - 15;
        std::vector<Iv> expect;
        for (const Iv& m : model)
            if (m.lo <= p && p <= m.hi) expect.push_back(m);
        assert(rnd.size() == model.size());
        assert(sorted(rnd.query(p)) == sorted(expect));
    }

    std::cout << "all tests passed\n";
    return 0;
}
