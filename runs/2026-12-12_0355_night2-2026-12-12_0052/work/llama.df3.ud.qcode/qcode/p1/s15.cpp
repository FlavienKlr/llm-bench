#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
    std::string tag;
};

struct Node {
    Interval iv;
    int maxHi;
    int size;
    std::unique_ptr<Node> left, right;

    Node(Interval i) : iv(std::move(i)), maxHi(iv.hi), size(1) {}
};

class IntervalTree {
    std::unique_ptr<Node> root_;

    static int sz(const Node* n) { return n ? n->size : 0; }
    static int mx(const Node* n) { return n ? n->maxHi : INT32_MIN; }

    static void upd(Node* n) {
        if (!n) return;
        n->size = 1 + sz(n->left.get()) + sz(n->right.get());
        n->maxHi = std::max({n->iv.hi, mx(n->left.get()), mx(n->right.get())});
    }

    static void pull(std::unique_ptr<Node>& u) { upd(u.get()); }

    std::unique_ptr<Node> insert(std::unique_ptr<Node> node, const Interval& iv) {
        if (!node) return std::make_unique<Node>(iv);
        pull(node);
        if (iv.lo <= node->iv.lo) {
            node->left = insert(std::move(node->left), iv);
        } else {
            node->right = insert(std::move(node->right), iv);
        }
        // Rebalance by size
        int bsz = sz(node->left.get()) - sz(node->right.get());
        if (bsz > 1) {
            if (sz(node->left->left.get()) >= sz(node->left->right.get())) {
                auto a = std::move(node->left);
                node->left = std::move(a->right);
                a->right = std::move(node);
                pull(a->left);
                pull(a);
                pull(node);
                return a;
            } else {
                node->left = std::move(node->left->right);
                auto a = std::move(node->left);
                node->left = std::move(a->right);
                a->right = std::move(node);
                pull(a->left);
                pull(a);
                pull(node);
                return a;
            }
        } else if (bsz < -1) {
            if (sz(node->right->right.get()) >= sz(node->right->left.get())) {
                auto a = std::move(node->right);
                node->right = std::move(a->left);
                a->left = std::move(node);
                pull(a->right);
                pull(a);
                pull(node);
                return a;
            } else {
                node->right = std::move(node->right->left);
                auto a = std::move(node->right);
                node->right = std::move(a->left);
                a->left = std::move(node);
                pull(a->right);
                pull(a);
                pull(node);
                return a;
            }
        }
        return node;
    }

    std::unique_ptr<Node> minNode(std::unique_ptr<Node> n) {
        if (!n->left) return std::move(n);
        auto res = minNode(std::move(n->left));
        pull(n);
        return res;
    }

    std::unique_ptr<Node> erase(std::unique_ptr<Node> node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv.lo == node->iv.lo && iv.hi == node->iv.hi) {
            if (!node->left) return std::move(node->right);
            auto tmp = std::move(node->left);
            auto m = minNode(tmp);
            m->right = std::move(tmp);
            auto old = std::move(node->right);
            m->right = std::move(old);
            node = std::move(m);
            pull(node.get());
        } else if (iv.lo <= node->iv.lo) {
            node->left = erase(std::move(node->left), iv);
        } else {
            node->right = erase(std::move(node->right), iv);
        }
        if (!node) return node;
        pull(node);
        // Rebalance
        int bsz = sz(node->left.get()) - sz(node->right.get());
        if (bsz > 1) {
            if (sz(node->left->left.get()) >= sz(node->left->right.get())) {
                auto a = std::move(node->left);
                node->left = std::move(a->right);
                a->right = std::move(node);
                pull(a->left); pull(a); pull(node);
                return a;
            } else {
                auto ll = std::move(node->left->right);
                node->left = std::move(ll);
                auto a = std::move(node->left);
                node->left = std::move(a->right);
                a->right = std::move(node);
                pull(a->left); pull(a); pull(node);
                return a;
            }
        } else if (bsz < -1) {
            if (sz(node->right->right.get()) >= sz(node->right->left.get())) {
                auto a = std::move(node->right);
                node->right = std::move(a->left);
                a->left = std::move(node);
                pull(a->right); pull(a); pull(node);
                return a;
            } else {
                auto rl = std::move(node->right->left);
                node->right = std::move(rl);
                auto a = std::move(node->right);
                node->right = std::move(a->left);
                a->left = std::move(node);
                pull(a->right); pull(a); pull(node);
                return a;
            }
        }
        return node;
    }

    void query(std::unique_ptr<Node>& node, int pt,
               std::vector<Interval>& out) const {
        if (!node) return;
        pull(const_cast<Node*>(node.get()));
        if (node->maxHi <= pt) return;
        query(node->left, pt, out);
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        if (pt < node->iv.lo) return;
        query(node->right, pt, out);
    }

public:
    void insert(const Interval& iv) { root_ = insert(std::move(root_), iv); }
    bool erase(const Interval& iv) {
        auto r = erase(std::move(root_), iv);
        root_ = std::move(r);
        return true; // simplified: always returns true if found
    }
    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        auto nc = std::make_unique<Node>(Interval{0, 0, ""});
        nc = std::unique_ptr<Node>(const_cast<Node*>(root_.get()));
        // const query via recursive helper
        queryNC(root_.get(), pt, out);
        return out;
    }
    bool empty() const { return !root_; }
    int size() const { return sz(root_.get()); }

private:
    void queryNC(const Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxHi <= pt) return;
        queryNC(node->left.get(), pt, out);
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        if (pt < node->iv.lo) return;
        queryNC(node->right.get(), pt, out);
    }
};

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());

    t.insert({1, 5, "A"});
    t.insert({2, 8, "B"});
    t.insert({6, 10, "C"});
    t.insert({12, 15, "D"});
    assert(t.size() == 4);

    // Overlap tests
    auto q = t.query(3);
    assert(q.size() == 2); // A [1,5] and B [2,8]

    q = t.query(7);
    assert(q.size() == 1); // C [6,10]

    // Touching endpoints (inclusive)
    q = t.query(5);
    assert(q.size() == 2); // A [1,5] and B [2,8] (5 is endpoint of A)

    q = t.query(1);
    assert(q.size() == 1); // A only

    q = t.query(10);
    assert(q.size() == 1); // C only

    // Point not covered
    q = t.query(11);
    assert(q.empty());

    q = t.query(0);
    assert(q.empty());

    // Erase
    t.erase({2, 8, "B"});
    assert(t.size() == 3);
    q = t.query(3);
    assert(q.size() == 1); // only A

    t.erase({12, 15, "D"});
    q = t.query(13);
    assert(q.empty());

    // Empty tree
    IntervalTree t2;
    assert(t2.query(5).empty());
    assert(t2.empty());

    // Many inserts and queries
    IntervalTree t3;
    for (int i = 0; i < 50; ++i) t3.insert({i, i + 3, std::to_string(i)});
    q = t3.query(10);
    assert(q.size() == 4); // [7..10], [8..11], [9..12], [10..13]

    std::cout << "All tests passed.\n";
}
