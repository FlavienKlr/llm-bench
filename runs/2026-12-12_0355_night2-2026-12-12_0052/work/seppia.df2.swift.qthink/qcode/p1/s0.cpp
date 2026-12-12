#include <algorithm>
#include <cassert>
#include <memory>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
};

namespace {
struct Node {
    int center;
    std::vector<Interval> ivs;
    std::unique_ptr<Node> left, right;
    explicit Node(int c) : center(c) {}
};
}  // namespace

class IntervalTree {
public:
    void insert(int lo, int hi) {
        assert(lo <= hi);
        root_ = insertRec(std::move(root_), lo, hi);
    }

    bool erase(const Interval& iv) { return eraseRec(root_, iv); }

    // All stored intervals [l,h] with l <= p <= h.
    std::vector<Interval> query(int p) const {
        std::vector<Interval> res;
        const Node* n = root_.get();
        while (n) {
            for (const auto& iv : n->ivs)
                if (iv.lo <= p && p <= iv.hi) res.push_back(iv);
            if (p < n->center) n = n->left.get();
            else if (p > n->center) n = n->right.get();
            else break;  // p == center: subtree intervals end before / start after p
        }
        std::sort(res.begin(), res.end());
        return res;
    }

    bool empty() const { return !root_; }

private:
    std::unique_ptr<Node> root_;

    std::unique_ptr<Node> insertRec(std::unique_ptr<Node> n, int lo, int hi) {
        if (!n) n = std::make_unique<Node>((lo + hi) / 2);
        if (lo <= n->center && n->center <= hi) n->ivs.push_back({lo, hi});
        else if (hi < n->center) n->left = insertRec(std::move(n->left), lo, hi);
        else n->right = insertRec(std::move(n->right), lo, hi);
        return n;
    }

    bool eraseRec(std::unique_ptr<Node>& n, const Interval& iv) {
        if (!n) return false;
        if (iv.lo <= n->center && n->center <= iv.hi) {
            auto it = std::find(n->ivs.begin(), n->ivs.end(), iv);
            if (it != n->ivs.end()) { n->ivs.erase(it); return true; }
            return false;
        }
        return eraseRec(iv.hi < n->center ? n->right : n->left, iv);
    }
};

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());  // empty tree

    t.insert(1, 5);
    t.insert(2, 3);
    t.insert(6, 10);
    t.insert(10, 12);
    t.insert(5, 5);
    t.insert(5, 9);

    auto r = t.query(4);
    assert(r.size() == 2);
    assert(r == (std::vector<Interval>{{1, 5}, {2, 3}}));

    r = t.query(5);  // touching endpoints count as overlap
    assert(r.size() == 3);
    assert(r == (std::vector<Interval>{{1, 5}, {5, 5}, {5, 9}}));

    r = t.query(10);
    assert(r.size() == 2);
    assert(r == (std::vector<Interval>{{6, 10}, {10, 12}}));

    assert(t.query(3).size() == 2);  // [1,5] and [2,3]

    assert(t.erase({2, 3}));
    assert(!t.erase({2, 3}));        // already gone
    assert(!t.erase({7, 7}));        // never existed
    r = t.query(4);
    assert(r.size() == 1);
    assert(r == (std::vector<Interval>{{1, 5}}));

    assert(t.erase({1, 5}));
    assert(t.erase({5, 5}));
    assert(t.erase({5, 9}));
    assert(t.erase({6, 10}));
    assert(t.erase({10, 12}));
    assert(t.empty());
    assert(t.query(5).empty());
    assert(t.query(10).empty());

    return 0;
}
