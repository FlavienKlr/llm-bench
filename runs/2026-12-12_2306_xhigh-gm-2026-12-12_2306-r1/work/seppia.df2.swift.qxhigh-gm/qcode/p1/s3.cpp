// Interval tree: an augmented BST keyed by the left endpoint, where every node
// caches the maximum right endpoint of its subtree.  Supports insert, erase and
// "all intervals covering a point x" queries.  C++17, self-contained.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <limits>
#include <random>
#include <vector>

namespace itree {

struct Interval {
    long long lo, hi;
    Interval() : lo(0), hi(-1) {}
    Interval(long long l, long long h) : lo(l), hi(h) {}
    bool valid() const { return lo <= hi; }
};
inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}
inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}

class IntervalTree {
    struct Node {
        Interval iv;
        long long maxHi;               // max hi over the whole subtree
        Node *l, *r;
        explicit Node(Interval i) : iv(i), maxHi(i.hi), l(nullptr), r(nullptr) {}
    };

    static long long mh(const Node* n) {
        return n ? n->maxHi : std::numeric_limits<long long>::min();
    }
    static void pull(Node* t) { t->maxHi = std::max(t->iv.hi, std::max(mh(t->l), mh(t->r))); }
    static void destroy(Node* t) {
        if (!t) return;
        destroy(t->l);
        destroy(t->r);
        delete t;
    }
    Node* insertRec(Node*& t, Interval iv) {          // ordered by lo only
        if (!t) { t = new Node(iv); return t; }
        if (iv.lo < t->iv.lo) t->l = insertRec(t->l, iv);
        else t->r = insertRec(t->r, iv);
        pull(t);
        return t;
    }
    Node* detachMin(Node*& t) {                       // returns the detached node
        if (!t->l) { Node* d = t; t = t->r; return d; }
        detachMin(t->l);
        pull(t);
        return nullptr;
    }
    bool eraseRec(Node*& t, const Interval& iv) {
        if (!t) return false;
        if (iv.lo < t->iv.lo) {
            if (!eraseRec(t->l, iv)) return false;
            pull(t); return true;
        }
        if (t->iv.lo < iv.lo) {
            if (!eraseRec(t->r, iv)) return false;
            pull(t); return true;
        }
        if (t->iv.hi != iv.hi) return false;          // same lo, different hi
        if (!t->l) { Node* d = t; t = t->r; delete d; return true; }
        if (!t->r) { Node* d = t; t = t->l; delete d; return true; }
        Node* s = t->r;                               // replace with successor
        while (s->l) s = s->l;
        t->iv = s->iv;
        delete detachMin(t->r);
        pull(t);
        return true;
    }
    void collect(const Node* t, long long x, std::vector<Interval>& out) const {
        if (!t || t->iv.lo > x) return;               // all keys here exceed x
        if (t->iv.hi >= x) out.push_back(t->iv);
        collect(t->l, x, out);
        if (t->r && t->r->maxHi >= x) collect(t->r, x, out);
    }

    Node* root_ = nullptr;
    std::size_t size_ = 0;

public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }

    bool insert(Interval iv) {                        // duplicates allowed
        if (!iv.valid()) return false;
        insertRec(root_, iv);
        ++size_;
        return true;
    }
    bool erase(const Interval& iv) {                  // true if one copy was removed
        if (!eraseRec(root_, iv)) return false;
        --size_;
        return true;
    }
    std::vector<Interval> query(long long x) const {   // all [lo,hi] with lo<=x<=hi
        std::vector<Interval> out;
        collect(root_, x, out);
        std::sort(out.begin(), out.end());
        return out;
    }
};

}  // namespace itree

using itree::Interval;
using itree::IntervalTree;

static std::vector<Interval> q(const IntervalTree& t, long long x) {
    std::vector<Interval> v = t.query(x);
    std::sort(v.begin(), v.end());
    return v;
}
static bool has(const std::vector<Interval>& v, long long l, long long h) {
    return std::find(v.begin(), v.end(), Interval(l, h)) != v.end();
}

int main() {
    IntervalTree t;
    // ---- empty tree ----
    assert(t.empty());
    assert(t.size() == 0);
    assert(q(t, 0).empty() && q(t, -42).empty());
    assert(!t.erase(Interval(0, 0)));
    assert(!t.insert(Interval(7, 3)));               // invalid: lo > hi
    assert(t.empty());

    const std::vector<Interval> data = {{8, 11}, {5, 8}, {15, 23}, {17, 19},
                                       {9, 10}, {-3, 5}, {0, 2}, {5, 20}};
    for (Interval iv : data) assert(t.insert(iv));
    assert(t.size() == data.size());
    assert(!t.erase(Interval(8, 12)));               // not present
    assert(!t.erase(Interval(-3, 6)));               // same lo, other hi
    assert(t.size() == data.size());

    // ---- overlaps ----
    std::vector<Interval> v = q(t, 9);
    assert(v.size() == 3);
    assert(has(v, 8, 11) && has(v, 9, 10) && has(v, 5, 20));
    assert(!has(v, 5, 8) && !has(v, 0, 2) && !has(v, 15, 23));
    assert(q(t, 18).size() == 3);                    // [15,23] [17,19] [5,20]
    assert(q(t, 1).size() == 2);                     // [-3,5] [0,2]
    assert(q(t, 14).size() == 1);
    assert(q(t, 24).empty() && q(t, -4).empty());

    // ---- touching endpoints (closed intervals) ----
    assert(q(t, 8).size() == 3 && has(q(t, 8), 5, 8) && has(q(t, 8), 8, 11));
    assert(q(t, 5).size() == 3 && has(q(t, 5), -3, 5) && has(q(t, 5), 5, 8));
    assert(q(t, 2).size() == 1 && has(q(t, 2), 0, 2));
    assert(q(t, 11).size() == 2);
    assert(q(t, 23).size() == 1 && has(q(t, 23), 15, 23));
    assert(q(t, 4).size() == 1 && has(q(t, 4), -3, 5));   // gap between 2 and 5

    // ---- erase ----
    assert(t.erase(Interval(5, 8)));
    assert(t.size() == data.size() - 1);
    assert(q(t, 8).size() == 2 && !has(q(t, 8), 5, 8));
    assert(q(t, 5).size() == 2 && has(q(t, 5), -3, 5));
    assert(t.erase(Interval(8, 11)));                // removes the root
    assert(q(t, 9).size() == 2 && !has(q(t, 9), 8, 11));
    assert(q(t, 8).size() == 1 && has(q(t, 8), 5, 20));
    assert(t.erase(Interval(15, 23)));
    assert(q(t, 18).size() == 2 && q(t, 23).empty());
    assert(!t.erase(Interval(8, 11)));               // already gone
    for (Interval iv : data) t.erase(iv);            // drain (no-ops are ignored)
    assert(t.empty());
    assert(q(t, 9).empty());

    // ---- duplicates ----
    IntervalTree dup;
    assert(dup.insert(Interval(1, 1)) && dup.insert(Interval(1, 1)));
    assert(dup.query(1).size() == 2);
    assert(dup.erase(Interval(1, 1)) && dup.query(1).size() == 1);
    assert(dup.erase(Interval(1, 1)) && dup.empty());

    // ---- randomized cross-check against brute force ----
    std::mt19937 rng(20240517u);
    std::vector<Interval> rnd;
    IntervalTree rt;
    for (int i = 0; i < 80; ++i) {
        long long lo = static_cast<long long>(rng() % 40);
        rnd.push_back(Interval(lo, lo + static_cast<long long>(rng() % 12)));
        assert(rt.insert(rnd.back()));
    }
    for (long long x = -2; x <= 45; ++x) {
        std::size_t expect = 0;
        for (const Interval& iv : rnd)
            if (iv.lo <= x && x <= iv.hi) ++expect;
        assert(rt.query(x).size() == expect);
    }

    std::cout << "all tests passed\n";
    return 0;
}
