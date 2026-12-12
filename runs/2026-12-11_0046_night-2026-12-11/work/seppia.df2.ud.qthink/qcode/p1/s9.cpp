// Interval tree: a max-augmented treap keyed on interval.low.
// Each node caches the maximum interval.high in its subtree, so a point query
// prunes any subtree whose maximum high lies below the query point.
// Supports insert, erase(exact interval) and query(point) -> all overlapping intervals.
#include <algorithm>
#include <cassert>
#include <random>
#include <vector>

struct Interval {
    long long low, high;
    bool operator==(const Interval& o) const { return low == o.low && high == o.high; }
};

class IntervalTree {
public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { destroy(root_); }

    void insert(long long low, long long high) {
        assert(low <= high);
        Node* n = new Node(low, high, rng_());
        Node *a = nullptr, *b = nullptr;
        split(root_, low, a, b);        // a: low' < low ; b: low' >= low
        root_ = merge(merge(a, n), b);
    }

    // Removes one stored interval exactly equal to (low, high); true if it existed.
    bool erase(long long low, long long high) {
        bool removed = false;
        root_ = eraseRec(root_, low, high, removed);
        return removed;
    }

    // Appends every stored interval [l, h] with l <= p <= h to 'out' (endpoints inclusive).
    void query(long long p, std::vector<Interval>& out) const { queryRec(root_, p, out); }

    bool empty() const { return root_ == nullptr; }

private:
    struct Node {
        long long low, high, maxHigh;
        unsigned pri;
        Node *l, *r;
        Node(long long lo, long long hi, unsigned pr)
            : low(lo), high(hi), maxHigh(hi), pri(pr), l(nullptr), r(nullptr) {}
    };

    Node* root_ = nullptr;
    std::mt19937 rng_{std::random_device{}()};

    static long long maxOf(long long a, long long b) { return a < b ? b : a; }

    void pull(Node* t) {
        long long m = t->high;
        if (t->l) m = maxOf(m, t->l->maxHigh);
        if (t->r) m = maxOf(m, t->r->maxHigh);
        t->maxHigh = m;
    }

    void split(Node* t, long long limit, Node*& a, Node*& b) { // a: key < limit, b: key >= limit
        if (!t) { a = b = nullptr; return; }
        if (t->low < limit) { split(t->r, limit, t->r, b); pull(t); a = t; }
        else                { split(t->l, limit, a, t->l); pull(t); b = t; }
    }

    Node* merge(Node* a, Node* b) {                            // all keys in a <= all keys in b
        if (!a) return b;
        if (!b) return a;
        if (a->pri > b->pri) { a->r = merge(a->r, b); pull(a); return a; }
        b->l = merge(a, b->l); pull(b); return b;
    }

    Node* eraseRec(Node* t, long long lo, long long hi, bool& removed) {
        if (!t || removed) return t;
        if (t->low == lo && t->high == hi) {
            removed = true;
            Node* joined = merge(t->l, t->r);
            delete t;
            return joined;
        }
        if (t->low > lo) t->l = eraseRec(t->l, lo, hi, removed);
        else             t->r = eraseRec(t->r, lo, hi, removed);
        pull(t);
        return t;
    }

    void queryRec(const Node* t, long long p, std::vector<Interval>& out) const {
        if (!t || t->maxHigh < p) return;      // nothing in this subtree reaches p
        if (t->low <= p && t->high >= p) out.push_back({t->low, t->high});
        queryRec(t->l, p, out);
        queryRec(t->r, p, out);
    }

    void destroy(Node* t) {
        if (!t) return;
        destroy(t->l);
        destroy(t->r);
        delete t;
    }
};

static auto cmp = [](const Interval& a, const Interval& b) {
    return a.low != b.low ? a.low < b.low : a.high < b.high;
};

static std::vector<Interval> query(const IntervalTree& t, long long p) {
    std::vector<Interval> out;
    t.query(p, out);
    std::sort(out.begin(), out.end(), cmp);
    return out;
}

static bool has(const std::vector<Interval>& v, long long lo, long long hi) {
    return std::find(v.begin(), v.end(), Interval{lo, hi}) != v.end();
}

int main() {
    // ---- empty tree ----
    IntervalTree empty;
    assert(empty.empty());
    assert(query(empty, 0).empty());
    assert(!empty.erase(1, 5));
    assert(!empty.erase(-3, -1));

    // ---- overlaps and touching endpoints ----
    IntervalTree t;
    t.insert(5, 9);
    assert(!t.empty());
    t.insert(1, 4);
    t.insert(3, 8);
    t.insert(10, 12);
    t.insert(1, 2);     // duplicate low bound, different high
    t.insert(4, 4);     // degenerate point interval

    assert(query(t, 0).empty());                       // before all intervals
    auto r3 = query(t, 3);
    assert(r3.size() == 3 && has(r3, 1, 4) && has(r3, 3, 8) && has(r3, 1, 2));
    auto r4 = query(t, 4);
    assert(r4.size() == 3 && has(r4, 1, 4) && has(r4, 3, 8) && has(r4, 4, 4));
    auto r9 = query(t, 9);
    assert(r9.size() == 1 && has(r9, 5, 9));           // touches right endpoint
    assert(query(t, 10).size() == 1);                  // touches left endpoint
    assert(query(t, 12).size() == 1);                  // touches right endpoint
    assert(query(t, 13).empty());                      // past the end

    // ---- erase ----
    assert(t.erase(3, 8));
    assert(!t.erase(3, 8));                            // already gone
    auto r3b = query(t, 3);
    assert(r3b.size() == 2 && !has(r3b, 3, 8));
    assert(t.erase(10, 12));
    assert(query(t, 10).empty() && query(t, 12).empty());
    assert(!t.erase(999, 1000));
    assert(t.erase(5, 9) && t.erase(1, 4) && t.erase(1, 2) && t.erase(4, 4));
    assert(t.empty());
    assert(query(t, 4).empty());

    // ---- randomized cross-check against brute force ----
    std::mt19937 rng(12345);
    IntervalTree big;
    std::vector<Interval> model;
    for (int i = 0; i < 300; ++i) {
        long long lo = static_cast<long long>(rng()) % 200;
        long long hi = lo + static_cast<long long>(rng()) % 60;
        big.insert(lo, hi);
        model.push_back({lo, hi});
    }
    auto brute = [&model](long long p) {
        std::vector<Interval> expect;
        for (const Interval& x : model)
            if (x.low <= p && p <= x.high) expect.push_back(x);
        std::sort(expect.begin(), expect.end(), cmp);
        return expect;
    };
    for (int i = 0; i < 300; ++i) {
        long long p = static_cast<long long>(rng()) % 300;
        assert(query(big, p) == brute(p));
    }
    for (int i = 0; i < 150; ++i) {                    // erase random half, re-verify
        size_t k = rng() % model.size();
        assert(big.erase(model[k].low, model[k].high));
        model.erase(model.begin() + static_cast<long long>(k));
    }
    for (int i = 0; i < 200; ++i) {
        long long p = static_cast<long long>(rng()) % 300;
        assert(query(big, p) == brute(p));
    }
    return 0; // all asserts passed
}
