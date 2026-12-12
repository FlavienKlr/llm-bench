#include <algorithm>
#include <cassert>
#include <cstddef>
#include <initializer_list>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo != o.lo ? lo < o.lo : hi < o.hi; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

// Interval tree over closed intervals: a BST keyed by (lo, hi) where every
// node caches the maximum hi of its subtree so point queries can prune.
class IntervalTree {
public:
    IntervalTree() : root_(nullptr), size_(0) {}
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root_ = insert(root_, Interval{lo, hi});
        ++size_;
    }
    // Removes one matching interval; returns true iff it was found.
    bool erase(int lo, int hi) {
        assert(lo <= hi);
        bool found = false;
        root_ = erase(root_, Interval{lo, hi}, found);
        if (found) --size_;
        return found;
    }
    // All stored intervals [a, b] with a <= p <= b, sorted by (lo, hi).
    std::vector<Interval> queryPoint(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end(), [](const Interval& x, const Interval& y) { return x < y; });
        return out;
    }
    bool empty() const { return size_ == 0; }
    int size() const { return size_; }

private:
    struct Node {
        Interval iv;
        int maxHi;
        Node *left, *right;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };
    Node* root_;
    int size_;

    static int subtreeMax(const Node* n) {
        int m = n->left ? std::max(n->iv.hi, n->left->maxHi) : n->iv.hi;
        return n->right ? std::max(m, n->right->maxHi) : m;
    }
    static Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->left = insert(n->left, iv);
        else n->right = insert(n->right, iv);
        n->maxHi = std::max(n->maxHi, iv.hi);
        return n;
    }
    static Node* erase(Node* n, const Interval& iv, bool& found) {
        if (!n) return nullptr;
        if (iv < n->iv) n->left = erase(n->left, iv, found);
        else if (n->iv < iv) n->right = erase(n->right, iv, found);
        else if (!n->left) { Node* r = n->right; delete n; found = true; return r; }
        else if (!n->right) { Node* l = n->left; delete n; found = true; return l; }
        else {
            Node* pred = n->left;                   // Rightmost node of the left subtree
            while (pred->right) pred = pred->right; // is the largest interval below n.
            n->iv = pred->iv;
            n->left = erase(n->left, n->iv, found);
        }
        n->maxHi = subtreeMax(n);
        return n;
    }
    static void collect(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHi < p) return;  // Whole subtree ends before p.
        if (n->iv.lo > p) { collect(n->left, p, out); return; }  // Right subtree: lo >= n->lo > p.
        collect(n->left, p, out);
        if (n->iv.hi >= p) out.push_back(n->iv);
        collect(n->right, p, out);
    }
    static void destroy(Node* n) {
        if (n) { destroy(n->left); destroy(n->right); delete n; }
    }
};

static void expect(const std::vector<Interval>& got, std::initializer_list<Interval> want) {
    assert(got.size() == want.size());
    auto g = got.begin();
    for (const Interval& w : want) { assert(*g == w); ++g; }
}

int main() {
    {   // Empty tree.
        IntervalTree t;
        assert(t.empty() && t.size() == 0);
        assert(t.queryPoint(0).empty() && t.queryPoint(-9).empty());
        assert(!t.erase(1, 4));
        assert(t.empty());
    }
    const std::vector<Interval> ivs = {{1, 5}, {6, 8}, {3, 3}, {10, 12},
                                       {0, 1}, {5, 5}, {2, 2}, {12, 12},
                                       {7, 20}, {-5, -1}};
    IntervalTree t;
    for (const Interval& iv : ivs) t.insert(iv.lo, iv.hi);
    assert(t.size() == (int)ivs.size() && !t.empty());
    expect(t.queryPoint(-5), {{-5, -1}});            // Smallest lo endpoint.
    expect(t.queryPoint(0), {{0, 1}});
    expect(t.queryPoint(3), {{1, 5}, {3, 3}});
    expect(t.queryPoint(5), {{1, 5}, {5, 5}});       // Touching endpoints.
    expect(t.queryPoint(8), {{6, 8}, {7, 20}});      // Touching hi endpoints.
    expect(t.queryPoint(12), {{10, 12}, {12, 12}});
    expect(t.queryPoint(20), {{7, 20}});             // Largest hi endpoint.
    expect(t.queryPoint(-6), {});                    // Just below smallest lo.
    expect(t.queryPoint(21), {});                    // Just above largest hi.

    // Erase and re-query.
    assert(t.erase(1, 5));
    assert(!t.erase(1, 5));                          // Erasing again fails.
    expect(t.queryPoint(5), {{5, 5}});
    expect(t.queryPoint(4), {});
    assert(t.size() == 9);
    assert(t.erase(7, 20));
    expect(t.queryPoint(8), {{6, 8}});
    expect(t.queryPoint(9), {});
    expect(t.queryPoint(12), {{10, 12}, {12, 12}});
    assert(t.size() == 8);
    assert(!t.erase(4, 4));                          // Nonexistent interval.
    assert(t.size() == 8);

    {   // Duplicate intervals: erase removes exactly one copy.
        IntervalTree d;
        for (int i = 0; i < 3; ++i) d.insert(3, 9);
        expect(d.queryPoint(3), {{3, 9}, {3, 9}, {3, 9}});
        assert(d.erase(3, 9) && d.size() == 2);
        expect(d.queryPoint(3), {{3, 9}, {3, 9}});
    }
    {   // Erasing a root with one child must keep the cached max consistent.
        IntervalTree r;
        r.insert(5, 50);
        r.insert(10, 10);
        assert(r.erase(5, 50));
        expect(r.queryPoint(50), {});                // Would fail with a stale maxHi.
        expect(r.queryPoint(10), {{10, 10}});
    }
    {   // Erasing a root with two children (predecessor replacement path).
        IntervalTree r;
        r.insert(50, 60);
        r.insert(10, 15);
        r.insert(20, 100);
        assert(r.erase(50, 60));
        expect(r.queryPoint(12), {{10, 15}});
        expect(r.queryPoint(90), {{20, 100}});       // Root's maxHi was recomputed.
        assert(r.erase(20, 100));
        expect(r.queryPoint(90), {});
        assert(r.size() == 1);
    }
    {   // Regression: left-subtree values stay findable after a root delete.
        IntervalTree r;
        r.insert(5, 20);
        r.insert(1, 3);
        r.insert(3, 7);
        r.insert(6, 6);
        assert(r.erase(5, 20));
        expect(r.queryPoint(3), {{1, 3}, {3, 7}});
        assert(r.erase(1, 3));
        expect(r.queryPoint(3), {{3, 7}});
        assert(r.erase(3, 7) && r.erase(6, 6) && r.empty());
    }

    {   // Deterministic stress test against a brute-force reference.
        IntervalTree bt;
        std::vector<Interval> live;
        unsigned seed = 20240607u;
        auto rnd = [&seed]() { seed = seed * 1103515245u + 12345u; return (seed >> 16) & 0xFFFFu; };
        for (int step = 0; step < 600; ++step) {
            int a = (int)(rnd() % 40u), b = a + (int)(rnd() % 12u);
            if (!live.empty() && (rnd() % 3u) == 2u) {
                size_t k = rnd() % live.size();
                assert(bt.erase(live[k].lo, live[k].hi));
                live.erase(live.begin() + (std::ptrdiff_t)k);
            } else { bt.insert(a, b); live.push_back(Interval{a, b}); }
            if (step % 13 != 0) continue;
            int p = (int)(rnd() % 55u) - 5;
            std::vector<Interval> want;
            for (const Interval& iv : live) if (iv.lo <= p && p <= iv.hi) want.push_back(iv);
            std::sort(want.begin(), want.end(), [](const Interval& x, const Interval& y) { return x < y; });
            assert(bt.queryPoint(p) == want && bt.size() == (int)live.size());
        }
    }
    return 0;  // All assertions passed.
}
