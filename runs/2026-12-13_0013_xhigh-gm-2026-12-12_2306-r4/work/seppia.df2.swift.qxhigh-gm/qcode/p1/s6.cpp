// Interval tree over closed intervals [lo, hi]: insert, erase and point queries
// that return every interval containing the point. A point exactly on an endpoint
// counts as overlap (closed intervals), so [5,9] overlaps 5 and 9.
// Implementation: treap (randomized BST) keyed by (lo, hi), augmented with the
// maximum hi of each subtree. Nodes are kept in `pool_` until the tree dies.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <memory>
#include <random>
#include <vector>

struct Interval {
    int lo = 0;
    int hi = 0;
};

inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}
inline bool operator==(const Interval& a, const Interval& b) {
    return !(a < b) && !(b < a);
}
inline bool overlaps(const Interval& iv, int p) { return iv.lo <= p && p <= iv.hi; }

class IntervalTree {
public:
    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    // False if an identical interval was already stored.
    bool insert(const Interval& iv) {
        assert(iv.lo <= iv.hi);
        if (find(root_, iv) != nullptr) return false;
        link(root_, fresh(iv));
        ++size_;
        return true;
    }

    // False if the exact interval was not stored.
    bool erase(const Interval& iv) {
        if (find(root_, iv) == nullptr) return false;
        unlink(root_, iv);
        --size_;
        return true;
    }

    // All stored intervals containing p, ordered by (lo, hi).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }

private:
    struct Node {
        Interval iv;
        int maxHi;
        unsigned pr;
        Node* l = nullptr;
        Node* r = nullptr;
        Node(Interval v, unsigned p) : iv(v), maxHi(v.hi), pr(p) {}
    };

    std::vector<std::unique_ptr<Node>> pool_;
    Node* root_ = nullptr;
    std::size_t size_ = 0;
    std::mt19937 rng_{0x5EEDu};

    static void pull(Node* n) {
        n->maxHi = n->iv.hi;
        if (n->l) n->maxHi = std::max(n->maxHi, n->l->maxHi);
        if (n->r) n->maxHi = std::max(n->maxHi, n->r->maxHi);
    }
    static void rotRight(Node*& t) {
        Node* l = t->l; t->l = l->r; pull(t); l->r = t; pull(l); t = l;
    }
    static void rotLeft(Node*& t) {
        Node* r = t->r; t->r = r->l; pull(t); r->l = t; pull(r); t = r;
    }
    Node* fresh(const Interval& iv) {
        pool_.push_back(std::make_unique<Node>(iv, rng_()));
        return pool_.back().get();
    }
    static Node* find(Node* t, const Interval& key) {
        while (t != nullptr) {
            if (t->iv == key) return t;
            t = (key < t->iv) ? t->l : t->r;
        }
        return nullptr;
    }
    static void link(Node*& t, Node* x) {
        if (t == nullptr) { t = x; return; }
        if (x->iv < t->iv) {
            link(t->l, x);
            if (t->l->pr > t->pr) rotRight(t);
        } else {
            link(t->r, x);
            if (t->r->pr > t->pr) rotLeft(t);
        }
        pull(t);
    }
    static void unlink(Node*& t, const Interval& key) {
        assert(t != nullptr);
        if (key < t->iv) {
            unlink(t->l, key);
        } else if (t->iv < key) {
            unlink(t->r, key);
        } else if (t->l != nullptr && t->r != nullptr) {
            if (t->l->pr > t->r->pr) rotRight(t); else rotLeft(t);
            unlink(t, key);                    // target sank one level
        } else if (t->l != nullptr) {
            rotRight(t);
            unlink(t, key);
        } else if (t->r != nullptr) {
            rotLeft(t);
            unlink(t, key);
        } else {
            t = nullptr;                       // leaf removed
        }
        if (t != nullptr) pull(t);
    }
    void collect(const Node* t, int p, std::vector<Interval>& out) const {
        if (t == nullptr || t->maxHi < p) return;   // subtree ends before p
        collect(t->l, p, out);
        if (t->iv.lo > p) return;                   // node and right part start after p
        if (p <= t->iv.hi) out.push_back(t->iv);
        collect(t->r, p, out);
    }
};

int main() {
    IntervalTree t;
    // Empty tree.
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty() && t.query(-100).empty());
    assert(!t.erase(Interval{1, 2}));          // erasing from empty tree: no-op
    assert(t.empty());

    assert(t.insert({1, 5}));
    assert(t.insert({5, 9}));
    assert(t.insert({10, 12}));
    assert(!t.insert({1, 5}));                 // duplicate rejected
    assert(t.size() == 3);

    auto q = [&](int p) { return t.query(p); };
    { auto r = q(3);  assert(r.size() == 1 && r[0] == (Interval{1, 5})); }
    { auto r = q(5);  assert(r.size() == 2); }        // touching endpoint 5
    { auto r = q(5);  assert(r[0] == (Interval{1, 5}) && r[1] == (Interval{5, 9})); }
    { auto r = q(1);  assert(r.size() == 1 && r[0] == (Interval{1, 5})); }
    { auto r = q(9);  assert(r.size() == 1 && r[0] == (Interval{5, 9})); }
    { auto r = q(6);  assert(r.empty()); }            // gap between 5 and 10
    { auto r = q(0);  assert(r.empty()); }
    { auto r = q(13); assert(r.empty()); }
    { auto r = q(11); assert(r.size() == 1 && r[0] == (Interval{10, 12})); }

    assert(t.insert({12, 14}));                 // touches 12
    { auto r = q(12); assert(r.size() == 2); }

    // Erase.
    assert(t.erase(Interval{1, 5}));
    assert(t.size() == 3);
    assert(q(3).empty() && q(1).empty());
    { auto r = q(5); assert(r.size() == 1 && r[0] == (Interval{5, 9})); }
    { auto r = q(12); assert(r.size() == 1 && r[0] == (Interval{12, 14})); }
    assert(!t.erase(Interval{1, 5}));           // already gone
    assert(!t.erase(Interval{42, 42}));
    assert(t.size() == 3);

    // Randomized cross-check against a brute-force list.
    std::mt19937 g(12345);
    IntervalTree big;
    std::vector<Interval> ref;
    for (int i = 0; i < 20000; ++i) {
        if ((g() & 3) == 0 && !ref.empty()) {
            std::size_t k = g() % ref.size();
            assert(big.erase(ref[k]));
            ref[k] = ref.back();
            ref.pop_back();
        } else {
            int a = static_cast<int>(g() % 60);
            Interval iv{a, a + static_cast<int>(g() % 6)};
            if (big.insert(iv)) ref.push_back(iv);
        }
        int p = static_cast<int>(g() % 70);
        std::vector<Interval> want;
        for (const Interval& iv : ref)
            if (overlaps(iv, p)) want.push_back(iv);
        std::sort(want.begin(), want.end());
        assert(big.query(p) == want);
        assert(big.size() == ref.size());
    }
    while (!big.empty()) assert(big.erase(big.query(0).empty() ? Interval{0, 0} : ref[0]));
    assert(big.empty() && big.query(0).empty() && big.query(1000).empty());

    std::cout << "all tests passed\n";
    return 0;
}
