#include <cassert>
#include <algorithm>
#include <vector>
#include <string>
#include <iostream>

struct Interval {
    int lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        std::vector<Interval> ints;
        std::vector<std::unique_ptr<Node>> ch;
        Node(int l, int h, std::vector<Interval> v)
            : lo(l), hi(h), maxHi(h), ints(std::move(v)) {
            for (auto& iv : ints) maxHi = std::max(maxHi, iv.hi);
            split();
        }
        void split() {
            if (ints.size() <= 8) return;
            int mid = (lo + hi) / 2;
            if (mid == lo) mid++;
            ch.resize(2);
            std::vector<Interval> left, right;
            for (auto& iv : ints)
                (iv.lo <= mid ? left : right).push_back(iv);
            if (left.empty() && right.empty()) return;
            if (!left.empty())  ch[0] = std::make_unique<Node>(lo, mid, std::move(left));
            if (!right.empty()) ch[1] = std::make_unique<Node>(mid + 1, hi, std::move(right));
        }
    };
    std::unique_ptr<Node> root_;
    static bool contains(const Node* n, int p) { return p >= n->lo && p <= n->hi; }
    static void collect(const Node* n, int p, std::vector<Interval>& out) {
        for (auto& iv : n->ints) if (iv.lo <= p && p <= iv.hi) out.push_back(iv);
        for (auto& c : n->ch) if (c && contains(c.get(), p)) collect(c.get(), p, out);
    }
    static bool remove(const Node* n, const Interval& iv, std::vector<Interval>& out) {
        for (size_t i = 0; i < n->ints.size(); i++) {
            if (n->ints[i] == iv) { out.push_back(n->ints[i]); return true; }
        }
        return false;
    }
    static bool erase(const Node* n, const Interval& iv) {
        // Remove from local list
        for (size_t i = 0; i < n->ints.size(); i++) {
            if (n->ints[i] == iv) {
                n->ints.erase(n->ints.begin() + i);
                n->maxHi = n->lo;
                for (auto& x : n->ints) n->maxHi = std::max(n->maxHi, x.hi);
                for (auto& c : n->ch) if (c) n->maxHi = std::max(n->maxHi, c->maxHi);
                return true;
            }
        }
        // Remove from children
        for (auto& c : n->ch) {
            if (c && contains(c.get(), iv.lo)) {
                if (erase(c.get(), iv)) {
                    if (c->ints.empty() && std::all_of(c->ch.begin(), c->ch.end(),
                        [](auto& x){ return !x || (x->ints.empty() && std::none_of(x->ch.begin(), x->ch.end(),
                            [](auto& y){ return y && !y->ints.empty(); })); })) {
                        // Could prune but skip for simplicity
                    }
                    n->maxHi = n->lo;
                    for (auto& x : n->ints) n->maxHi = std::max(n->maxHi, x.hi);
                    for (auto& cc : n->ch) if (cc) n->maxHi = std::max(n->maxHi, cc->maxHi);
                    return true;
                }
            }
        }
        return false;
    }
public:
    void insert(int lo, int hi) {
        if (lo > hi) std::swap(lo, hi);
        if (!root_) { root_ = std::make_unique<Node>(lo, hi, std::vector<Interval>{lo, hi}); return; }
        if (!contains(root_.get(), lo)) {
            int nlo = std::min(lo, root_->lo), nhi = std::max(hi, root_->hi);
            auto old = std::move(root_);
            root_ = std::make_unique<Node>(nlo, nhi, std::vector<Interval>{});
            root_->ch.push_back(std::move(old));
            root_->ch.push_back(std::make_unique<Node>(lo, hi, std::vector<Interval>{lo, hi}));
            root_->maxHi = nhi;
            return;
        }
        // Find correct leaf and insert
        auto* cur = root_.get();
        while (!cur->ch.empty()) {
            for (auto& c : cur->ch) if (c && contains(c.get(), lo)) { cur = c.get(); break; }
        }
        cur->ints.push_back({lo, hi});
        // Rebuild maxHi upward
        rebuildMax(root_.get(), lo);
    }
    void rebuildMax(Node* n, int hint) {
        n->maxHi = n->lo;
        for (auto& iv : n->ints) n->maxHi = std::max(n->maxHi, iv.hi);
        for (auto& c : n->ch) if (c) { rebuildMax(c.get(), hint); n->maxHi = std::max(n->maxHi, c->maxHi); }
    }
    bool erase(const Interval& iv) {
        if (!root_) return false;
        if (!contains(root_.get(), iv.lo)) return false;
        if (root_->hi < iv.lo || root_->lo > iv.hi) return false;
        return erase(root_.get(), iv);
    }
    std::vector<Interval> query(int p) const {
        std::vector<Interval> res;
        if (root_ && root_->maxHi >= p && contains(root_.get(), p))
            collect(root_.get(), p, res);
        std::sort(res.begin(), res.end());
        return res;
    }
    bool empty() const { return !root_; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());
    assert(!t.erase({1, 10}));

    // Insert and query overlaps
    t.insert(1, 10);
    t.insert(5, 15);
    t.insert(12, 20);
    t.insert(22, 30);
    t.insert(7, 8);

    auto q = t.query(7);
    assert(q.size() == 3);
    assert(std::find(q.begin(), q.end(), Interval{1,10}) != q.end());
    assert(std::find(q.begin(), q.end(), Interval{5,15}) != q.end());
    assert(std::find(q.begin(), q.end(), Interval{7,8}) != q.end());

    q = t.query(12);
    assert(q.size() == 3);
    assert(std::find(q.begin(), q.end(), Interval{5,15}) != q.end());
    assert(std::find(q.begin(), q.end(), Interval{12,20}) != q.end());

    // Touching endpoints (inclusive)
    q = t.query(10);
    assert(std::find(q.begin(), q.end(), Interval{1,10}) != q.end());
    q = t.query(15);
    assert(std::find(q.begin(), q.end(), Interval{5,15}) != q.end());
    q = t.query(20);
    assert(std::find(q.begin(), q.end(), Interval{12,20}) != q.end());

    // Point not covered
    q = t.query(0);
    assert(q.empty());
    q = t.query(31);
    assert(q.empty());
    q = t.query(11);
    // 11: overlaps [1,10]? no. [5,15]? yes. [12,20]? no. [7,8]? no.
    assert(q.size() == 1);

    // Erase
    assert(t.erase({7, 8}));
    q = t.query(7);
    assert(q.size() == 2); // [1,10] and [5,15]
    assert(!t.erase({100, 200})); // not in tree
    assert(t.erase({1, 10}));
    q = t.query(1);
    assert(q.empty());

    // Multiple identical intervals
    IntervalTree t2;
    t2.insert(3, 3);
    t2.insert(3, 3);
    q = t2.query(3);
    assert(q.size() == 2);
    assert(t2.erase({3, 3}));
    q = t2.query(3);
    assert(q.size() == 1);

    std::cout << "All tests passed.\n";
}
