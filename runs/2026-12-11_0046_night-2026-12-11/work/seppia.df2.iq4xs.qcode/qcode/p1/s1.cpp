#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

struct Interval {
    long long lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    Interval iv;
    long long max_hi;
    int sz;
    std::unique_ptr<Node> l, r;
    Node(Interval iv) : iv(iv), max_hi(iv.hi), sz(1) {}
};

int sz(const Node* n) { return n ? n->sz : 0; }
long long mx(const Node* n) { return n ? n->max_hi : -(1LL << 60); }

void pull(Node* n) {
    if (!n) return;
    n->sz = 1 + sz(n->l.get()) + sz(n->r.get());
    n->max_hi = std::max({n->iv.hi, mx(n->l.get()), mx(n->r.get())});
}

void insert(Node*& n, Interval iv) {
    if (!n) { n = std::make_unique<Node>(iv); return; }
    if (iv < n->iv) { insert(n->l, iv); } else { insert(n->r, iv); }
    pull(n.get());
}

void erase_node(Node*& n, const Interval& iv) {
    if (!n) return;
    if (iv < n->iv) { erase_node(n->l, iv); }
    else if (n->r && iv < n->r->iv) { erase_node(n->r, iv); }
    else if (n->iv.lo == iv.lo && n->iv.hi == iv.hi) {
        if (!n->l && !n->r) { n = nullptr; return; }
        if (!n->l) { n = std::move(n->r); }
        else if (!n->r) { n = std::move(n->l); }
        else {
            Node* s = n->r.get();
            while (s->l) s = s->l.get();
            n->iv = s->iv;
            erase_node(n->r, s->iv);
        }
    } else { erase_node(n->r, iv); }
    pull(n.get());
}

void query(const Node* n, long long pt, std::vector<Interval>& out) {
    if (!n) return;
    if (n->iv.lo <= pt && pt <= n->iv.hi) out.push_back(n->iv);
    if (n->l && n->l->iv.lo <= pt) query(n->l.get(), pt, out);
    if (mx(n->r.get()) >= pt) query(n->r.get(), pt, out);
}

struct IntervalTree {
    std::unique_ptr<Node> root;
    void insert(Interval iv) { ::insert(root, iv); }
    void erase(const Interval& iv) { ::erase_node(root, iv); }
    std::vector<Interval> query(long long pt) const {
        std::vector<Interval> res;
        ::query(root.get(), pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }
    int size() const { return sz(root.get()); }
};

int main() {
    // empty tree
    IntervalTree t0;
    assert(t0.size() == 0);
    assert(t0.query(5).empty());

    // basic overlapping
    IntervalTree t;
    t.insert({1, 10});
    t.insert({5, 15});
    t.insert({12, 20});
    t.insert({0, 3});
    assert(t.size() == 4);

    auto r = t.query(5);
    // {1,10}, {5,15} both overlap 5
    assert(r.size() == 2);
    assert((r[0] == Interval{1,10} && r[1] == Interval{5,15}));

    // point inside {0,3}
    r = t.query(2);
    assert(r.size() == 1 && r[0] == Interval{0, 3});

    // point inside {12,20}
    r = t.query(13);
    assert(r.size() == 2); // {5,15} and {12,20}
    assert(r[0] == Interval{5,15} && r[1] == Interval{12,20});

    // touching endpoints (inclusive)
    r = t.query(10);
    // {1,10} lo<=10<=hi yes, {5,15} yes
    assert(r.size() == 2);
    r = t.query(15);
    // {5,15} yes, {12,20} yes
    assert(r.size() == 2);

    // point not covered
    r = t.query(25);
    assert(r.empty());

    // erase
    t.erase({5, 15});
    assert(t.size() == 3);
    r = t.query(5);
    assert(r.size() == 1 && r[0] == Interval{1, 10});
    r = t.query(13);
    assert(r.size() == 1 && r[0] == Interval{12, 20});

    // erase non-existent does nothing harmful
    t.erase({100, 200});
    assert(t.size() == 3);

    // erase all
    t.erase({0, 3});
    t.erase({1, 10});
    t.erase({12, 20});
    assert(t.size() == 0);
    assert(t.query(5).empty());

    std::cout << "All tests passed.\n";
}
