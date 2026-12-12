// Interval tree (augmented BST): insert, erase, and query all intervals
// overlapping a point.  A point p is covered by [lo, hi] iff lo <= p <= hi,
// so intervals touching p at an endpoint count as overlaps.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <random>
#include <tuple>
#include <utility>
#include <vector>

struct Interval {
    int lo = 0;
    int hi = 0;
    bool contains(int p) const { return lo <= p && p <= hi; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    bool operator<(const Interval& o) const { return std::tie(lo, hi) < std::tie(o.lo, o.hi); }
};

class IntervalTree {
public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { clear(); }

    void insert(Interval iv) { root_ = insert(root_, iv); ++size_; }

    bool erase(Interval iv) {                       // removes one copy, if present
        if (!eraseOne(root_, iv)) return false;
        --size_;
        return true;
    }

    void query(int p, std::vector<Interval>& out) const { collect(root_, p, out); }

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    void clear() { destroy(root_); root_ = nullptr; size_ = 0; }

private:
    struct Node {
        Interval iv;
        int maxHi;                                  // max hi over this subtree
        Node* left = nullptr;
        Node* right = nullptr;
        explicit Node(Interval i) : iv(i), maxHi(i.hi) {}
    };
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static void pull(Node* n) {
        int m = n->iv.hi;
        if (n->left) m = std::max(m, n->left->maxHi);
        if (n->right) m = std::max(m, n->right->maxHi);
        n->maxHi = m;
    }

    static Node* insert(Node* t, const Interval& iv) {
        if (!t) return new Node(iv);
        if (iv < t->iv) t->left = insert(t->left, iv);
        else t->right = insert(t->right, iv);
        pull(t);
        return t;
    }

    static bool eraseOne(Node*& t, const Interval& iv) {
        if (!t) return false;
        if (iv < t->iv) {
            bool hit = eraseOne(t->left, iv);
            if (hit) pull(t);
            return hit;
        }
        if (t->iv < iv) {
            bool hit = eraseOne(t->right, iv);
            if (hit) pull(t);
            return hit;
        }
        Node* victim = t;
        if (!t->left) t = t->right;
        else if (!t->right) t = t->left;
        else {
            Node* succ = t->right;
            while (succ->left) succ = succ->left;
            t->iv = succ->iv;                       // in-order successor replaces victim
            victim = nullptr;
            eraseOne(t->right, succ->iv);
        }
        delete victim;
        if (t) pull(t);
        return true;
    }

    static void collect(const Node* t, int p, std::vector<Interval>& out) {
        if (!t || p > t->maxHi) return;             // no interval here reaches p
        if (t->iv.contains(p)) out.push_back(t->iv);
        if (t->left) collect(t->left, p, out);
        if (t->right && t->iv.lo <= p) collect(t->right, p, out);
    }

    static void destroy(Node* t) {
        if (!t) return;
        destroy(t->left);
        destroy(t->right);
        delete t;
    }
};

static bool has(const std::vector<Interval>& v, const Interval& iv) {
    for (const Interval& x : v) if (x == iv) return true;
    return false;
}
static std::size_t countOf(const std::vector<Interval>& v, const Interval& iv) {
    std::size_t c = 0;
    for (const Interval& x : v) if (x == iv) ++c;
    return c;
}

int main() {
    IntervalTree t;
    std::vector<Interval> r;

    assert(t.empty() && t.size() == 0);             // empty tree
    t.query(0, r);      assert(r.empty());
    t.query(-9999, r);  assert(r.empty());
    assert(!t.erase(Interval{3, 7}));
    t.clear();
    assert(t.empty() && t.size() == 0);

    t.insert(Interval{1, 5});                       // overlaps / touching endpoints
    t.insert(Interval{5, 9});
    t.insert(Interval{-2, 0});
    t.insert(Interval{4, 4});
    t.insert(Interval{1, 5});                       // duplicate
    assert(t.size() == 5);
    t.query(5, r);   assert(r.size() == 3 && countOf(r, Interval{1, 5}) == 2 && has(r, Interval{5, 9}));
    t.query(6, r);   assert(r.size() == 1 && has(r, Interval{5, 9}));
    t.query(0, r);   assert(r.size() == 1 && has(r, Interval{-2, 0}));
    t.query(4, r);   assert(r.size() == 3 && countOf(r, Interval{1, 5}) == 2 && has(r, Interval{4, 4}));
    t.query(7, r);   assert(r.size() == 1 && has(r, Interval{5, 9}));
    t.query(-3, r);  assert(r.empty());
    t.query(14, r);  assert(r.empty());

    assert(!t.erase(Interval{7, 8}));               // erase
    assert(t.erase(Interval{1, 5}));                // root with two children
    assert(t.size() == 4);
    t.query(3, r);   assert(r.size() == 1 && has(r, Interval{1, 5}));
    assert(t.erase(Interval{-2, 0}));               // leftmost
    assert(t.erase(Interval{5, 9}));                // rightmost
    assert(t.size() == 2);
    t.query(3, r);   assert(r.size() == 1 && has(r, Interval{1, 5}));
    assert(t.erase(Interval{4, 4}));
    assert(t.erase(Interval{1, 5}));                // last node
    assert(t.empty() && t.size() == 0);
    t.query(1, r);   assert(r.empty());

    t.insert(Interval{2, 3});                       // reusable after emptying
    t.query(3, r);   assert(r.size() == 1 && has(r, Interval{2, 3}));
    t.clear();
    assert(t.empty());

    std::mt19937 rng(20240607u);                    // randomized cross-check
    IntervalTree rnd;
    std::vector<Interval> ref;
    for (int step = 0; step < 2000; ++step) {
        int lo = static_cast<int>(rng() % 10);
        Interval iv{lo, lo + static_cast<int>(rng() % 5)};
        if (ref.empty() || rng() % 3 != 0) { rnd.insert(iv); ref.push_back(iv); }
        else {
            std::size_t k = rng() % ref.size();
            std::swap(ref[k], ref.back());
            assert(rnd.erase(ref.back()));
            ref.pop_back();
        }
        assert(rnd.size() == ref.size());
        for (int p = 0; p <= 14; ++p) {
            std::vector<Interval> got, want;
            rnd.query(p, got);
            for (const Interval& x : ref) if (x.contains(p)) want.push_back(x);
            std::sort(got.begin(), got.end());
            std::sort(want.begin(), want.end());
            assert(got == want);
        }
    }
    std::printf("all tests passed\n");
    return 0;
}
