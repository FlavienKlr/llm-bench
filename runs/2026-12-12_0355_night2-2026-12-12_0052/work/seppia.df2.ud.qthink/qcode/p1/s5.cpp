// Interval tree: insert / erase / query(point), closed intervals [lo, hi].
// Structure: BST keyed on (lo, hi), each node augmented with the maximum
// 'hi' stored in its subtree, so a point query prunes whole subtrees.
#include <algorithm>
#include <cassert>
#include <climits>
#include <iostream>
#include <memory>
#include <random>
#include <tuple>
#include <vector>

struct Interval {
    int lo, hi;
    bool contains(int p) const { return lo <= p && p <= hi; }
    bool overlapsPoint(int p) const { return contains(p); }
};
inline bool operator<(const Interval& a, const Interval& b) {
    return std::tie(a.lo, a.hi) < std::tie(b.lo, b.hi);
}
inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}
inline std::ostream& operator<<(std::ostream& os, const Interval& iv) {
    return os << '[' << iv.lo << ',' << iv.hi << ']';
}

class IntervalTree {
public:
    void insert(Interval iv) { root_ = insertRec(root_, iv); }
    bool erase(Interval iv) { return eraseRec(root_, iv); }
    // Appends every stored interval that contains 'point' (sorted).
    void query(int point, std::vector<Interval>& out) const {
        queryRec(root_.get(), point, out);
        std::sort(out.begin(), out.end());
    }
    bool empty() const { return size() == 0; }
    int size() const { return sz(root_.get()); }

private:
    struct Node {
        Interval iv;
        int maxHi, height;
        std::unique_ptr<Node> l, r;
        explicit Node(Interval i) : iv(i), maxHi(i.hi), height(1) {}
    };
    std::unique_ptr<Node> root_;

    static int sz(const Node* n) { return n ? n->height : 0; }
    static int mx(const Node* n) { return n ? n->maxHi : INT_MIN; }
    static int ht(const Node* n) { return n ? n->height : 0; }
    static void pull(Node* n) {
        if (!n) return;
        n->height = 1 + std::max(sz(n->l.get()), sz(n->r.get()));
        n->maxHi = std::max({n->iv.hi, mx(n->l.get()), mx(n->r.get())});
    }
    static int bal(const Node* n) { return n ? ht(n->l.get()) - ht(n->r.get()) : 0; }

    static std::unique_ptr<Node> rotateRight(std::unique_ptr<Node> y) {
        auto x = std::move(y->l);
        y->l = std::move(x->r);
        pull(y.get());
        pull(x.get());
        x->r = std::move(y);
        return x;
    }
    static std::unique_ptr<Node> rotateLeft(std::unique_ptr<Node> x) {
        auto y = std::move(x->r);
        x->r = std::move(y->l);
        pull(x.get());
        pull(y.get());
        y->l = std::move(x);
        return y;
    }

    static std::unique_ptr<Node> rebalance(std::unique_ptr<Node> n) {
        pull(n.get());
        int b = bal(n.get());
        if (b > 1 && bal(n->l.get()) >= 0) return rotateRight(std::move(n));
        if (b < -1 && bal(n->r.get()) <= 0) return rotateLeft(std::move(n));
        if (b > 1) { n->l = rotateLeft(std::move(n->l)); return rotateRight(std::move(n)); }
        if (b < -1) { n->r = rotateRight(std::move(n->r)); return rotateLeft(std::move(n)); }
        return n;
    }

    static std::unique_ptr<Node> insertRec(std::unique_ptr<Node> n, Interval iv) {
        if (!n) return std::make_unique<Node>(iv);
        if (iv < n->iv) n->l = insertRec(std::move(n->l), iv);
        else n->r = insertRec(std::move(n->r), iv);
        return rebalance(std::move(n));
    }

    static bool eraseMin(std::unique_ptr<Node>& n) {
        if (!n->l) { n = std::move(n->r); return true; }
        eraseMin(n->l);
        pull(n.get());
        return true;
    }

    static bool eraseRec(std::unique_ptr<Node> n, const Interval& iv,
                         std::unique_ptr<Node>& out) {
        if (!n) return false;
        if (iv < n->iv) return eraseRec(std::move(n->l), iv, n->l) && (out = std::move(n), true);
        if (n->iv < iv) return eraseRec(std::move(n->r), iv, n->r) && (out = std::move(n), true);
        // Found a node with the same (lo, hi): remove it.
        if (!n->l) out = std::move(n->r);
        else if (!n->r) out = std::move(n->l);
        else {
            Node* succ = n->r.get();
            while (succ->l) succ = succ->l.get();
            n->iv = succ->iv;  // replace, then delete the successor node
            eraseMin(n->r);
        }
        out = rebalance(std::move(n));
        return true;
    }

    static void queryRec(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHi < p) return;
        queryRec(n->l.get(), p, out);
        if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
        if (n->r && n->r->iv.lo <= p) queryRec(n->r.get(), p, out);
    }

public:
    bool eraseImpl(Interval iv) {  // thin wrapper to keep eraseRec simple
        std::unique_ptr<Node> nxt;
        bool ok = eraseRec(std::move(root_), iv, nxt);
        root_ = std::move(nxt);
        return ok;
    }
};

int main() {
    // --- empty tree ---
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        std::vector<Interval> got;
        t.query(0, got);
        assert(got.empty());
        assert(!t.eraseImpl({7, 9}));
    }

    // --- overlaps and touching endpoints ---
    IntervalTree t;
    for (Interval iv : {{1, 4}, {2, 6}, {8, 10}, {5, 5}, {0, 1}, {6, 6}}) t.insert(iv);
    assert(t.size() == 6);

    auto at = [&](int p) {
        std::vector<Interval> got;
        t.query(p, got);
        return got;
    };
    assert((at(3) == std::vector<Interval>{{1, 4}, {2, 6}}));
    assert((at(1) == std::vector<Interval>{{0, 1}, {1, 4}}));   // touching left endpoint
    assert((at(6) == std::vector<Interval>{{2, 6}, {5, 5}, {6, 6}}));  // touching right endpoint
    assert(at(7).empty());                                        // gap
    assert((at(10) == std::vector<Interval>{{8, 10}}));
    assert(at(-1).empty());
    assert(at(100).empty());

    // --- erase ---
    assert(t.eraseImpl({2, 6}));
    assert(t.size() == 5);
    assert((at(3) == std::vector<Interval>{{1, 4}}));
    assert(!t.eraseImpl({2, 6}));           // already gone
    assert(!t.eraseImpl({3, 3}));           // never inserted
    assert(t.eraseImpl({1, 4}));            // erase node with two children
    assert(t.size() == 4);
    assert(at(4).empty());
    assert((at(8) == std::vector<Interval>{{8, 10}}));

    // --- duplicates ---
    IntervalTree d;
    d.insert({8, 10});
    d.insert({8, 10});
    assert((at(9).empty()));
    std::vector<Interval> got;
    d.query(9, got);
    assert(got.size() == 2);
    assert(d.eraseImpl({8, 10}));
    d.query(9, got);
    assert(got.size() == 1);
    assert(d.eraseImpl({8, 10}));
    d.query(9, got);
    assert(got.empty());
    assert(!d.eraseImpl({8, 10}));

    // --- randomized cross-check against brute force ---
    {
        std::mt19937 rng(20240607);
        IntervalTree big;
        std::vector<Interval> ref;
        for (int i = 0; i < 500; ++i) {
            int a = static_cast<int>(rng() % 40), b = static_cast<int>(rng() % 40) + a;
            Interval iv{a, b};
            big.insert(iv);
            ref.push_back(iv);
        }
        assert(big.size() == 500);
        for (int p = -2; p <= 82; ++p) {
            std::vector<Interval> want;
            for (const auto& iv : ref) if (iv.overlapsPoint(p)) want.push_back(iv);
            std::sort(want.begin(), want.end());
            std::vector<Interval> have;
            big.query(p, have);
            assert(have == want);
        }
        for (const auto& iv : ref) assert(big.eraseImpl(iv));
        assert(big.empty());
        std::vector<Interval> none;
        big.query(20, none);
        assert(none.empty());
        assert(!big.eraseImpl({0, 100}));
    }

    std::cout << "All interval-tree tests passed.\n";
    return 0;
}
