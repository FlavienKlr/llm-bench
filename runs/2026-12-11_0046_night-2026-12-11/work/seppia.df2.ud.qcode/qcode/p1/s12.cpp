#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <memory>

struct Interval {
    int lo, hi;
};

struct Node {
    Interval iv;
    int maxEnd;
    int leftSz = 0, rightSz = 0;
    std::unique_ptr<Node> left, right;
    explicit Node(Interval i) : iv(i), maxEnd(i.hi) {}
};

class IntervalTree {
    std::unique_ptr<Node> root_;

    static int sz(const std::unique_ptr<Node>& n) { return n ? n->leftSz + n->rightSz + 1 : 0; }
    static int maxE(const std::unique_ptr<Node>& n) { return n ? n->maxEnd : INT32_MIN; }
    static void pull(Node* n) {
        if (!n) return;
        n->maxEnd = std::max({n->iv.hi, maxE(n->left), maxE(n->right)});
        n->leftSz = sz(n->left);
        n->rightSz = sz(n->right);
    }

    void rotate(Node*& n) {
        if (!n) return;
        rotate(n->left);
        rotate(n->right);
        int d = sz(n->right) - sz(n->left);
        if (d > 1) {
            auto r = std::move(n->right);
            if (sz(r->left) > sz(r->right)) std::swap(r->left, r->right);
            n->right = std::move(r->left);
            r->left = std::move(n);
            pull(r->left.get());
            pull(r.get());
            n = std::move(r);
        } else if (d < -1) {
            auto l = std::move(n->left);
            if (sz(l->right) > sz(l->left)) std::swap(l->left, l->right);
            n->left = std::move(l->right);
            l->right = std::move(n);
            pull(l->right.get());
            pull(l.get());
            n = std::move(l);
        }
    }

    std::unique_ptr<Node> insert(std::unique_ptr<Node> n, Interval iv) {
        if (!n) return std::make_unique<Node>(iv);
        if (iv.lo <= n->iv.lo) {
            n->left = insert(std::move(n->left), iv);
        } else {
            n->right = insert(std::move(n->right), iv);
        }
        pull(n.get());
        rotate(n);
        return n;
    }

    void collect(const Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (n->iv.lo <= pt && pt <= n->iv.hi) out.push_back(n->iv);
        // Must check right subtree: maxEnd could still have overlaps
        if (n->left && pt <= maxE(n->left)) collect(n->left.get(), pt, out);
        if (n->right) collect(n->right.get(), pt, out);
    }

    bool remove(Node*& n, const Interval& iv) {
        if (!n) return false;
        if (iv.lo == n->iv.lo && iv.hi == n->iv.hi) {
            if (!n->left && !n->right) { n = nullptr; return true; }
            if (!n->left) { n = std::move(n->right); return true; }
            if (!n->right) { n = std::move(n->left); return true; }
            // Two children: replace with in-order successor (min of right)
            auto* cur = n->right.get();
            while (cur->left) cur = cur->left.get();
            n->iv = cur->iv;
            remove(n->right, n->iv);
            pull(n);
            return true;
        }
        if (iv.lo <= n->iv.lo) {
            if (remove(n->left, iv)) { pull(n); return true; }
        }
        if (remove(n->right, iv)) { pull(n); return true; }
        return false;
    }

public:
    void insert(Interval iv) { root_ = insert(std::move(root_), iv); }
    bool erase(Interval iv) { return remove(root_, iv); }
    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        collect(root_.get(), pt, out);
        return out;
    }
    bool empty() const { return !root_; }
    size_t size() const { return sz(root_); }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(t.size() == 0);

    // Basic overlaps
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({6, 10});
    t.insert({12, 15});
    assert(!t.empty());
    assert(t.size() == 4);

    auto res = t.query(4);
    // [1,5] and [3,8] overlap point 4
    assert(res.size() == 2);
    for (auto& iv : res) assert(iv.lo <= 4 && 4 <= iv.hi);

    res = t.query(7);
    // [3,8] and [6,10]
    assert(res.size() == 2);

    res = t.query(1);
    // [1,5]
    assert(res.size() == 1);
    assert(res[0].lo == 1 && res[0].hi == 5);

    res = t.query(13);
    assert(res.size() == 1);
    assert(res[0].lo == 12);

    // Touching endpoints (closed intervals)
    IntervalTree t2;
    t2.insert({1, 3});
    t2.insert({3, 5});
    t2.insert({5, 7});
    res = t2.query(3);
    assert(res.size() == 2);
    res = t2.query(5);
    assert(res.size() == 2);
    res = t2.query(0);
    assert(res.empty());
    res = t2.query(7);
    assert(res.size() == 1);

    // Erase
    assert(t2.erase({3, 5}));
    assert(t2.size() == 2);
    res = t2.query(3);
    assert(res.size() == 2); // [1,3] and [5,7] don't touch 3? [1,3] yes, [5,7] no
    // Actually point 3 is in [1,3] only, [5,7] doesn't contain 3
    // Let me re-check: [1,3] contains 3, [5,7] does not
    assert(res.size() == 1);
    res = t2.query(6);
    assert(res.size() == 1);

    // Erase nonexistent
    assert(!t2.erase({100, 200}));
    assert(t2.size() == 2);

    // Erase all, tree becomes empty
    assert(t2.erase({1, 3}));
    assert(t2.erase({5, 7}));
    assert(t2.empty());
    assert(t2.query(3).empty());

    // Insert after emptying
    IntervalTree t3;
    t3.insert({10, 20});
    t3.insert({15, 25});
    t3.insert({22, 30});
    res = t3.query(20);
    assert(res.size() == 2);
    res = t3.query(21);
    assert(res.size() == 1); // only [15,25]
    res = t3.query(23);
    assert(res.size() == 2); // [15,25] and [22,30]

    std::cout << "All tests passed.\n";
}
