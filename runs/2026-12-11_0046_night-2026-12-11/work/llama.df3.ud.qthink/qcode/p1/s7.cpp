// Interval tree: a BST keyed by interval order (lo,hi), augmented with the
// maximum hi of each subtree.  Supports insert / erase / query(point) ->
// all stored [lo,hi] with lo <= point <= hi (closed: touching endpoints do
// count as overlapping).
#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <random>
#include <tuple>
#include <utility>
#include <vector>
namespace itree {

struct Interval {
    int lo = 0;
    int hi = 0;
};
inline bool operator<(const Interval& a, const Interval& b) {
    return std::tie(a.lo, a.hi) < std::tie(b.lo, b.hi);
}
inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}

class IntervalTree {
public:
    void insert(int lo, int hi) {
        assert(lo <= hi);
        root_ = insertRec(std::move(root_), lo, hi);
        ++size_;
    }
    // Removes one stored copy of [lo,hi]; false if it was not present.
    bool erase(int lo, int hi) {
        assert(lo <= hi);
        bool found = false;
        root_ = eraseRec(std::move(root_), lo, hi, found);
        if (found) --size_;
        return found;
    }
    std::vector<Interval> query(int point) const {
        std::vector<Interval> out;
        collect(root_.get(), point, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    int size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }
    void clear() noexcept { root_.reset(); size_ = 0; }

private:
    struct Node {
        Interval iv;
        int mx = 0;  // max hi over this subtree
        std::unique_ptr<Node> l, r;
    };
    static void pull(Node* n) {
        int m = n->iv.hi;
        if (n->l && n->l->mx > m) m = n->l->mx;
        if (n->r && n->r->mx > m) m = n->r->mx;
        n->mx = m;
    }
    std::unique_ptr<Node> insertRec(std::unique_ptr<Node> t, int lo, int hi) {
        if (!t) {
            auto n = std::make_unique<Node>();
            n->iv = Interval{lo, hi};
            n->mx = hi;
            return n;
        }
        if (Interval{lo, hi} < t->iv) t->l = insertRec(std::move(t->l), lo, hi);
        else t->r = insertRec(std::move(t->r), lo, hi);
        pull(t.get());
        return t;
    }
    std::unique_ptr<Node> eraseRec(std::unique_ptr<Node> t, int lo, int hi, bool& found) {
        if (!t) return nullptr;
        const Interval key{lo, hi};
        if (key < t->iv) t->l = eraseRec(std::move(t->l), lo, hi, found);
        else if (t->iv < key) t->r = eraseRec(std::move(t->r), lo, hi, found);
        else if (!t->l) { found = true; return std::move(t->r); }
        else if (!t->r) { found = true; return std::move(t->l); }
        else {  // two children: splice in the predecessor (max of left subtree)
            Node* p = t->l.get();
            while (p->r) p = p->r.get();
            const Interval pred = p->iv;
            t->iv = pred;
            bool ignored = false;
            t->l = eraseRec(std::move(t->l), pred.lo, pred.hi, ignored);
            found = true;
        }
        pull(t.get());
        return t;
    }
    void collect(const Node* t, int p, std::vector<Interval>& out) const {
        if (!t || t->mx < p) return;  // whole subtree ends before p
        collect(t->l.get(), p, out);
        if (t->iv.lo <= p && p <= t->iv.hi) out.push_back(t->iv);
        if (t->iv.lo <= p) collect(t->r.get(), p, out);  // right keys are >= lo
    }
    std::unique_ptr<Node> root_;
    int size_ = 0;
};

}  // namespace itree
using namespace itree;
namespace {
void testEmptyTree() {
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(-1000).empty() && t.query(0).empty() && t.query(1000).empty());
    assert(!t.erase(1, 5) && !t.erase(0, 0));
    t.insert(2, 2);
    assert(t.size() == 1 && !t.empty());
    t.clear();
    assert(t.empty() && t.query(2).empty() && !t.erase(2, 2));
}
void testOverlapsAndTouchingEndpoints() {
    IntervalTree t;
    const std::vector<std::pair<int,int>> ivs{{1,5},{5,9},{-3,-1},{0,0},{1,100},{-10,-10}};
    for (const auto& p : ivs) t.insert(p.first, p.second);
    assert(t.size() == 6);
    assert(t.query(-11).empty() && t.query(101).empty());   // outside everything
    assert(t.query(-10).size() == 1);                       // degenerate point
    assert(t.query(-4).empty());                            // gap before [-3,-1]
    assert(t.query(-3).size() == 1 && t.query(-1).size() == 1);
    const auto at0 = t.query(0);
    assert(at0.size() == 1 && at0[0] == Interval{0, 0});
    assert(t.query(1).size() == 2);                         // [1,5] and [1,100]
    assert(t.query(5).size() == 3);                         // 5 touches both sides
    assert(t.query(6).size() == 2 && t.query(9).size() == 2);
    assert(t.query(10).size() == 1 && t.query(100).size() == 1);
    const std::vector<Interval> want{Interval{1,5}, Interval{1,100}, Interval{5,9}};
    assert(t.query(5) == want);                             // sorted output
}
void testErase() {
    const std::vector<std::pair<int,int>> ivs{{1,5},{5,9},{2,3},{10,20},{-4,-2}};
    IntervalTree t;
    for (const auto& p : ivs) t.insert(p.first, p.second);
    assert(t.size() == 5);
    assert(t.erase(5, 9) && !t.erase(5, 9));                // removed exactly once
    assert(t.size() == 4);
    assert(t.query(2).size() == 2 && t.query(3).size() == 2);
    assert(t.query(4).size() == 1);                         // [1,5] survives
    assert(t.query(6).empty() && t.query(9).empty());       // [5,9] is gone
    assert(t.query(10).size() == 1 && t.query(-4).size() == 1);
    assert(!t.erase(100, 200) && t.size() == 4);
    IntervalTree u;                                         // empty it, then reuse
    for (const auto& p : ivs) u.insert(p.first, p.second);
    for (const auto& p : ivs) assert(u.erase(p.first, p.second));
    assert(u.empty() && u.query(0).empty() && !u.erase(1, 5));
    u.insert(0, 10);
    assert(u.query(-1).empty() && u.query(0).size() == 1 && u.query(10).size() == 1);
}
void testDuplicates() {
    IntervalTree t;
    t.insert(3,7); t.insert(3,7); t.insert(3,7);
    assert(t.size() == 3 && t.query(5).size() == 3 && t.query(7).size() == 3);
    assert(t.erase(3, 7) && t.size() == 2 && t.query(5).size() == 2);
    assert(!t.erase(3, 8));
    t.insert(2, 9);
    assert(t.query(7).size() == 3 && t.query(8).size() == 1 && t.query(9).size() == 1);
}
void testRandomizedAgainstBruteForce() {
    std::mt19937 rng(20240607u);
    std::uniform_int_distribution<int> point(-20, 20), len(0, 6);
    IntervalTree t;
    std::vector<std::pair<int,int>> ref;
    for (int step = 0; step < 5000; ++step) {
        const int op = static_cast<int>(rng() % 3);
        if (op == 0 || ref.empty()) {
            const int a = point(rng), b = a + len(rng);
            t.insert(a, b); ref.push_back({a, b});
        } else if (op == 1) {  // erase a stored interval
            const auto e = ref[rng() % ref.size()];
            assert(t.erase(e.first, e.second));
            for (auto it = ref.begin(); it != ref.end(); ++it)
                if (*it == e) { ref.erase(it); break; }
        } else {               // query a random point
            const int p = point(rng);
            std::vector<Interval> want;
            for (const auto& e : ref) if (e.first <= p && p <= e.second) want.push_back({e.first, e.second});
            std::sort(want.begin(), want.end());
            assert(t.query(p) == want);
        }
        assert(t.size() == static_cast<int>(ref.size()));
    }
}
}  // namespace
int main() {
    testEmptyTree();
    testOverlapsAndTouchingEndpoints();
    testErase();
    testDuplicates();
    testRandomizedAgainstBruteForce();
    std::cout << "all interval-tree tests passed\n";
    return 0;
}
