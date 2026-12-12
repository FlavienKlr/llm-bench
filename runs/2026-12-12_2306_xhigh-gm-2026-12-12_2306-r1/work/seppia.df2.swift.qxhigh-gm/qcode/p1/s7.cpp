// Interval tree with insert / erase / query(all intervals overlapping a point).
// Intervals are closed [lo, hi] over long long; duplicates are stored once.
// Internally: sorted set of intervals + median-partitioned tree rebuilt when
// the capacity (which doubles) is exceeded on insert, or after an erase.
// Each node augments its subtree with minLo (min left endpoint) and maxHi
// (max right endpoint), which are used to prune the query descent.

#include <algorithm>
#include <cassert>
#include <set>
#include <vector>

struct Interval {
    long long lo, hi;
    bool operator<(const Interval& o) const {
        return lo != o.lo ? lo < o.lo : hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

static bool covers(const Interval& iv, long long p) { return iv.lo <= p && p <= iv.hi; }

class IntervalTree {
public:
    ~IntervalTree() { destroy(root_); }

    void insert(Interval iv) {
        if (!data_.insert(iv).second) return;  // ignore duplicates
        if (data_.size() > capacity_) {        // occasionally rebuild
            capacity_ = capacity_ ? capacity_ * 2 : 8;
            rebuild();
        }
    }

    bool erase(const Interval& iv) {
        auto it = data_.find(iv);
        if (it == data_.end()) return false;
        data_.erase(it);
        rebuild();
        return true;
    }

    // All stored intervals containing point p, sorted ascending.
    std::vector<Interval> query(long long p) const {
        std::vector<Interval> out;
        queryRec(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    size_t size() const { return data_.size(); }
    bool empty() const { return data_.empty(); }

private:
    struct Node {
        Interval iv;      // interval kept at this node
        long long minLo;  // min lo in subtree (prunes right descent)
        long long maxHi;  // max hi in subtree (prunes left descent)
        Node *left, *right;
    };

    std::set<Interval> data_;
    Node* root_ = nullptr;
    size_t capacity_ = 0;

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    void rebuild() {
        destroy(root_);
        root_ = build(data_.begin(), data_.end());
    }

    // Splits the lo-sorted range at its median.
    Node* build(std::set<Interval>::const_iterator b,
                std::set<Interval>::const_iterator e) {
        if (b == e) return nullptr;
        auto m = std::next(b, std::distance(b, e) / 2);
        Node* n = new Node{*m, m->lo, m->hi, nullptr, nullptr};
        n->left = build(b, m);
        n->right = build(std::next(m), e);
        for (Node* c : {n->left, n->right}) {
            if (!c) continue;
            n->minLo = std::min(n->minLo, c->minLo);
            n->maxHi = std::max(n->maxHi, c->maxHi);
        }
        return n;
    }

    void queryRec(const Node* n, long long p, std::vector<Interval>& out) const {
        if (!n) return;
        if (n->left && n->left->maxHi >= p) queryRec(n->left, p, out);
        if (covers(n->iv, p)) out.push_back(n->iv);
        if (n->right && n->right->minLo <= p) queryRec(n->right, p, out);
    }
};

int main() {
    // --- empty tree ---
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty());
    assert(t.query(-1000000).empty());
    assert(!t.erase({7, 9}));

    // --- overlaps ---
    t.insert({1, 10});
    t.insert({2, 3});
    t.insert({5, 7});
    t.insert({8, 20});
    t.insert({20, 30});
    assert(t.size() == 5);

    auto q = t.query(9);  // [1,10] and [8,20]
    assert(q.size() == 2);
    assert(q[0] == (Interval{1, 10}) && q[1] == (Interval{8, 20}));

    q = t.query(5);       // [1,10], [2,3], [5,7]
    assert(q.size() == 3);

    q = t.query(2);       // [1,10], [2,3]
    assert(q.size() == 2);

    assert(t.query(100).empty());

    // --- touching endpoints (closed intervals) ---
    IntervalTree e;
    e.insert({3, 5});
    e.insert({5, 8});
    assert(e.query(5).size() == 2);  // both cover the shared endpoint
    assert(e.query(4).size() == 1);
    assert(e.query(8).size() == 1);
    assert(e.query(9).empty());

    // --- erase ---
    assert(e.erase({3, 5}));
    assert(e.size() == 1);
    assert(e.query(5).size() == 1);
    assert(!e.erase({3, 5}));        // already gone
    assert(e.erase({5, 8}));
    assert(e.empty());
    assert(e.query(5).empty());

    // --- stress: capacity doubling on insert + rebuild on erase ---
    IntervalTree big;
    for (long long i = 0; i < 40; ++i) big.insert({i, i + 3});
    assert(big.size() == 40);
    q = big.query(20);               // [17,20] .. [20,23]
    assert(q.size() == 4);
    big.erase({20, 23});
    assert(big.size() == 39);
    assert(big.query(20).size() == 3);
    assert(big.query(3).size() == 4);
    q = big.query(0);
    assert(q.size() == 1 && q[0] == (Interval{0, 3}));

    // empty the tree completely, then reuse it
    for (long long i = 0; i < 40; ++i) big.erase({i, i + 3});
    assert(big.empty() && big.query(3).empty());
    big.insert({42, 42});
    assert(big.query(42).size() == 1);
    assert(big.query(41).empty());

    return 0;
}
