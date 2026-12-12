#include <algorithm>
#include <cassert>
#include <cstdio>
#include <memory>
#include <random>
#include <vector>

struct Interval {
    int lo, hi, id;
    bool operator==(const Interval& o) const {
        return lo == o.lo && hi == o.hi && id == o.id;
    }
};

// Centered interval tree over closed integer intervals.
// Each node stores a center point c and three lists:
//   left : intervals with hi <  c
//   mid  : intervals with lo <= c <= hi
//   right: intervals with lo >  c
class IntervalTree {
    struct Node {
        int center = 0;
        std::vector<Interval> left, mid, right;
        std::unique_ptr<Node> l, r;
    };
    std::unique_ptr<Node> root_;
    int size_ = 0;

    static int pickCenter(const std::vector<Interval>& ivs) {
        std::vector<int> mids;
        mids.reserve(ivs.size());
        for (const auto& iv : ivs) mids.push_back(iv.lo + (iv.hi - iv.lo) / 2);
        std::sort(mids.begin(), mids.end());
        return mids[mids.size() / 2];
    }

    static std::unique_ptr<Node> build(std::vector<Interval> ivs) {
        if (ivs.empty()) return nullptr;
        auto n = std::make_unique<Node>();
        n->center = pickCenter(ivs);
        for (auto& iv : ivs) {
            if (iv.hi < n->center)      n->left.push_back(iv);
            else if (iv.lo > n->center) n->right.push_back(iv);
            else                        n->mid.push_back(iv);
        }
        n->l = build(n->left);
        n->r = build(n->right);
        return n;
    }

    static void insertDown(Node* n, const Interval& iv) {
        if (iv.hi < n->center) {
            n->left.push_back(iv);
            n->l = build(n->left);          // rebuild child to stay balanced
        } else if (iv.lo > n->center) {
            n->right.push_back(iv);
            n->r = build(n->right);
        } else {
            n->mid.push_back(iv);
        }
    }

    static bool eraseDown(Node* n, const Interval& iv) {
        if (!n) return false;
        auto strip = [](std::vector<Interval>& v) {
            auto it = std::find(v.begin(), v.end(), iv);
            if (it == v.end()) return false;
            v.erase(it);
            return true;
        };
        if (strip(n->mid)) return true;
        if (iv.hi < n->center) return eraseDown(n->l.get(), iv);
        if (iv.lo > n->center) return eraseDown(n->r.get(), iv);
        return false;
    }

    static void queryDown(const Node* n, int p, std::vector<Interval>& out) {
        if (!n) return;
        for (const auto& iv : n->mid)                 // straddle the center
            if (iv.lo <= p && p <= iv.hi) out.push_back(iv);
        if (p < n->center) {
            for (const auto& iv : n->left)
                if (iv.lo <= p && p <= iv.hi) out.push_back(iv);
            queryDown(n->l.get(), p, out);
        } else if (p > n->center) {
            for (const auto& iv : n->right)
                if (iv.lo <= p && p <= iv.hi) out.push_back(iv);
            queryDown(n->r.get(), p, out);
        }
        // p == center: left/right lists cannot overlap p; mid was checked.
    }

public:
    void insert(Interval iv) {
        if (!root_) root_ = build({iv});
        else        insertDown(root_.get(), iv);
        ++size_;
    }

    bool erase(const Interval& iv) {
        if (!eraseDown(root_.get(), iv)) return false;
        --size_;
        return true;
    }

    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        queryDown(root_.get(), p, out);
        std::sort(out.begin(), out.end(),
                  [](const Interval& a, const Interval& b) { return a.id < b.id; });
        return out;
    }

    int  size()  const { return size_; }
    bool empty() const { return size_ == 0; }
};

static std::vector<int> idsOf(const std::vector<Interval>& v) {
    std::vector<int> r;
    for (const auto& iv : v) r.push_back(iv.id);
    return r;
}

int main() {
    IntervalTree t;

    // empty tree
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase({1, 2, 1}));

    t.insert({1, 5, 1});
    t.insert({3, 7, 2});
    t.insert({10, 12, 3});
    t.insert({-2, 0, 4});
    t.insert({4, 4, 5});                     // degenerate point interval
    assert(t.size() == 5);

    assert((idsOf(t.query(4))  == std::vector<int>{1, 2, 5})); // interior point
    assert((idsOf(t.query(5))  == std::vector<int>{1, 2}));     // touching endpoint
    assert((idsOf(t.query(0))  == std::vector<int>{4}));        // touching endpoint
    assert((idsOf(t.query(-2)) == std::vector<int>{4}));        // touching endpoint
    assert(t.query(8).empty());                                  // gap between intervals

    // erase
    assert(t.erase({1, 5, 1}));
    assert(!t.erase({1, 5, 1}));              // erasing twice fails
    assert(t.size() == 4);
    assert((idsOf(t.query(4)) == std::vector<int>{2, 5}));
    assert((idsOf(t.query(5)) == std::vector<int>{2}));
    assert(t.query(1).empty());               // [1,5] was the only hit there

    // remove everything
    assert(t.erase({-2, 0, 4}));
    assert(t.erase({3, 7, 2}));
    assert(t.erase({4, 4, 5}));
    assert(t.erase({10, 12, 3}));
    assert(t.empty());
    assert(t.query(4).empty());

    // brute-force cross-check on pseudo-random data
    IntervalTree big;
    std::vector<Interval> all;
    std::mt19937 rng(12345);
    for (int i = 0; i < 60; ++i) {
        int a = static_cast<int>(rng() % 40);
        int b = a + static_cast<int>(rng() % 15);
        Interval iv{a, b, i};
        all.push_back(iv);
        big.insert(iv);
    }
    for (int p = -5; p <= 60; ++p) {
        std::vector<int> expect;
        for (const auto& iv : all)
            if (iv.lo <= p && p <= iv.hi) expect.push_back(iv.id);
        assert((idsOf(big.query(p)) == expect));
    }
    for (const auto& iv : all) assert(big.erase(iv));
    assert(big.empty());

    std::puts("All tests passed.");
    return 0;
}
