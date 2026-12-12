// Interval tree over half-open intervals [lo, hi).
// Supports insert, erase and query(p): all stored intervals with
// lo <= p < hi.  Intervals merely *touching* p are NOT reported
// (half-open convention): [a, b) does not overlap the point b.
#include <cassert>
#include <cstddef>
#include <algorithm>
#include <initializer_list>
#include <memory>
#include <vector>

struct Interval {
    int lo, hi; // invariant: lo < hi
};

inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}
inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}

class IntervalTree {
    struct Node {
        int center;                          // split point of this node
        std::vector<Interval> here;          // intervals containing center
        std::unique_ptr<Node> left, right;   // subtrees hold: hi <= center / lo > center
        explicit Node(int c) : center(c) {}
    };
    std::unique_ptr<Node> root_;
    std::size_t size_ = 0;

    static bool overlaps(const Interval& iv, int p) {
        return iv.lo <= p && p < iv.hi;
    }

    void insert(std::unique_ptr<Node>& node, const Interval& iv) {
        if (!node) {
            node = std::make_unique<Node>(iv.lo + (iv.hi - iv.lo) / 2);
            node->here.push_back(iv);
            ++size_;
            return;
        }
        if (overlaps(iv, node->center)) {   // interval contains center
            node->here.push_back(iv);
            ++size_;
        } else if (iv.hi <= node->center) {
            insert(node->left, iv);
        } else {
            insert(node->right, iv);
        }
    }

    void collect(const Node* node, int p, std::vector<Interval>& out) const {
        if (!node) return;
        for (const Interval& iv : node->here)
            if (overlaps(iv, p)) out.push_back(iv);
        if (p < node->center)
            collect(node->left.get(), p, out);
        else if (p > node->center)
            collect(node->right.get(), p, out);
        // p == node->center: neither subtree can hold an interval overlapping p.
    }

    bool erase(std::unique_ptr<Node>& node, const Interval& iv) {
        if (!node) return false;
        if (overlaps(iv, node->center)) {
            auto it = std::find(node->here.begin(), node->here.end(), iv);
            if (it == node->here.end()) return false;
            node->here.erase(it);
            --size_;
            return true;
        }
        return iv.hi <= node->center
             ? erase(node->left, iv) : erase(node->right, iv);
    }

public:
    void insert(const Interval& iv) {
        assert(iv.lo < iv.hi);           // empty intervals are rejected
        insert(root_, iv);
    }
    bool erase(const Interval& iv) { return erase(root_, iv); }

    // All intervals overlapping the point p, returned in sorted order.
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_.get(), p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }
};

static std::vector<Interval> V(std::initializer_list<Interval> xs) {
    return std::vector<Interval>(xs);
}

int main() {
    // ---- empty tree ----
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty());
    assert(!t.erase({7, 9}));

    // ---- basic overlap and touching endpoints (half-open) ----
    t.insert({1, 5});
    t.insert({5, 10});
    assert(t.size() == 2 && !t.empty());
    assert(t.query(1) == V({{1, 5}}));   // lo endpoint is inside
    assert(t.query(4) == V({{1, 5}}));
    assert(t.query(5) == V({{5, 10}}));  // 5 touches end of [1,5): excluded
    assert(t.query(9) == V({{5, 10}}));
    assert(t.query(0).empty());          // before everything
    assert(t.query(10).empty());         // hi endpoint is excluded
    assert(t.query(999).empty());

    // ---- many intervals covering one point ----
    t.insert({0, 100});
    t.insert({3, 7});
    t.insert({5, 12});
    t.insert({7, 9});
    assert(t.size() == 6);
    assert(t.query(6) == V({{0, 100}, {3, 7}, {5, 10}, {5, 12}}));
    assert(t.query(7) == V({{0, 100}, {5, 10}, {5, 12}, {7, 9}}));
    assert(t.query(90) == V({{0, 100}})); // spanning interval, other side
    assert(t.query(1) == V({{0, 100}, {1, 5}}));

    // ---- erase ----
    assert(t.erase({5, 12}));
    assert(!t.erase({5, 12}));           // already gone
    assert(!t.erase({1, 6}));            // never inserted
    assert(t.size() == 5);
    assert(t.query(6) == V({{0, 100}, {3, 7}, {5, 10}}));
    assert(t.erase({0, 100}));
    assert(t.query(90).empty());
    assert(t.size() == 4);

    // ---- duplicates ----
    t.insert({4, 6});
    t.insert({4, 6});
    assert(t.size() == 6);
    assert(t.query(5) == V({{3, 7}, {4, 6}, {4, 6}, {5, 10}}));
    assert(t.erase({4, 6}));             // removes one copy
    assert(t.size() == 5);
    assert(t.query(5) == V({{3, 7}, {4, 6}, {5, 10}}));

    // ---- randomized stress test against a brute-force model ----
    unsigned s = 2463534242u;
    auto rnd = [&s]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; };
    IntervalTree st;
    std::vector<Interval> model;
    auto brute = [&](int p) {
        std::vector<Interval> e;
        for (const auto& iv : model)
            if (iv.lo <= p && p < iv.hi) e.push_back(iv);
        std::sort(e.begin(), e.end());
        return e;
    };
    for (int i = 0; i < 200; ++i) {
        int lo = (int)(rnd() % 50), hi = lo + 1 + (int)(rnd() % 10);
        st.insert({lo, hi});
        model.push_back({lo, hi});
    }
    for (int i = 0; i < 300; ++i) {
        int p = (int)(rnd() % 70);
        assert(st.query(p) == brute(p));
    }
    for (std::size_t i = 0; i < model.size(); ++i)
        if (i % 3 == 0) {
            assert(st.erase(model[i]));
            model.erase(std::find(model.begin(), model.end(), model[i]));
        }
    for (int i = 0; i < 100; ++i) {
        int p = (int)(rnd() % 70);
        assert(st.query(p) == brute(p));
    }
    assert(st.size() == model.size());
    for (const auto& iv : model) assert(st.erase(iv));
    assert(st.empty() && st.query(35).empty());

    return 0;
}
