// Interval tree: max-endpoint-augmented balanced BST (treap).
// Supports insert, erase, and stabbing queries (all intervals containing a point).
#include <algorithm>
#include <cassert>
#include <climits>
#include <iostream>
#include <random>
#include <vector>

namespace itree {

struct Interval { int lo, hi; };
inline bool operator<(Interval a, Interval b) {
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}
inline bool operator==(Interval a, Interval b) { return a.lo == b.lo && a.hi == b.hi; }
inline std::ostream& operator<<(std::ostream& o, const Interval& i) {
    return o << "[" << i.lo << "," << i.hi << "]";
}

class IntervalTree {
public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { clear(); }

    void insert(int lo, int hi);                       // add one occurrence
    bool erase(int lo, int hi);                        // remove one occurrence
    std::vector<Interval> query(int p) const;          // all [lo,hi] with lo <= p <= hi
    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    void clear();

private:
    struct Node {
        int lo, hi, mx; std::size_t cnt; unsigned pri; Node *l, *r;
        Node(int a, int b, unsigned p) : lo(a), hi(b), mx(b), cnt(1), pri(p), l(nullptr), r(nullptr) {}
    };
    Node* root_ = nullptr;
    std::size_t size_ = 0;
    std::mt19937 rng_{20240517u};

    static int mxOf(const Node* t) { return t ? t->mx : INT_MIN; }
    static void pull(Node* t) { t->mx = std::max(t->hi, std::max(mxOf(t->l), mxOf(t->r))); }
    Node* rotRight(Node* y) { Node* x = y->l; y->l = x->r; x->r = y; pull(y); pull(x); return x; }
    Node* rotLeft(Node* x) { Node* y = x->r; x->r = y->l; y->l = x; pull(x); pull(y); return y; }
    Node* merge(Node* a, Node* b) {
        if (!a) return b;
        if (!b) return a;
        if (a->pri > b->pri) { a->r = merge(a->r, b); pull(a); return a; }
        b->l = merge(a, b->l); pull(b); return b;
    }
    void insert(Node*& t, Interval k);
    bool erase(Node*& t, Interval k);
    void query(const Node* t, int p, std::vector<Interval>& out) const;
    void destroy(Node* t) { if (!t) return; destroy(t->l); destroy(t->r); delete t; }
};

void IntervalTree::insert(Node*& t, Interval k) {
    if (!t) { t = new Node(k.lo, k.hi, rng_()); ++size_; return; }
    if (k == Interval{t->lo, t->hi}) { ++t->cnt; ++size_; return; }
    if (k < Interval{t->lo, t->hi}) {
        insert(t->l, k); pull(t);
        if (t->l->pri < t->pri) t = rotRight(t);
    } else {
        insert(t->r, k); pull(t);
        if (t->r->pri > t->pri) t = rotLeft(t);
    }
}
void IntervalTree::insert(int lo, int hi) { insert(root_, Interval{lo, hi}); }

bool IntervalTree::erase(Node*& t, Interval k) {
    if (!t) return false;
    if (k < Interval{t->lo, t->hi}) { bool f = erase(t->l, k); if (f) pull(t); return f; }
    if (Interval{t->lo, t->hi} < k) { bool f = erase(t->r, k); if (f) pull(t); return f; }
    --size_;
    if (--t->cnt > 0) return true;
    Node* dead = t;
    t = merge(dead->l, dead->r);
    delete dead;
    return true;
}
bool IntervalTree::erase(int lo, int hi) { return erase(root_, Interval{lo, hi}); }

void IntervalTree::query(const Node* t, int p, std::vector<Interval>& out) const {
    if (!t || t->mx < p) return;           // no interval in this subtree reaches p
    query(t->l, p, out);
    if (t->lo <= p) {                      // this node's interval contains p
        for (std::size_t i = 0; i < t->cnt; ++i) out.push_back({t->lo, t->hi});
        query(t->r, p, out);               // right subtree only matters if its lo <= p
    }
}
std::vector<Interval> IntervalTree::query(int p) const {
    std::vector<Interval> out; query(root_, p, out); return out;
}
void IntervalTree::clear() { destroy(root_); root_ = nullptr; size_ = 0; }

}  // namespace itree

using itree::Interval;
using itree::IntervalTree;

static bool contains(const Interval& iv, int p) { return iv.lo <= p && p <= iv.hi; }

int main() {
    IntervalTree e;                                    // empty tree
    assert(e.empty() && e.size() == 0);
    assert(e.query(0).empty());
    assert(!e.erase(1, 2));

    IntervalTree t;
    t.insert(1, 3); t.insert(5, 9); t.insert(2, 6); t.insert(7, 7); t.insert(0, 10);
    assert(t.size() == 5 && !t.empty());
    auto q = t.query(3);                               // touching endpoint counts
    assert(q.size() == 3 && q[0].lo == 0 && q[1].lo == 1 && q[2].lo == 2);
    assert(t.query(0).size() == 1);                    // left endpoint only
    assert(t.query(9).size() == 2);                    // right endpoints only
    assert(t.query(4).size() == 2);                    // interior
    assert(t.query(-1).empty() && t.query(11).empty() && t.query(8).size() == 1);

    t.insert(10, 12);                                  // [0,10] and [10,12] touch at 10
    assert(t.query(10).size() == 2);
    assert(t.query(11).size() == 1);

    assert(t.erase(5, 9));                             // erase existing
    assert(t.size() == 5);
    assert(t.query(9).size() == 1);                    // only [0,10] left
    assert(!t.erase(5, 9) && !t.erase(100, 200));      // erase missing
    assert(t.size() == 5 && t.query(9).size() == 1);

    IntervalTree d;                                    // duplicates
    d.insert(2, 4); d.insert(2, 4); d.insert(2, 4);
    assert(d.size() == 3 && d.query(3).size() == 3);
    assert(d.erase(2, 4) && d.size() == 2 && d.query(3).size() == 2);
    assert(d.erase(2, 4) && d.erase(2, 4) && d.empty());
    assert(d.query(3).empty() && !d.erase(2, 4));
    d.clear();
    assert(d.empty() && d.query(0).empty());

    std::mt19937 rng(1234567u);                        // randomized check vs brute force
    IntervalTree rt;
    std::vector<Interval> all;
    for (int i = 0; i < 400; ++i) {
        int lo = static_cast<int>(rng() % 60);
        int hi = lo + static_cast<int>(rng() % 25);
        rt.insert(lo, hi);
        all.push_back({lo, hi});
    }
    assert(rt.size() == all.size());
    for (int p = -5; p <= 100; ++p) {
        std::vector<Interval> got = rt.query(p), want;
        for (const Interval& iv : all) if (contains(iv, p)) want.push_back(iv);
        std::sort(got.begin(), got.end());
        std::sort(want.begin(), want.end());
        assert(got == want);
    }
    for (const Interval& iv : all) assert(rt.erase(iv.lo, iv.hi));
    assert(rt.empty() && rt.size() == 0);
    for (int p = -5; p <= 100; ++p) assert(rt.query(p).empty());

    std::cout << "all tests passed\n";
    return 0;
}
