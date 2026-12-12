// Interval tree: a treap (randomised balanced BST) keyed by the pair (lo, hi)
// and augmented with subtree bounds min-lo / max-hi, which is all an overlap
// query needs.  Closed intervals: touching endpoints count as overlapping, so
// [1,4] and [4,9] both cover the point 4, and [7,7] covers only 7.
//   insert(lo, hi, tag)  store an interval (duplicates allowed)
//   erase(lo, hi)        drop one stored copy; false if no copy was stored
//   query(p, out)        append every stored interval with lo <= p <= hi
#include <algorithm>
#include <cassert>
#include <iostream>
#include <random>
#include <string>
#include <vector>

struct Interval {
    int lo = 0, hi = 0;
    std::string tag;
};

class IntervalTree {
  public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree &) = delete;
    IntervalTree &operator=(const IntervalTree &) = delete;
    ~IntervalTree() { clear(); }

    bool insert(int lo, int hi, std::string tag = "") {  // false iff lo > hi
        if (lo > hi) return false;
        Node *a = nullptr, *b = nullptr;
        splitLt(root_, lo, hi, &a, &b);  // a: keys < (lo,hi), b: keys >= (lo,hi)
        root_ = merge(merge(a, new Node(lo, hi, std::move(tag), rng_())), b);
        ++size_;
        return true;
    }

    bool erase(int lo, int hi) {
        Node *a = nullptr, *b = nullptr;
        splitLt(root_, lo, hi, &a, &b);
        if (!b || b->iv.lo != lo || b->iv.hi != hi) {  // exact key not stored
            root_ = merge(a, b);
            return false;
        }
        root_ = merge(a, dropMin(b));  // leftmost node of b is a matching copy
        --size_;
        return true;
    }

    void query(int p, std::vector<const Interval *> &out) const { collect(root_, p, out); }
    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    void clear() { destroy(root_); root_ = nullptr; size_ = 0; }

  private:
    struct Node {
        Interval iv;
        int minLo;    // smallest lo inside the subtree
        int maxHi;    // largest  hi inside the subtree
        unsigned pri; // random treap priority
        Node *l = nullptr, *r = nullptr;
        Node(int lo, int hi, std::string t, unsigned p)
            : iv{lo, hi, std::move(t)}, minLo(lo), maxHi(hi), pri(p) {}
    };
    Node *root_ = nullptr;
    std::size_t size_ = 0;
    std::mt19937 rng_{20240517u};

    static bool before(int alo, int ahi, int blo, int bhi) {
        return alo < blo || (alo == blo && ahi < bhi);
    }
    static void pull(Node *t) {  // refresh the augmentations at t
        t->minLo = t->iv.lo;
        t->maxHi = t->iv.hi;
        if (t->l) { t->minLo = std::min(t->minLo, t->l->minLo); t->maxHi = std::max(t->maxHi, t->l->maxHi); }
        if (t->r) { t->minLo = std::min(t->minLo, t->r->minLo); t->maxHi = std::max(t->maxHi, t->r->maxHi); }
    }
    static Node *merge(Node *a, Node *b) {  // all keys of a precede all keys of b
        if (!a) return b;
        if (!b) return a;
        if (a->pri >= b->pri) { a->r = merge(a->r, b); pull(a); return a; }
        b->l = merge(a, b->l); pull(b); return b;
    }
    static void splitLt(Node *t, int lo, int hi, Node *&a, Node *&b) {
        if (!t) { a = b = nullptr; return; }
        if (before(t->iv.lo, t->iv.hi, lo, hi)) {  // t belongs to the "< key" side
            splitLt(t->r, lo, hi, t->r, b);
            pull(t);
            a = t;
        } else {
            splitLt(t->l, lo, hi, a, t->l);
            pull(t);
            b = t;
        }
    }
    static Node *dropMin(Node *t) {  // free the smallest node, return new root
        if (!t->l) { Node *r = t->r; delete t; return r; }
        t->l = dropMin(t->l);
        pull(t);
        return t;
    }
    static void collect(const Node *t, int p, std::vector<const Interval *> &out) {
        if (!t || t->maxHi < p || t->minLo > p) return;  // nothing in t reaches p
        collect(t->l, p, out);
        if (t->iv.lo <= p && p <= t->iv.hi) out.push_back(&t->iv);
        collect(t->r, p, out);
    }
    static void destroy(Node *t) {
        if (!t) return;
        destroy(t->l);
        destroy(t->r);
        delete t;
    }
};

// Sorted tags of every interval covering p; sorting keeps the tests order free.
static std::vector<std::string> covering(const IntervalTree &t, int p) {
    std::vector<const Interval *> hits;
    t.query(p, hits);
    std::vector<std::string> out;
    for (const Interval *iv : hits) out.push_back(iv->tag);
    std::sort(out.begin(), out.end());
    return out;
}

int main() {
    using V = std::vector<std::string>;

    // ---- empty tree ----
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(covering(t, 0).empty() && covering(t, 7).empty());
    assert(!t.erase(3, 9));

    // ---- insert, overlaps, touching endpoints ----
    assert(t.insert(1, 10, "big"));
    assert(t.insert(2, 8, "mid"));
    assert(t.insert(3, 4, "dot"));
    assert(t.insert(-5, 0, "neg"));
    assert(t.insert(6, 6, "pt"));
    assert(t.insert(10, 12, "tail"));
    assert(!t.insert(9, 2, "bad"));  // lo > hi is rejected
    assert(t.size() == 6);

    assert(covering(t, 5) == V{"big", "mid"});
    assert(covering(t, 6) == V{"big", "mid", "pt"});
    assert(covering(t, 3) == V{"big", "dot", "mid"});  // both ends of dot
    assert(covering(t, 10) == V{"big", "tail"});      // hi of big touches lo of tail
    assert(covering(t, 2) == V{"big", "mid"});
    assert(covering(t, 9) == V{"big"});
    assert(covering(t, 0) == V{"neg"});  // neg ends exactly at 0
    assert(covering(t, -5) == V{"neg"});
    assert(covering(t, 11) == V{"tail"});
    assert(covering(t, 13).empty() && covering(t, -6).empty());

    // ---- erase ----
    assert(t.erase(10, 12));
    assert(t.size() == 5);
    assert(covering(t, 11).empty());
    assert(covering(t, 10) == V{"big"});
    assert(!t.erase(10, 12));  // already gone
    assert(!t.erase(1, 9));    // overlaps big but is not an exact key
    assert(t.erase(3, 4));
    assert(covering(t, 3) == V{"big", "mid"} && covering(t, 4) == V{"big", "mid"});
    t.clear();
    assert(t.empty() && covering(t, 5).empty());

    // ---- duplicates: both copies stored, one dropped per erase ----
    IntervalTree dup;
    assert(dup.insert(5, 5, "a") && dup.insert(5, 5, "b"));
    assert(covering(dup, 5) == V{"a", "b"});
    assert(dup.erase(5, 5) && dup.size() == 1);
    V one = covering(dup, 5);
    assert(one.size() == 1 && (one[0] == "a" || one[0] == "b"));
    assert(!dup.erase(6, 6));

    // ---- randomised cross-check against brute force ----
    std::mt19937 rng(7);
    IntervalTree rnd;
    std::vector<Interval> model;
    for (int i = 0; i < 300; ++i) {
        int a = static_cast<int>(rng() % 31) - 15;
        int b = a + static_cast<int>(rng() % 7);
        rnd.insert(a, b, std::to_string(i));
        model.push_back(Interval{a, b, std::to_string(i)});
    }
    for (int p = -20; p <= 20; ++p) {
        V want;
        for (const Interval &iv : model)
            if (iv.lo <= p && p <= iv.hi) want.push_back(iv.tag);
        std::sort(want.begin(), want.end());
        assert(covering(rnd, p) == want);
    }
    for (const Interval &iv : model) assert(rnd.erase(iv.lo, iv.hi));
    assert(rnd.empty());
    for (int p = -20; p <= 20; ++p) assert(covering(rnd, p).empty());
    std::cout << "all assertions passed\n";
    return 0;
}
