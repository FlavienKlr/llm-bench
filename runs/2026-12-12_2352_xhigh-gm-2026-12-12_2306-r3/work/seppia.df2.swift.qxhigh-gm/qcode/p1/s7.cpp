#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>

// Closed interval [lo, hi] with lo <= hi.
struct Interval {
    long long lo, hi;
    bool operator<(const Interval& o) const { return lo != o.lo ? lo < o.lo : hi < o.hi; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    bool touches(long long p) const { return lo <= p && p <= hi; }
};

// Centered interval tree: every node owns one center point and stores all of
// its intervals that cover that center (sorted by lo). Intervals entirely
// left/right of the center go to the left/right subtree, so insert and
// point-query cost O(log n + k); erase rebuilds when a node empties out.
class IntervalTree {
    struct Node {
        long long center;
        std::vector<Interval> centered;              // sorted by (lo, hi)
        std::unique_ptr<Node> left, right;
        explicit Node(long long c) : center(c) {}
    };
    using Ptr = std::unique_ptr<Node>;
    Ptr root;
    std::size_t n_ = 0;

    static Ptr build(std::vector<Interval> iv) {
        if (iv.empty()) return nullptr;
        std::sort(iv.begin(), iv.end());
        std::vector<long long> cs;
        cs.reserve(iv.size());
        for (const auto& x : iv) cs.push_back(x.lo + (x.hi - x.lo) / 2);
        std::size_t m = iv.size() / 2;
        std::nth_element(cs.begin(), cs.begin() + m, cs.end());
        Ptr node = std::make_unique<Node>(cs[m]);
        const long long c = node->center;
        std::vector<Interval> lo, hi;
        for (const auto& x : iv) {
            if (x.lo <= c && c <= x.hi) node->centered.push_back(x);
            else if (x.hi < c) lo.push_back(x);
            else hi.push_back(x);
        }
        node->left = build(std::move(lo));
        node->right = build(std::move(hi));
        return node;
    }

    // Node that must hold iv if iv is present, nullptr otherwise.
    Node* locate(Node* node, const Interval& iv) const {
        while (node) {
            if (iv.lo <= node->center && node->center <= iv.hi) {
                auto it = std::lower_bound(node->centered.begin(), node->centered.end(), iv);
                return (it != node->centered.end() && *it == iv) ? node : nullptr;
            }
            node = (iv.hi < node->center) ? node->left.get() : node->right.get();
        }
        return nullptr;
    }

    void collect(const Node* node, std::vector<Interval>& out) const {
        if (!node) return;
        out.insert(out.end(), node->centered.begin(), node->centered.end());
        collect(node->left.get(), out);
        collect(node->right.get(), out);
    }

    void queryRec(const Node* node, long long p, std::vector<Interval>& out) const {
        if (!node) return;
        for (const Interval& iv : node->centered) {
            if (iv.lo > p) break;
            if (iv.hi >= p) out.push_back(iv);
        }
        if (p <= node->center) queryRec(node->left.get(), p, out);
        if (p >= node->center) queryRec(node->right.get(), p, out);
    }

public:
    void insert(Interval iv) {
        ++n_;
        if (!root) { root = build({iv}); return; }
        Node* node = root.get();
        while (true) {
            if (iv.lo <= node->center && node->center <= iv.hi) {
                node->centered.insert(
                    std::upper_bound(node->centered.begin(), node->centered.end(), iv), iv);
                return;
            }
            Ptr& child = (iv.hi < node->center) ? node->left : node->right;
            if (!child) { child = build({iv}); return; }
            node = child.get();
        }
    }

    bool erase(const Interval& iv) {
        Node* node = locate(root.get(), iv);
        if (!node) return false;
        std::vector<Interval>& v = node->centered;
        v.erase(std::lower_bound(v.begin(), v.end(), iv));
        if (--n_ == 0) { root.reset(); return true; }
        if (v.empty()) {                       // node is gone; re-center the tree
            std::vector<Interval> all;
            collect(root.get(), all);
            root = build(std::move(all));
        }
        return true;
    }

    void query(long long p, std::vector<Interval>& out) const {
        out.clear();
        queryRec(root.get(), p, out);
        std::sort(out.begin(), out.end());
    }

    std::size_t size() const { return n_; }
    bool empty() const { return n_ == 0; }
};

static std::vector<Interval> brute(const std::vector<Interval>& ivs, long long p) {
    std::vector<Interval> r;
    for (const auto& iv : ivs) if (iv.touches(p)) r.push_back(iv);
    std::sort(r.begin(), r.end());
    return r;
}

int main() {
    IntervalTree t;
    std::vector<Interval> got;

    // --- empty tree ---
    assert(t.empty() && t.size() == 0);
    t.query(7, got);
    assert(got.empty());
    assert(!t.erase(Interval{1, 2}));

    // --- inserts and plain overlaps ---
    t.insert({1, 5}); t.insert({2, 3}); t.insert({6, 9}); t.insert({5, 5}); t.insert({-3, 0});
    assert(t.size() == 5);
    t.query(-1, got);  assert(got == std::vector<Interval>{Interval{-3, 0}});
    t.query(0, got);   assert(got.size() == 1);                 // only [-3,0]
    t.query(2, got);   assert(got.size() == 2);                 // [1,5] and [2,3]
    t.query(5, got);   assert(got.size() == 2);                 // [1,5] and [5,5]
    t.query(10, got);  assert(got.empty());

    // --- touching endpoints: [4,7] and [7,10] both contain 7 ---
    IntervalTree u;
    u.insert({4, 7}); u.insert({7, 10});
    u.query(7, got);  assert(got.size() == 2);
    u.query(6, got);  assert(got.size() == 1 && got[0] == Interval{4, 7});
    u.query(8, got);  assert(got.size() == 1 && got[0] == Interval{7, 10});
    u.query(3, got);  assert(got.empty());
    u.query(11, got); assert(got.empty());

    // --- erase ---
    assert(t.erase({2, 3}));
    assert(t.size() == 4);
    t.query(2, got);  assert(got.size() == 1);
    assert(!t.erase({2, 3}));                                  // already removed
    assert(!t.erase({100, 200}));                              // never present
    assert(t.erase({-3, 0}));                                  // empties a node -> rebuild
    t.query(0, got);  assert(got.empty());
    t.query(6, got);  assert(got.size() == 1 && got[0] == Interval{6, 9});
    t.erase({1, 5}); t.erase({5, 5}); t.erase({6, 9});
    assert(t.empty() && t.size() == 0);
    t.query(5, got);  assert(got.empty());

    // --- cross-check against brute force, inserts and erases mixed ---
    std::vector<Interval> all, keep;
    for (int i = 0; i < 300; ++i) {
        long long lo = (i * 37) % 500, hi = lo + (i * 13) % 25;
        all.push_back({lo, hi});
        if (i % 4) keep.push_back({lo, hi});
    }
    IntervalTree b;
    for (const auto& iv : all) b.insert(iv);
    assert(b.size() == all.size());
    for (int p = -2; p <= 530; ++p) { b.query(p, got); assert(got == brute(all, p)); }
    for (std::size_t i = 0; i < all.size(); ++i)
        if (i % 4 == 0) assert(b.erase(all[i]));
    assert(b.size() == keep.size());
    for (int p = -2; p <= 530; ++p) { b.query(p, got); assert(got == brute(keep, p)); }

    std::cout << "all tests passed\n";
    return 0;
}
