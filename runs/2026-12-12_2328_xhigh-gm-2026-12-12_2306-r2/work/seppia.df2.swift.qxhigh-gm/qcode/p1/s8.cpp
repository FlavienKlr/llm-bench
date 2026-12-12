// Interval tree (randomized treap keyed by (lo,hi), augmented with subtree max end)
// Operations: insert, erase, query(p) = all intervals containing point p.
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

class IntervalTree {
public:
    struct Interval {
        int lo, hi;
        bool operator<(const Interval& o) const { return lo != o.lo ? lo < o.lo : hi < o.hi; }
        bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    };
    using Vec = std::vector<Interval>;

    IntervalTree() = default;
    ~IntervalTree() { clear(); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) {                      // precondition: lo <= hi
        if (lo > hi) throw std::invalid_argument("empty interval");
        Node *a = nullptr, *b = nullptr;
        split(root_, lo, hi, a, b);                    // a: keys < k, b: keys >= k
        root_ = merge(merge(a, new Node(lo, hi, nextPri())), b);
        ++size_;
    }

    bool erase(int lo, int hi) {                       // removes one copy
        if (lo > hi) return false;
        Node *a = nullptr, *b = nullptr;
        split(root_, lo, hi, a, b);
        if (!b) return false;                          // nothing >= key
        Node* m = b;
        while (m->l) m = m->l;                         // min of b
        if (m->lo != lo || m->hi != hi) return false;  // key absent
        root_ = merge(a, merge(m->l, m->r));
        --size_;
        return true;
    }

    Vec query(int p) const { Vec out; collect(root_, p, out); return out; }

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    void clear() { destroy(root_); root_ = nullptr; size_ = 0; }

private:
    struct Node {
        int lo, hi, maxEnd;
        std::uint64_t pri;
        Node *l, *r;
        Node(int a, int b, std::uint64_t p)
            : lo(a), hi(b), maxEnd(b), pri(p), l(nullptr), r(nullptr) {}
    };
    Node* root_ = nullptr;
    std::size_t size_ = 0;
    std::uint64_t rng_ = 0;

    std::uint64_t nextPri() {
        std::uint64_t z = (rng_ += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    static void pull(Node* n) {
        int m = n->hi;
        if (n->l && n->l->maxEnd > m) m = n->l->maxEnd;
        if (n->r && n->r->maxEnd > m) m = n->r->maxEnd;
        n->maxEnd = m;
    }
    static Node* merge(Node* a, Node* b) {
        if (!a) return b;
        if (!b) return a;
        if (a->pri > b->pri) { a->r = merge(a->r, b); pull(a); return a; }
        b->l = merge(a, b->l); pull(b); return b;
    }
    static void split(Node* t, int lo, int hi, Node*& a, Node*& b) {
        if (!t) { a = b = nullptr; return; }
        if (t->lo < lo || (t->lo == lo && t->hi < hi)) { a = t; split(t->r, lo, hi, a->r, b); pull(a); }
        else { b = t; split(t->l, lo, hi, a, b->l); pull(b); }
    }
    static void collect(const Node* t, int p, Vec& out) {
        if (!t || t->maxEnd < p) return;               // every hi in subtree < p
        collect(t->l, p, out);
        if (t->lo <= p && p <= t->hi) out.push_back(Interval{t->lo, t->hi});
        if (t->r && t->lo <= p && t->r->maxEnd >= p) collect(t->r, p, out);
    }
    static void destroy(Node* t) { if (t) { destroy(t->l); destroy(t->r); delete t; } }
};

using IV = IntervalTree::Interval;
static bool hits(const IV& v, int p) { return v.lo <= p && p <= v.hi; }
static IV sorted(Vec v) { std::sort(v.begin(), v.end()); return v; }
static Vec brute(const std::vector<IV>& all, int p) {
    Vec e;
    for (const IV& v : all) if (hits(v, p)) e.push_back(v);
    return sorted(e);
}

static void stress() {
    IntervalTree t;
    std::vector<IV> all;
    std::mt19937 rng(20240607u);
    std::uniform_int_distribution<int> d(0, 20);
    for (int i = 0; i < 300; ++i) {
        if (!all.empty() && rng() % 4 == 0) {
            std::size_t k = rng() % all.size();
            assert(t.erase(all[k].lo, all[k].hi));
            all.erase(all.begin() + k);
        } else {
            int lo = d(rng), hi = lo + d(rng);
            t.insert(lo, hi);
            all.push_back(IV{lo, hi});
        }
        assert(t.size() == all.size());
        for (int p = 0; p <= 45; ++p) {
            Vec got = sorted(t.query(p));
            assert(got == brute(all, p));
        }
    }
}

int main() {
    IntervalTree t;                                   // empty tree
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty() && t.query(-100).empty() && t.query(100).empty());
    assert(!t.erase(1, 5) && !t.erase(3, 3));

    t.insert(1, 4); t.insert(5, 9); t.insert(7, 7); t.insert(4, 7);
    assert(t.size() == 4);
    {
        Vec q = t.query(3);   // interior
        assert(q.size() == 1 && q[0] == IV{1, 4});
        q = t.query(6);       // two intervals
        assert(q.size() == 2);
        q = t.query(4);       // hi of [1,4] and lo of [4,7] touch
        assert(q.size() == 2 && sorted(q) == sorted(Vec{IV{1, 4}, IV{4, 7}}));
        q = t.query(7);       // lo of [7,7], hi of [5,9], hi of [4,7]
        assert(q.size() == 3 && sorted(q) == sorted(Vec{IV{4, 7}, IV{5, 9}, IV{7, 7}}));
        q = t.query(9);       // hi endpoint only
        assert(q.size() == 1 && q[0] == IV{5, 9});
        assert(t.query(0).empty() && t.query(10).empty());   // gaps
    }
    assert(t.erase(5, 9) && t.size() == 3);
    assert(t.query(9).empty() && t.query(8).size() == 0);
    assert(t.query(6).size() == 1 && t.query(6)[0] == IV{4, 7});
    assert(!t.erase(5, 9) && !t.erase(0, 1));          // absent keys

    IntervalTree d;                                    // duplicates
    d.insert(2, 3); d.insert(2, 3); d.insert(2, 3);
    assert(d.query(3).size() == 3);
    assert(d.erase(2, 3) && d.erase(2, 3) && d.size() == 1);
    assert(d.query(2).size() == 1 && d.query(4).empty());
    d.clear();
    assert(d.empty() && d.query(2).empty());

    stress();
    std::cout << "All tests passed.\n";
    return 0;
}
