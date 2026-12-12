#include <algorithm>
#include <cassert>
#include <cstddef>
#include <memory>
#include <tuple>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return std::tie(lo, hi) < std::tie(o.lo, o.hi); }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

// Centered interval tree: node splits on center x; cont holds intervals
// containing x. Intervals with hi < x go left, lo > x go right.
struct Node {
    int x;
    std::vector<Interval> cont;
    std::unique_ptr<Node> l, r;
};

class IntervalTree {
public:
    void insert(Interval iv) { insertNode(root_, iv); ++sz_; }
    bool erase(Interval iv) {
        if (!eraseNode(root_, iv)) return false;
        --sz_;
        return true;
    }
    std::vector<Interval> query(int p) const {  // all intervals with lo <= p <= hi
        std::vector<Interval> out;
        queryNode(root_.get(), p, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    bool empty() const { return sz_ == 0; }
    std::size_t size() const { return sz_; }

private:
    std::unique_ptr<Node> root_;
    std::size_t sz_ = 0;

    static void insertNode(std::unique_ptr<Node>& t, Interval iv) {
        if (!t) {
            t = std::make_unique<Node>();
            t->x = iv.lo + (iv.hi - iv.lo) / 2;
            t->cont.push_back(iv);
            return;
        }
        if (iv.hi < t->x) insertNode(t->l, iv);
        else if (iv.lo > t->x) insertNode(t->r, iv);
        else t->cont.push_back(iv);
    }

    static bool eraseNode(std::unique_ptr<Node>& t, Interval iv) {
        if (!t) return false;
        if (iv.hi < t->x) return eraseNode(t->l, iv);
        if (iv.lo > t->x) return eraseNode(t->r, iv);
        auto it = std::find(t->cont.begin(), t->cont.end(), iv);
        if (it == t->cont.end()) return false;
        t->cont.erase(it);
        return true;
    }

    static void queryNode(const Node* t, int p, std::vector<Interval>& out) {
        if (!t) return;
        if (p < t->x) {
            queryNode(t->l.get(), p, out);
            for (const auto& iv : t->cont)
                if (iv.lo <= p) out.push_back(iv);   // then hi >= x > p holds
        } else if (p > t->x) {
            queryNode(t->r.get(), p, out);
            for (const auto& iv : t->cont)
                if (iv.hi >= p) out.push_back(iv);   // then lo <= x < p holds
        } else {
            out.insert(out.end(), t->cont.begin(), t->cont.end());
        }
    }
};

int main() {
    // Empty tree.
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase({3, 7}));

    // Overlaps and endpoint touching (closed intervals: lo <= p <= hi).
    t.insert({1, 5});
    t.insert({3, 9});
    t.insert({6, 7});
    t.insert({8, 10});
    t.insert({12, 15});
    assert(t.size() == 5);

    assert((t.query(4) == std::vector<Interval>{{1, 5}, {3, 9}}));
    assert((t.query(6) == std::vector<Interval>{{3, 9}, {6, 7}}));
    assert((t.query(10) == std::vector<Interval>{{8, 10}}));    // touches right endpoint
    assert((t.query(12) == std::vector<Interval>{{12, 15}}));   // touches left endpoint
    assert((t.query(1) == std::vector<Interval>{{1, 5}}));
    assert((t.query(15) == std::vector<Interval>{{12, 15}}));
    assert(t.query(11).empty());                                 // gap, touches nothing

    // Erase removes intervals; missing erases return false.
    assert(t.erase({3, 9}));
    assert((t.query(4) == std::vector<Interval>{{1, 5}}));
    assert((t.query(9) == std::vector<Interval>{{8, 10}}));
    assert((t.query(6) == std::vector<Interval>{{6, 7}}));
    assert(!t.erase({3, 9}));      // already erased
    assert(!t.erase({100, 200}));  // never inserted
    assert(t.size() == 4);

    // Empty everything again.
    assert(t.erase({1, 5}));
    assert(t.erase({6, 7}));
    assert(t.erase({8, 10}));
    assert(t.erase({12, 15}));
    assert(t.empty());
    assert(t.query(5).empty());

    // Adjacent intervals must not overlap each other.
    t.insert({1, 2});
    t.insert({3, 4});
    assert((t.query(2) == std::vector<Interval>{{1, 2}}));
    assert((t.query(3) == std::vector<Interval>{{3, 4}}));

    return 0;
}
