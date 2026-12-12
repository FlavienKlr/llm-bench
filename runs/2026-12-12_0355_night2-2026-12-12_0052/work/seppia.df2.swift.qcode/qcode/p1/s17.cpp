#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        return lo != o.lo ? lo < o.lo : hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};
std::ostream& operator<<(std::ostream& os, const Interval& iv) {
    return os << "[" << iv.lo << "," << iv.hi << ")";
}

// Overlap: half-open [lo,hi) overlaps point p iff lo <= p < hi
static bool overlaps(const Interval& iv, int p) { return iv.lo <= p && p < iv.hi; }

struct Node {
    Interval iv;
    int maxHi;
    int sz;
    std::unique_ptr<Node> l, r;
    Node(Interval iv) : iv(iv), maxHi(iv.hi), sz(1) {}
};

class IntervalTree {
    std::unique_ptr<Node> root_;

    static int getSz(const Node* n) { return n ? n->sz : 0; }
    static int getMH(const Node* n) { return n ? n->maxHi : INT32_MIN; }
    static int upd(Node* n) {
        if (n) {
            n->sz = 1 + getSz(n->l.get()) + getSz(n->r.get());
            n->maxHi = std::max({n->iv.hi, getMH(n->l.get()), getMH(n->r.get())});
        }
        return n ? n->sz : 0;
    }

    static std::unique_ptr<Node> rotR(std::unique_ptr<Node> y) {
        auto x = std::move(y->r); y->r = std::move(x->l); x->l = std::move(y);
        upd(y.get()); upd(x.get()); return x;
    }
    static std::unique_ptr<Node> rotL(std::unique_ptr<Node> x) {
        auto y = std::move(x->l); x->l = std::move(y->r); y->r = std::move(x);
        upd(x.get()); upd(y.get()); return y;
    }
    int balF(Node* n) { return getSz(n->l.get()) - getSz(n->r.get()); }

    void rebal(Node*& cur) {
        upd(cur);
        int b = balF(cur);
        if (b > 1) {
            if (balF(cur->l.get()) < 0) cur->l = rotL(std::move(cur->l));
            cur = rotR(std::move(cur));
        } else if (b < -1) {
            if (balF(cur->r.get()) > 0) cur->r = rotR(std::move(cur->r));
            cur = rotL(std::move(cur));
        }
    }

    void ins(Node*& cur, const Interval& iv) {
        if (!cur) { cur = std::make_unique<Node>(iv); return; }
        if (iv < cur->iv) cur->l = std::move(cur->r), cur->r = nullptr,
            cur->r = std::make_unique<Node>(std::move(cur->iv));
        // simpler: just BST by iv
        if (iv < cur->iv) {
            cur->r = std::move(cur->l);
            cur->l = nullptr;
            cur->iv = iv;
        } else {
            if (iv < cur->iv) ins(cur->l, iv); else ins(cur->r, iv);
        }
    }

    void collect(const Node* n, int pt, std::vector<Interval>& out) const {
        if (!n || n->maxHi <= pt) return;
        collect(n->l.get(), pt, out);
        if (overlaps(n->iv, pt)) out.push_back(n->iv);
        collect(n->r.get(), pt, out);
    }

    bool erase(Node*& cur, const Interval& iv) {
        if (!cur) return false;
        if (!(iv == cur->iv)) {
            bool found = (iv < cur->iv) ? erase(cur->l, iv) : erase(cur->r, iv);
            if (found) rebal(cur);
            return found;
        }
        // found node to remove: replace with predecessor from right subtree
        auto pred = cur->r.get();
        if (!pred) { cur = std::move(cur->l); rebal(cur); return true; }
        while (pred->r) pred = pred->r.get();
        cur->iv = pred->iv;
        return erase(cur->r, cur->iv);
    }

public:
    IntervalTree() = default;

    void insert(Interval iv) {
        if (!root_) { root_ = std::make_unique<Node>(iv); return; }
        Node* cur = root_.get();
        while (true) {
            if (iv == cur->iv) return; // no duplicates
            upd(cur);
            if (iv < cur->iv) {
                if (!cur->l) { cur->l = std::make_unique<Node>(iv); break; }
                cur = cur->l.get();
            } else {
                if (!cur->r) { cur->r = std::make_unique<Node>(iv); break; }
                cur = cur->r.get();
            }
        }
        rebal(root_);
    }

    bool erase(const Interval& iv) { return erase(root_, iv); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        collect(root_.get(), pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }

    int size() const { return getSz(root_.get()); }
    bool empty() const { return !root_; }
};

int main() {
    // --- empty tree ---
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(!t.erase({5, 10}));
        assert(t.size() == 0);
    }

    // --- basic insert and query ---
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({0, 2});
        assert(t.size() == 4);

        auto q = t.query(4);
        assert(q == std::vector<Interval>({Interval{1, 5}, Interval{3, 8}}));

        q = t.query(0);
        assert(q == std::vector<Interval>({Interval{0, 2}}));

        q = t.query(10);
        assert(q == std::vector<Interval>({Interval{10, 15}}));
    }

    // --- touching endpoints (half-open) ---
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});
        // query at 5: [1,5) does NOT overlap 5, [5,10) does
        auto q = t.query(5);
        assert(q == std::vector<Interval>({Interval{5, 10}}));

        q = t.query(4);
        assert(q == std::vector<Interval>({Interval{1, 5}}));

        q = t.query(0);
        assert(q.empty());

        q = t.query(10);
        assert(q.empty());
    }

    // --- erase ---
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 12});
        t.insert({10, 20});

        assert(t.erase({3, 8}));
        assert(!t.erase({3, 8})); // already gone
        assert(t.size() == 3);

        auto q = t.query(4);
        assert(q == std::vector<Interval>({Interval{1, 5}}));

        q = t.query(7);
        assert(q == std::vector<Interval>({Interval{6, 12}}));

        assert(t.erase({1, 5}));
        assert(t.erase({10, 20}));
        assert(t.erase({6, 12}));
        assert(t.empty());
        assert(t.query(3).empty());
    }

    // --- larger tree ---
    {
        IntervalTree t;
        for (int i = 0; i < 50; i++) t.insert({i * 2, i * 2 + 5});
        assert(t.size() == 50);

        auto q = t.query(10);
        // intervals overlapping 10: [8,13)=[8,13), [6,11), etc.
        for (auto& iv : q) assert(iv.lo <= 10 && 10 < iv.hi);
        // [8,13) should be in there (i=4: [8,13))
        bool found = std::find(q.begin(), q.end(), Interval{8, 13}) != q.end();
        assert(found);

        // erase some
        for (int i = 0; i < 50; i += 2) assert(t.erase({i * 2, i * 2 + 5}));
        assert(t.size() == 25);

        for (int i = 1; i < 50; i += 2) assert(!t.erase({i * 2, i * 2 + 5}));
    }

    // --- touching at lo endpoint ---
    {
        IntervalTree t;
        t.insert({10, 20});
        t.insert({20, 30});
        // query 20: [10,20) doesn't include 20, [20,30) does
        auto q = t.query(20);
        assert(q == std::vector<Interval>({Interval{20, 30}}));
    }

    std::cout << "All tests passed.\n";
    return 0;
}
