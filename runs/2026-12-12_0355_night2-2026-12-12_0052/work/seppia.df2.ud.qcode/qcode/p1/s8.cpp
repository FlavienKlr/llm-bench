#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        int sz;
        std::unique_ptr<Node> l, r;
        Node(Interval iv_) : iv(iv_), maxHi(iv_.hi), sz(1) {}
    };
    std::unique_ptr<Node> root;

    static int sz(const std::unique_ptr<Node>& n) { return n ? n->sz : 0; }
    static int mx(const std::unique_ptr<Node>& n) { return n ? n->maxHi : -2147483648; }
    static void pull(std::unique_ptr<Node>& n) {
        if (!n) return;
        n->sz = 1 + sz(n->l) + sz(n->r);
        n->maxHi = n->iv.hi;
        if (n->l) n->maxHi = std::max(n->maxHi, n->l->maxHi);
        if (n->r) n->maxHi = std::max(n->maxHi, n->r->maxHi);
    }

    void rot_right(std::unique_ptr<Node>& n) {
        auto p = std::move(n->l);
        n->l = std::move(p->r);
        pull(n);
        p->r = std::move(n);
        pull(p);
        n = std::move(p);
    }
    void rot_left(std::unique_ptr<Node>& n) {
        auto p = std::move(n->r);
        n->r = std::move(p->l);
        pull(n);
        p->l = std::move(n);
        pull(p);
        n = std::move(p);
    }
    int balance(std::unique_ptr<Node>& n) {
        if (!n) return 0;
        int bf = sz(n->l) - sz(n->r);
        if (bf > 1) {
            if (sz(n->l->l) < sz(n->l->r)) rot_right(n->l);
            rot_right(n);
        } else if (bf < -1) {
            if (sz(n->r->r) < sz(n->r->l)) rot_left(n->r);
            rot_left(n);
        } else {
            return 0;
        }
        pull(n);
        return 1;
    }

    void insert_impl(std::unique_ptr<Node>& n, Interval iv) {
        if (!n) { n = std::make_unique<Node>(iv); return; }
        if (iv < n->iv) { insert_impl(n->l, iv); } else { insert_impl(n->r, iv); }
        pull(n);
        balance(n);
    }

    bool erase_impl(std::unique_ptr<Node>& n, const Interval& iv) {
        if (!n) return false;
        if (n->iv == iv) {
            if (!n->l && !n->r) { n.reset(); return true; }
            if (!n->l) { n = std::move(n->r); return true; }
            if (!n->r) { n = std::move(n->l); return true; }
            Node* succ = n->r.get();
            while (succ->l) succ = succ->l.get();
            n->iv = succ->iv;
            return erase_impl(n->r, n->iv);
        }
        if (iv < n->iv) return erase_impl(n->l, iv);
        return erase_impl(n->r, iv);
    }

    void query_impl(const Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (mx(n) < pt) return;
        query_impl(n->l.get(), pt, out);
        if (n->iv.lo <= pt && pt <= n->iv.hi) out.push_back(n->iv);
        if (!n->r || n->r->iv.lo > pt) return;
        query_impl(n->r.get(), pt, out);
    }

public:
    IntervalTree() = default;
    void insert(Interval iv) { insert_impl(root, iv); }
    bool erase(const Interval& iv) { return erase_impl(root, iv); }
    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        query_impl(root.get(), pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }
    bool empty() const { return !root; }
    int size() const { return sz(root); }
};

int main() {
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        assert(t.query(0).empty());
        assert(t.query(100).empty());
        assert(!t.erase({1, 5}));
    }
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({3, 7});
        t.insert({15, 20});
        t.insert({5, 25});
        t.insert({0, 2});
        assert(t.size() == 5);

        auto r = t.query(5);
        bool has_1_10 = false, has_3_7 = false, has_5_25 = false;
        for (auto& iv : r) {
            if (iv == Interval{1, 10}) has_1_10 = true;
            if (iv == Interval{3, 7}) has_3_7 = true;
            if (iv == Interval{5, 25}) has_5_25 = true;
        }
        assert(has_1_10 && has_3_7 && has_5_25);
        assert(r.size() == 3);
    }
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});
        t.insert({10, 15});

        auto r5 = t.query(5);
        assert(r5.size() == 2);
        bool has1 = false, has2 = false;
        for (auto& iv : r5) {
            if (iv == Interval{1, 5}) has1 = true;
            if (iv == Interval{5, 10}) has2 = true;
        }
        assert(has1 && has2);

        auto r0 = t.query(0);
        assert(r0.empty());

        auto r6 = t.query(6);
        assert(r6.size() == 1 && r6[0] == Interval{5, 10});
    }
    {
        IntervalTree t;
        t.insert({2, 8});
        t.insert({1, 4});
        t.insert({6, 12});
        t.insert({10, 14});

        assert(t.erase({1, 4}));
        assert(t.size() == 3);
        auto r = t.query(3);
        assert(r.size() == 1 && r[0] == Interval{2, 8});

        assert(t.erase({6, 12}));
        assert(t.size() == 2);

        r = t.query(7);
        assert(r.empty());

        assert(!t.erase({100, 200}));
        assert(t.size() == 2);
    }
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i) t.insert({i * 2, i * 2 + 5});
        assert(t.size() == 50);
        auto r = t.query(20);
        bool found = false;
        for (auto& iv : r) {
            if (iv.lo <= 20 && 20 <= iv.hi) { found = true; break; }
        }
        assert(found);

        assert(t.erase({0, 5}));
        assert(t.size() == 49);
        r = t.query(0);
        for (auto& iv : r) assert(!(iv.lo <= 0 && 0 <= iv.hi));
    }
    std::cout << "All tests passed.\n";
    return 0;
}
