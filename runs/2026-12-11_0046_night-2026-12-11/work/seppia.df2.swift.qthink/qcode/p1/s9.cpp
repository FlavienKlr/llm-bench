#include <cassert>
#include <algorithm>
#include <cstddef>
#include <iostream>
#include <memory>
#include <vector>

struct Interval {
    int lo, hi;  // closed interval [lo, hi]
};
inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}

namespace detail {

struct Node {
    std::vector<Interval> own;          // intervals that contain med
    int med = 0;                        // center point of this subtree
    std::unique_ptr<Node> l, r;         // intervals left of / right of med
};

// Rebuild a subtree from an unsorted vector of intervals (empty -> nullptr).
std::unique_ptr<Node> build(std::vector<Interval> v) {
    if (v.empty()) return nullptr;
    auto node = std::make_unique<Node>();
    std::size_t m = v.size() / 2;
    std::nth_element(v.begin(), v.begin() + m, v.end(),
                     [](const Interval& a, const Interval& b) { return a.hi < b.hi; });
    node->med = v[m].hi;                 // median of high ends keeps subtrees small
    std::vector<Interval> lv, rv;
    for (const Interval& iv : v) {
        if (iv.hi < node->med) lv.push_back(iv);
        else if (iv.lo > node->med) rv.push_back(iv);
        else node->own.push_back(iv);
    }
    node->l = build(std::move(lv));
    node->r = build(std::move(rv));
    return node;
}

void insertNode(Node* n, const Interval& iv) {
    if (iv.hi < n->med) {
        if (!n->l) n->l = build({iv});
        else insertNode(n->l.get(), iv);
    } else if (iv.lo > n->med) {
        if (!n->r) n->r = build({iv});
        else insertNode(n->r.get(), iv);
    } else {
        n->own.push_back(iv);
    }
}

// Only the left subtree can hold overlaps when p < med, else only the right.
void queryRec(const Node* n, int p, std::vector<Interval>& out) {
    if (!n) return;
    for (const Interval& iv : n->own)
        if (iv.lo <= p && p <= iv.hi) out.push_back(iv);
    if (p < n->med) queryRec(n->l.get(), p, out);
    else queryRec(n->r.get(), p, out);
}

void collect(const Node* n, std::vector<Interval>& out) {
    if (!n) return;
    out.insert(out.end(), n->own.begin(), n->own.end());
    collect(n->l.get(), out);
    collect(n->r.get(), out);
}

}  // namespace detail

class IntervalTree {
public:
    void insert(const Interval& iv) {
        if (!root_) root_ = detail::build({iv});
        else detail::insertNode(root_.get(), iv);
    }

    // Removes one occurrence; returns false if the interval is absent.
    bool erase(const Interval& iv) {
        std::vector<Interval> all;
        detail::collect(root_.get(), all);
        auto it = std::find(all.begin(), all.end(), iv);
        if (it == all.end()) return false;
        all.erase(it);
        root_ = detail::build(std::move(all));
        return true;
    }

    // All stored intervals [lo,hi] with lo <= p <= hi (endpoints count).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        detail::queryRec(root_.get(), p, out);
        std::sort(out.begin(), out.end(), [](const Interval& a, const Interval& b) {
            return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
        });
        return out;
    }

    bool empty() const { return root_ == nullptr; }
    std::size_t size() const {
        std::vector<Interval> all;
        detail::collect(root_.get(), all);
        return all.size();
    }

private:
    std::unique_ptr<detail::Node> root_;
};

static bool has(const std::vector<Interval>& v, Interval iv) {
    return std::find(v.begin(), v.end(), iv) != v.end();
}

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(-5).empty() && t.query(100).empty());
    assert(!t.erase({7, 9}));

    t.insert({1, 5});
    t.insert({6, 10});
    t.insert({3, 4});
    t.insert({12, 20});
    t.insert({0, 0});
    t.insert({1, 5});  // duplicate
    assert(!t.empty() && t.size() == 6);

    auto q = t.query(5);                 // [1,5] twice + [3,4]
    assert(q.size() == 3 && has(q, {1, 5}) && has(q, {3, 4}));
    assert(!has(q, {6, 10}) && !has(q, {0, 0}));
    assert(t.query(0).size() == 1 && has(t.query(0), {0, 0}));
    assert(t.query(1).size() == 2);      // touching left endpoints
    assert(t.query(3).size() == 3);      // strictly inside
    assert(t.query(10).size() == 1 && has(t.query(10), {6, 10}));
    assert(t.query(11).empty());         // gap between 10 and 12
    assert(t.query(12).size() == 1 && t.query(20).size() == 1);

    assert(t.erase({1, 5}));
    assert(t.size() == 5 && t.query(5).size() == 2);
    assert(t.erase({1, 5}));
    assert(t.size() == 4 && t.query(1).empty() && t.query(5).size() == 1);
    assert(t.erase({3, 4}));
    assert(t.query(3).empty() && t.query(4).empty());
    assert(!t.erase({99, 100}));
    assert(t.query(8).size() == 1 && has(t.query(8), {6, 10}));

    assert(t.erase({6, 10}) && t.erase({12, 20}) && t.erase({0, 0}));
    assert(t.empty() && t.size() == 0);
    assert(t.query(5).empty());

    // stress: randomized build/erase/query against brute force
    std::vector<Interval> ref;
    IntervalTree s;
    for (int i = 0; i < 200; ++i) {
        Interval iv{i % 50, (i * 7) % 50 + 3};
        if (iv.lo <= iv.hi) { s.insert(iv); ref.push_back(iv); }
    }
    for (int i = 0; i < 200; i += 7) {
        Interval iv{i % 50, (i * 7) % 50 + 3};
        auto it = std::find(ref.begin(), ref.end(), iv);
        assert(s.erase(iv) == (it != ref.end()));
        if (it != ref.end()) ref.erase(it);
    }
    for (int p = -2; p <= 60; ++p) {
        std::size_t brute = 0;
        for (const Interval& iv : ref) brute += (iv.lo <= p && p <= iv.hi);
        assert(s.query(p).size() == brute);
    }
    assert(s.size() == ref.size());

    std::cout << "all tests passed\n";
    return 0;
}
