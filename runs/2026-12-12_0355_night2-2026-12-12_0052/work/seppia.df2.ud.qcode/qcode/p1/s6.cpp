#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    Interval iv;
    int maxHi;
    int sz;
    std::unique_ptr<Node> left, right;
    Node(Interval iv) : iv(iv), maxHi(iv.hi), sz(1) {}
};

class IntervalTree {
    std::unique_ptr<Node> root_;

    int sz(const Node* n) const { return n ? n->sz : 0; }
    int mx(const Node* n) const { return n ? n->maxHi : INT32_MIN; }

    void pull(Node* n) {
        n->sz = 1 + sz(n->left.get()) + sz(n->right.get());
        n->maxHi = n->iv.hi;
        if (n->left)  n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }

    std::unique_ptr<Node> build(std::vector<Interval> ivs, size_t l, size_t r) {
        if (l >= r) return nullptr;
        size_t m = l + (r - l) / 2;
        auto node = std::make_unique<Node>(ivs[m]);
        node->left  = build(ivs, l, m);
        node->right = build(ivs, m + 1, r);
        pull(node.get());
        return node;
    }

    void rebuild(Node* n) {
        if (!n) return;
        std::vector<Interval> ivs;
        flatten(n.get(), ivs);
        size_t s = ivs.size();
        *n = std::move(*build(ivs, 0, s));
    }

    void flatten(const Node* n, std::vector<Interval>& out) const {
        if (!n) return;
        flatten(n->left.get(), out);
        out.push_back(n->iv);
        flatten(n->right.get(), out);
    }

    void insertImpl(std::unique_ptr<Node>& node, Interval iv) {
        if (!node) { node = std::make_unique<Node>(iv); return; }
        if (iv < node->iv) {
            insertImpl(node->left, iv);
        } else {
            insertImpl(node->right, iv);
        }
        pull(node.get());
        if (sz(node->left.get()) > 4 * sz(node.get()) ||
            sz(node->right.get()) > 4 * sz(node.get())) {
            std::vector<Interval> ivs;
            flatten(node.get(), ivs);
            std::sort(ivs.begin(), ivs.end());
            node = build(ivs, 0, ivs.size());
        }
    }

    void eraseImpl(Node* node, const Interval& iv) {
        if (!node) return;
        if (node->iv.lo == iv.lo && node->iv.hi == iv.hi) {
            std::vector<Interval> ivs;
            flatten(node, ivs);
            for (auto it = ivs.begin(); it != ivs.end(); ++it) {
                if (it->lo == iv.lo && it->hi == iv.hi) { ivs.erase(it); break; }
            }
            *node = std::move(*build(ivs, 0, ivs.size()));
            return;
        }
        eraseImpl(node->left.get(), iv);
        eraseImpl(node->right.get(), iv);
        pull(node);
    }

    void queryImpl(const Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (mx(node) < pt) return;
        queryImpl(node->left.get(), pt, out);
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        queryImpl(node->right.get(), pt, out);
    }

public:
    void insert(Interval iv) { insertImpl(root_, iv); }
    void erase(Interval iv)  { eraseImpl(root_.get(), iv); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        queryImpl(root_.get(), pt, res);
        return res;
    }

    bool empty() const { return !root_; }
    int  size()  const { return sz(root_.get()); }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        assert(t.query(5).empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({6, 7});
        assert(!t.empty());
        assert(t.size() == 4);

        auto r1 = t.query(4); // overlaps {1,5} and {3,8}
        assert(r1.size() == 2);
        auto r2 = t.query(11); // overlaps {10,15}
        assert(r2.size() == 1);
        auto r3 = t.query(6); // overlaps {3,8},{6,7},{10,15}? no. {1,5}? no.
        // {3,8} yes, {6,7} yes
        assert(r3.size() == 2);
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 6});
        t.insert({6, 9});
        auto r = t.query(3); // overlaps both {1,3} and {3,6}
        assert(r.size() == 2);
        auto r2 = t.query(6); // overlaps {3,6} and {6,9}
        assert(r2.size() == 2);
        auto r3 = t.query(0); // no overlap
        assert(r3.empty());
        auto r4 = t.query(10); // no overlap
        assert(r4.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({2, 5});
        t.insert({4, 8});
        t.insert({12, 20});
        assert(t.query(4).size() == 3);
        t.erase({2, 5});
        assert(t.size() == 3);
        auto r = t.query(4); // {1,10},{4,8},{12,20}? no. => {1,10},{4,8}
        assert(r.size() == 2);
        t.erase({1, 10});
        auto r2 = t.query(4); // {4,8}
        assert(r2.size() == 1);
        t.erase({12, 20});
        auto r3 = t.query(15);
        assert(r3.empty());
    }

    // Many inserts
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i)
            t.insert({i * 2, i * 2 + 3});
        assert(t.size() == 50);
        auto r = t.query(20);
        // intervals [i*2, i*2+3] where i*2<=20<=i*2+3 => 17<=i*2+3 and i*2<=20
        // i*2 >= 17 => i>=8.5 => i>=9? No: 20<=i*2+3 => i*2>=17 => i>=9 (ceil)
        // i*2<=20 => i<=10
        // i in {9,10}: [18,21],[20,23]
        assert(r.size() == 2);
        for (int i = 0; i < 50; ++i)
            t.erase({i * 2, i * 2 + 3});
        assert(t.empty());
        assert(t.query(20).empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
