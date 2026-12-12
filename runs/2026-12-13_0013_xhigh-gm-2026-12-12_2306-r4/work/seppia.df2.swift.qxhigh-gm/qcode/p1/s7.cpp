// Interval tree over inclusive integer intervals [lo, hi]: insert / erase /
// "report every interval covering point p".
//
// Structure: an unbalanced BST keyed by the start `lo`; every node also caches
// `maxHi`, the largest `hi` inside its subtree (the classical maxEnd-augmented
// interval tree). A point query for p prunes hard:
//   * subtree with maxHi < p -> no interval reaches p;
//   * node with lo > p       -> its whole right subtree has lo > p, so nothing
//                               there can cover p.
// Depth is O(h) with h the tree height (worst case O(n) for sorted input), so
// queries are O(h + k), k = number of reported intervals. Duplicates are kept
// (multiset semantics) and results come out sorted by `lo`.
#include <cassert>
#include <climits>
#include <cstdint>
#include <iostream>
#include <vector>

namespace itree {

struct Interval {
    int lo, hi;  // inclusive
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    bool valid() const { return lo <= hi; }
};

class Tree {
public:
    using Results = std::vector<Interval>;

    Tree() = default;
    Tree(const Tree&) = delete;
    Tree& operator=(const Tree&) = delete;
    ~Tree() { destroy(root_); }

    void insert(Interval iv) {
        assert(iv.valid());
        root_ = ins(root_, iv);
        ++n_;
    }
    bool erase(Interval iv) {  // removes one copy, true if one existed
        bool found = false;
        root_ = rem(root_, iv, &found);
        if (found) --n_;
        return found;
    }
    Results query(int p) const {
        Results out;
        walk(root_, p, out);
        return out;
    }
    bool empty() const { return root_ == nullptr; }
    std::size_t size() const { return n_; }

private:
    struct Node {
        Interval iv;
        int maxHi;
        Node *l, *r;
        explicit Node(Interval i) : iv(i), maxHi(i.hi), l(nullptr), r(nullptr) {}
    };
    Node* root_ = nullptr;
    std::size_t n_ = 0;

    static int best(int a, int b) { return a > b ? a : b; }
    static int subMax(const Node* x) { return x ? x->maxHi : INT_MIN; }
    static void refresh(Node* x) {
        if (x) x->maxHi = best(x->iv.hi, best(subMax(x->l), subMax(x->r)));
    }
    static void destroy(Node* x) {
        if (!x) return;
        destroy(x->l);
        destroy(x->r);
        delete x;
    }

    Node* ins(Node* x, Interval iv) {
        if (!x) return new Node(iv);
        if (iv.lo < x->iv.lo) x->l = ins(x->l, iv); else x->r = ins(x->r, iv);
        refresh(x);
        return x;
    }

    Node* rem(Node* x, Interval iv, bool* found) {
        if (!x) return nullptr;
        if (iv.lo < x->iv.lo) x->l = rem(x->l, iv, found);
        else if (x->iv.lo < iv.lo) x->r = rem(x->r, iv, found);
        else if (iv.hi != x->iv.hi) x->r = rem(x->r, iv, found);  // same lo, other hi
        else if (!x->l || !x->r) {
            Node* dead = x;
            x = x->l ? x->l : x->r;
            delete dead;
        } else {                                                  // splice successor
            Node* s = x->r;
            while (s->l) s = s->l;
            x->iv = s->iv;
            x->r = rem(x->r, s->iv, found);
        }
        if (x) refresh(x);
        return x;
    }

    void walk(const Node* x, int p, Results& out) const {
        if (!x || x->maxHi < p) return;
        walk(x->l, p, out);
        if (x->iv.lo <= p && x->iv.hi >= p) out.push_back(x->iv);
        if (x->iv.lo <= p) walk(x->r, p, out);
    }
};

}  // namespace itree

using itree::Interval;
using itree::Tree;

static bool has(const Tree::Results& v, int lo, int hi) {
    for (const Interval& iv : v) if (iv == Interval{lo, hi}) return true;
    return false;
}
static bool byLoSorted(const Tree::Results& v) {
    for (std::size_t i = 1; i < v.size(); ++i) if (v[i - 1].lo > v[i].lo) return false;
    return true;
}

int main() {
    Tree t;                                     // ---- empty tree ----
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty() && t.query(-999).empty() && t.query(999).empty());
    assert(!t.erase(Interval{0, 0}));

    for (Interval iv : {Interval{1, 4}, Interval{4, 8}, Interval{10, 12}, Interval{-5, -1}})
        t.insert(iv);                           // ---- overlaps + touching endpoints ----
    assert(t.size() == 4 && !t.empty());
    auto at4 = t.query(4);                      // point 4 is shared by [1,4] and [4,8]
    assert(at4.size() == 2 && has(at4, 1, 4) && has(at4, 4, 8) && byLoSorted(at4));
    assert(t.query(-1).size() == 1 && has(t.query(-1), -5, -1));
    assert(t.query(0).empty() && t.query(9).empty() && t.query(13).empty());
    assert(t.query(1).size() == 2 && t.query(12).size() == 1 && has(t.query(12), 10, 12));

    assert(t.erase(Interval{4, 8}) && t.size() == 3);   // ---- erase ----
    assert(t.query(4).size() == 1 && has(t.query(4), 1, 4));
    assert(t.erase(Interval{10, 12}) && t.size() == 2);  // dropped a cached maximum
    assert(t.query(10).empty() && t.query(11).empty());
    assert(!t.erase(Interval{4, 8}));                    // already gone
    assert(t.erase(Interval{1, 4}) && t.erase(Interval{-5, -1}));
    assert(t.empty() && t.size() == 0 && t.query(4).empty());

    Tree dup;                                      // ---- duplicate intervals ----
    for (int i = 0; i < 3; ++i) dup.insert(Interval{2, 3});
    assert(dup.size() == 3 && dup.query(2).size() == 3 && dup.query(4).empty());
    assert(dup.erase(Interval{2, 3}) && dup.size() == 2 && dup.query(3).size() == 2);

    Tree big; std::vector<Interval> all;           // ---- random brute-force cross-check ----
    std::uint32_t s = 20240517u;
    for (int i = 0; i < 400; ++i) {
        s = s * 1664525u + 1013904223u; int lo = static_cast<int>(s % 50) - 10;
        s = s * 1664525u + 1013904223u;
        all.push_back(Interval{lo, lo + static_cast<int>(s % 20)});
        big.insert(all.back());
    }
    std::vector<char> alive(all.size(), 1);
    auto expected = [&](int p) {
        std::size_t w = 0;
        for (std::size_t i = 0; i < all.size(); ++i)
            if (alive[i] && all[i].lo <= p && p <= all[i].hi) ++w;
        return w;
    };
    for (int p = -12; p <= 42; ++p) {
        auto got = big.query(p);
        assert(got.size() == expected(p) && byLoSorted(got));
        for (const Interval& iv : got) assert(iv.lo <= p && p <= iv.hi);
    }
    for (std::size_t i = 0; i < all.size(); i += 2) { assert(big.erase(all[i])); alive[i] = 0; }
    assert(big.size() == (all.size() + 1) / 2);
    for (int p = -12; p <= 42; ++p) assert(big.query(p).size() == expected(p));
    for (std::size_t i = 0; i < all.size(); ++i) if (alive[i]) assert(big.erase(all[i]));
    assert(big.empty() && big.query(0).empty());

    std::cout << "all tests passed\n";
    return 0;
}
