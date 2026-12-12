// Interval tree: an augmented binary search tree over inclusive intervals.
// Supports insert, erase and query(p) = every interval with lo <= p <= hi.
// Two intervals "touch" when one's hi equals the other's lo; with inclusive
// semantics both of them overlap a point query at that value.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <random>
#include <utility>
#include <vector>

struct Interval {
    int lo = 0;
    int hi = 0;
};

class IntervalTree {
public:
    using Iv = Interval;

    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { destroy(root_); }

    bool insert(Iv iv) { return insertRec(root_, iv); }   // false: already present
    bool erase(Iv iv) { return eraseRec(root_, iv); }      // true: it was present
    std::vector<Iv> queryPoint(int p) const {              // sorted by (lo, hi)
        std::vector<Iv> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end(),
                  [](const Iv& a, const Iv& b) { return less(a, b); });
        return out;
    }
    bool empty() const { return root_ == nullptr; }
    std::size_t size() const { return size_; }

private:
    struct Node {
        Iv iv;
        int maxEnd;                       // largest hi stored in this subtree
        Node* left = nullptr;
        Node* right = nullptr;
        explicit Node(Iv i) : iv(i), maxEnd(i.hi) {}
    };
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static bool less(const Iv& a, const Iv& b) {
        return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
    }
    void refresh(Node* n) {               // recompute maxEnd after a deletion
        int m = n->iv.hi;
        if (n->left) m = std::max(m, n->left->maxEnd);
        if (n->right) m = std::max(m, n->right->maxEnd);
        n->maxEnd = m;
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
    bool insertRec(Node*& cur, Iv iv) {
        if (!cur) { cur = new Node(iv); ++size_; return true; }
        if (iv.lo == cur->iv.lo && iv.hi == cur->iv.hi) return false;
        if (less(iv, cur->iv)) insertRec(cur->left, iv);
        else insertRec(cur->right, iv);
        cur->maxEnd = std::max(cur->maxEnd, iv.hi);
        return true;
    }
    bool eraseRec(Node*& cur, Iv iv) {
        if (!cur) return false;
        if (less(iv, cur->iv)) {
            bool done = eraseRec(cur->left, iv);
            if (done) refresh(cur);
            return done;
        }
        if (less(cur->iv, iv)) {
            bool done = eraseRec(cur->right, iv);
            if (done) refresh(cur);
            return done;
        }
        Node* dead = cur;
        if (!dead->left) cur = dead->right;
        else if (!dead->right) cur = dead->left;
        else {
            Node* s = dead->right;                    // in-order successor
            while (s->left) s = s->left;
            dead->iv = s->iv;                         // copy it up, then unlink
            eraseRec(dead->right, s->iv);
            refresh(dead);
        }
        --size_;
        delete dead;
        return true;
    }
    void collect(const Node* n, int p, std::vector<Iv>& out) const {
        if (!n || p > n->maxEnd) return;              // whole subtree ends early
        collect(n->left, p, out);
        if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
        if (n->iv.lo <= p) collect(n->right, p, out); // else all keys right are > p
    }
};

int main() {
    // ---- empty tree ----
    IntervalTree empty;
    assert(empty.empty());
    assert(empty.size() == 0);
    assert(empty.queryPoint(0).empty());
    assert(empty.queryPoint(-100).empty());
    assert(!empty.erase({3, 4}));

    // ---- overlaps ----
    IntervalTree t;
    t.insert({1, 5});
    t.insert({6, 9});
    t.insert({8, 12});
    t.insert({20, 25});
    assert(t.size() == 4 && !t.empty());
    assert(!t.insert({8, 12}));                       // duplicates rejected
    assert(t.size() == 4);
    auto at = [&](int p) { return t.queryPoint(p); };
    assert(at(0).empty());
    assert(at(1).size() == 1 && at(5).size() == 1);
    assert(at(6).size() == 1 && at(12).size() == 1);
    assert(at(8).size() == 2);                        // [6,9] and [8,12]
    assert(at(13).empty() && at(19).empty());
    assert(at(25).size() == 1 && at(26).empty());

    // ---- touching endpoints ----
    IntervalTree touch;
    touch.insert({1, 3});
    touch.insert({3, 5});
    touch.insert({5, 7});
    assert(touch.queryPoint(0).empty());
    assert(touch.queryPoint(2).size() == 1);
    assert(touch.queryPoint(3).size() == 2);
    assert(touch.queryPoint(4).size() == 1);
    assert(touch.queryPoint(5).size() == 2);
    touch.insert({7, 7});                             // degenerate interval
    assert(touch.queryPoint(7).size() == 2);
    assert(touch.queryPoint(6).size() == 1);

    // ---- erase ----
    assert(t.erase({20, 25}) && t.size() == 3);
    assert(at(20).empty());
    assert(!t.erase({20, 25}) && !t.erase({99, 100}));
    assert(at(8).size() == 2);
    assert(t.erase({8, 12}));
    assert(at(8).size() == 1 && at(12).empty());
    assert(t.erase({1, 5}));
    assert(at(1).empty() && at(5).empty());
    assert(t.size() == 1 && at(7).size() == 1);       // only [6,9] left
    assert(t.erase({6, 9}) && t.empty());
    assert(t.queryPoint(7).empty());

    // ---- randomized cross-check against brute force ----
    std::mt19937 rng(20240517u);
    auto sorted = [](std::vector<Interval> v) {
        std::sort(v.begin(), v.end(), [](const Interval& a, const Interval& b) {
            return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
        });
        return v;
    };
    for (int round = 0; round < 40; ++round) {
        IntervalTree it;
        std::vector<Interval> ref;
        while ((int)ref.size() < 50) {
            int lo = (int)(rng() % 25);
            Interval iv{lo, lo + (int)(rng() % 5)};
            bool dup = false;
            for (const Interval& r : ref)
                dup = dup || (r.lo == iv.lo && r.hi == iv.hi);
            if (dup) continue;
            assert(it.insert(iv));
            ref.push_back(iv);
        }
        assert(it.size() == ref.size());
        for (int p = 0; p <= 32; ++p) {
            std::vector<Interval> want;
            for (const Interval& r : ref)
                if (r.lo <= p && p <= r.hi) want.push_back(r);
            assert(it.queryPoint(p) == sorted(want));
        }
        std::vector<Interval> keep;                   // erase every other one
        for (std::size_t i = 0; i < ref.size(); ++i) {
            if (i % 2 == 0) assert(it.erase(ref[i]));
            else keep.push_back(ref[i]);
        }
        ref.swap(keep);
        assert(it.size() == ref.size() && ref.size() == 25);
        for (int p = 0; p <= 32; ++p) {
            std::vector<Interval> want;
            for (const Interval& r : ref)
                if (r.lo <= p && p <= r.hi) want.push_back(r);
            assert(it.queryPoint(p) == sorted(want));
        }
    }
    std::cout << "all tests passed\n";
    return 0;
}
