// Interval tree: an augmented randomised BST (treap) of closed integer intervals
// [l, r].  Supports insert, erase, and query(p) -> every interval with l <= p <= r
// (touching an endpoint counts as an overlap).
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <random>
#include <tuple>
#include <vector>

struct Interval {
    int l = 0, r = 0;
    bool contains(int p) const { return l <= p && p <= r; }
    bool operator<(const Interval& o) const { return std::tie(l, r) < std::tie(o.l, o.r); }
    bool operator==(const Interval& o) const { return l == o.l && r == o.r; }
};

class IntervalTree {
public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { destroy(root); }

    void insert(Interval iv) {                       // duplicates are kept
        assert(iv.l <= iv.r);
        Ptr node = new Node(iv, rnd());
        Ptr a = nullptr, b = nullptr;
        split(root, iv, a, b);                       // a: keys < iv | b: keys >= iv
        root = merge(merge(a, node), b);
    }

    bool erase(const Interval& iv) {                 // true if something was removed
        bool removed = false;
        root = eraseAt(root, iv, removed);
        return removed;
    }

    std::vector<Interval> query(int p) const {       // all [l,r] with l <= p <= r
        std::vector<Interval> out;
        collect(root, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool overlaps(int p) const { return reaches(root, p); }
    int  size() const { return count(root); }
    bool empty() const { return root == nullptr; }

private:
    struct Node {
        Interval iv;
        std::uint32_t pri;
        int minL, maxR, cnt;                         // augmentation
        Node* lo = nullptr;
        Node* hi = nullptr;
        Node(Interval i, std::uint32_t p) : iv(i), pri(p), minL(i.l), maxR(i.r), cnt(1) {}
    };
    using Ptr = Node*;
    Ptr root = nullptr;
    std::mt19937 rnd{0x5DEECE66Du};

    static int minOf(Ptr n) { return n ? n->minL : INT32_MAX; }
    static int maxOf(Ptr n) { return n ? n->maxR : INT32_MIN; }
    static int count(Ptr n) { return n ? n->cnt : 0; }
    static void pull(Ptr n) {
        if (!n) return;
        n->minL = std::min(n->iv.l, std::min(minOf(n->lo), minOf(n->hi)));
        n->maxR = std::max(n->iv.r, std::max(maxOf(n->lo), maxOf(n->hi)));
        n->cnt = 1 + count(n->lo) + count(n->hi);
    }
    static Ptr merge(Ptr a, Ptr b) {                 // all keys of a <= all keys of b
        if (!a) return b;
        if (!b) return a;
        if (a->pri > b->pri) { a->hi = merge(a->hi, b); pull(a); return a; }
        b->lo = merge(a, b->lo); pull(b); return b;
    }
    static void split(Ptr n, const Interval& key, Ptr& a, Ptr& b) {
        if (!n) { a = b = nullptr; return; }
        if (n->iv < key) { a = n; split(n->hi, key, a->hi, b); pull(a); }
        else             { b = n; split(n->lo, key, a, b->lo); pull(b); }
    }
    static Ptr eraseAt(Ptr n, const Interval& key, bool& removed) {
        if (!n) { removed = false; return nullptr; }
        if (key < n->iv)      n->lo = eraseAt(n->lo, key, removed);
        else if (n->iv < key) n->hi = eraseAt(n->hi, key, removed);
        else { removed = true; return merge(n->lo, n->hi); }   // splice children
        pull(n);
        return n;
    }
    static void collect(Ptr n, int p, std::vector<Interval>& out) {
        if (!n || n->minL > p || n->maxR < p) return;           // subtree cannot hit p
        collect(n->lo, p, out);
        if (n->iv.contains(p)) out.push_back(n->iv);
        collect(n->hi, p, out);
    }
    static bool reaches(Ptr n, int p) {
        if (!n || n->minL > p || n->maxR < p) return false;
        return n->iv.contains(p) || reaches(n->lo, p) || reaches(n->hi, p);
    }
    static void destroy(Ptr n) {
        if (!n) return;
        destroy(n->lo); destroy(n->hi); delete n;
    }
};

int main() {
    IntervalTree t;

    // ---- empty tree ----------------------------------------------------
    assert(t.empty() && t.size() == 0);
    assert(t.query(42).empty());
    assert(!t.overlaps(42));
    assert(!t.erase(Interval{3, 7}));
    t.insert(Interval{0, 0});                       // degenerate point interval
    assert(t.size() == 1 && t.overlaps(0));
    assert(t.query(0) == (std::vector<Interval>{Interval{0, 0}}));
    assert(!t.overlaps(1) && !t.overlaps(-1));
    assert(t.erase(Interval{0, 0}) && t.empty() && t.size() == 0);

    // ---- overlaps and touching endpoints --------------------------------
    const Interval A{1, 5}, B{5, 9}, C{3, 4}, D{-2, -1}, E{5, 5};
    for (Interval iv : {A, B, C, D, E}) t.insert(iv);
    assert(t.size() == 5);
    assert(t.query(5) == (std::vector<Interval>{A, E, B}));   // shared endpoint 5
    assert(t.query(3) == (std::vector<Interval>{A, C}));
    assert(t.query(-2) == (std::vector<Interval>{D}));        // left endpoint
    assert(t.query(-3).empty() && t.query(0).empty());
    assert(t.query(6).size() == 1 && t.query(9).size() == 1); // right endpoint of B
    assert(t.query(10).empty());
    assert(t.overlaps(5) && !t.overlaps(0) && !t.overlaps(10));

    // ---- erase ----------------------------------------------------------
    assert(t.erase(B));
    assert(t.size() == 4 && t.query(5) == (std::vector<Interval>{A, E}));
    assert(!t.erase(B));                                   // already gone
    assert(t.query(6).empty() && t.query(9).empty());
    t.insert(Interval{5, 9});
    t.insert(Interval{5, 9});                              // duplicates allowed
    assert(t.size() == 6 && t.query(7).size() == 2);
    assert(t.erase(Interval{5, 9}));
    assert(t.size() == 5 && t.query(7).size() == 1);
    for (Interval iv : {A, C, D, E, Interval{5, 9}}) assert(t.erase(iv));
    assert(t.empty() && t.size() == 0 && t.query(5).empty() && !t.overlaps(5));

    // ---- randomised stress test against a brute-force model -------------
    std::mt19937 g(12345);
    IntervalTree big;
    std::vector<Interval> model;
    for (int step = 0; step < 5000; ++step) {
        int x = static_cast<int>(g() % 50), y = static_cast<int>(g() % 50);
        Interval iv{std::min(x, y), std::max(x, y)};
        if (model.empty() || (g() & 1)) {
            big.insert(iv);
            model.push_back(iv);
        } else {
            std::size_t k = g() % model.size();
            assert(big.erase(model[k]));
            model[k] = model.back();
            model.pop_back();
        }
        int p = static_cast<int>(g() % 55) - 2;
        std::vector<Interval> want;
        for (const Interval& iv : model)
            if (iv.contains(p)) want.push_back(iv);
        std::sort(want.begin(), want.end());
        assert(big.query(p) == want);
        assert(big.overlaps(p) == !want.empty());
        assert(big.size() == static_cast<int>(model.size()));
        assert(big.empty() == model.empty());
    }

    std::cout << "all tests passed\n";
    return 0;
}
