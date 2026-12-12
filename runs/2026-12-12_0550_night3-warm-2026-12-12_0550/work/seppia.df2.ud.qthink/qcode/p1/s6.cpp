#include <cassert>
#include <vector>
#include <algorithm>
#include <random>
#include <limits>
#include <utility>

std::mt19937 rng(1234567u);

struct Node {
    int start, end, maxEnd, pri;
    Node *l = nullptr, *r = nullptr;
    Node(int s, int e) : start(s), end(e), maxEnd(e), pri(rng()) {}
};

static bool lessKey(int s1, int e1, int s2, int e2) {
    return s1 < s2 || (s1 == s2 && e1 < e2);
}
static bool leKey(int s1, int e1, int s2, int e2) { // (s1,e1) <= (s2,e2)
    return !lessKey(s2, e2, s1, e1);
}
static void upd(Node* x) {
    if (!x) return;
    int m = x->end;
    if (x->l) m = std::max(m, x->l->maxEnd);
    if (x->r) m = std::max(m, x->r->maxEnd);
    x->maxEnd = m;
}
static Node* merge(Node* a, Node* b) {
    if (!a) return b;
    if (!b) return a;
    if (a->pri > b->pri) { a->r = merge(a->r, b); upd(a); return a; }
    b->l = merge(a, b->l); upd(b); return b;
}
static std::pair<Node*, Node*> split(Node* t, int s, int e) {
    if (!t) return {nullptr, nullptr};
    if (leKey(t->start, t->end, s, e)) {          // t goes to left part (keys <= (s,e))
        auto [a, b] = split(t->r, s, e);
        t->r = a; upd(t); return {t, b};
    } else {                                       // t goes to right part (keys > (s,e))
        auto [a, b] = split(t->l, s, e);
        t->l = b; upd(t); return {a, t};
    }
}

struct IntervalTree {
    Node* root = nullptr;

    void insert(int s, int e) {
        assert(s <= e);
        auto [L, R] = split(root, s, e);
        root = merge(merge(L, new Node(s, e)), R);
    }
    void erase(int s, int e) { root = er(root, s, e); }

    // all intervals [a,b] with a <= p <= b (inclusive: touching endpoints overlap)
    std::vector<std::pair<int,int>> query(int p) const {
        std::vector<std::pair<int,int>> out;
        q(root, p, out);
        return out;
    }

private:
    static void q(const Node* x, int p, std::vector<std::pair<int,int>>& out) {
        if (!x || x->maxEnd < p) return;      // no interval in subtree reaches p
        q(x->l, p, out);
        if (x->start <= p && p <= x->end) out.push_back({x->start, x->end});
        if (x->start <= p) q(x->r, p, out);   // right may hold start == p / <= p
    }
    static Node* er(Node* t, int s, int e) {
        if (!t) return nullptr;
        if (t->start == s && t->end == e) {
            Node* res = merge(t->l, t->r);
            delete t;
            return res;
        }
        if (lessKey(s, e, t->start, t->end)) t->r = er(t->r, s, e);
        else                                  t->l = er(t->l, s, e);
        upd(t);
        return t;
    }
};

static bool has(const std::vector<std::pair<int,int>>& v, int s, int e) {
    return std::find(v.begin(), v.end(), std::make_pair(s, e)) != v.end();
}

int main() {
    IntervalTree t;
    // empty tree
    assert(t.query(0).empty());
    t.erase(1, 2);                 // no-op, must not crash
    assert(t.query(5).empty());

    t.insert(1, 5); t.insert(5, 10); t.insert(20, 30); t.insert(-3, 0);
    // touching endpoint at 5
    auto r5 = t.query(5);
    assert(r5.size() == 2);
    assert(has(r5, 1, 5) && has(r5, 5, 10));
    assert(t.query(4).size() == 1);     // only [1,5]
    assert(t.query(7).size() == 1);     // only [5,10]
    assert(t.query(-1).size() == 1);    // only [-3,0]
    assert(t.query(25).size() == 1);    // only [20,30]
    assert(t.query(100).empty());
    assert(t.query(-100).empty());

    // partial / nested overlap
    IntervalTree u;
    u.insert(1, 10); u.insert(3, 4);
    assert(u.query(5).size() == 2);
    auto u2 = u.query(2);
    assert(u2.size() == 1 && u2[0] == std::make_pair(1, 10));

    // erase
    IntervalTree v;
    v.insert(2, 4); v.insert(6, 8);
    assert(v.query(3).size() == 1);
    v.erase(2, 4);
    assert(v.query(3).empty());
    assert(v.query(7).size() == 1);
    v.erase(6, 8);
    assert(v.query(7).empty());
    assert(v.query(0).empty());
    v.erase(1, 1);                   // erase nonexistent key
    assert(true);

    // many overlapping intervals
    IntervalTree w;
    for (int i = 0; i < 50; ++i) w.insert(i, 1000 - i);
    assert(w.query(500).size() == 50);
    assert(w.query(1500).empty());
    assert(w.query(-1).empty());

    return 0;
}
