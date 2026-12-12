#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>
#include <memory>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        return lo < o.lo || (lo == o.lo && hi < o.hi);
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv;
    int maxHi;
    int leftSize = 0;
    std::unique_ptr<Node> left, right;
    Node(Interval iv) : iv(std::move(iv)), maxHi(iv.hi) {}
};

class IntervalTree {
    std::unique_ptr<Node> root_;
    int sz_ = 0;

    static int lsz(const Node* n) { return n ? n->leftSize : 0; }
    static int mhi(const Node* n) { return n ? n->maxHi : INT32_MIN; }

    void pullup(Node* n) {
        if (!n) return;
        n->maxHi = n->iv.hi;
        n->leftSize = lsz(n->left);
        if (n->right) {
            n->maxHi = std::max(n->maxHi, n->right->maxHi);
            n->leftSize += lsz(n->right);
        }
    }

    std::unique_ptr<Node> insert(std::unique_ptr<Node> node, Interval iv) {
        if (!node) { sz_++; return std::make_unique<Node>(std::move(iv)); }
        if (iv < node->iv) {
            node->left = insert(std::move(node->left), std::move(iv));
        } else {
            node->right = insert(std::move(node->right), std::move(iv));
        }
        node->leftSize += 1 + (node->right ? 1 : 0);
        node->maxHi = std::max({node->iv.hi, mhi(node->left), mhi(node->right)});
        return node;
    }

    std::unique_ptr<Node> erase_(std::unique_ptr<Node> node, const Interval& iv) {
        if (!node) return nullptr;
        if (node->iv == iv) {
            sz_--;
            auto left = std::move(node->left);
            auto right = std::move(node->right);
            if (!right) { node->leftSize = 0; return left; }
            if (!left) return std::move(right);
            // find min in right subtree
            Node* cur = right.get();
            while (cur->left) cur = cur->left.get();
            node->iv = cur->iv;
            Interval replacement = cur->iv;
            // We need to remove replacement from right subtree
            // Use recursive erase on right
            auto newRight = eraseRight(right, replacement);
            node->right = std::move(newRight);
            node->left = std::move(left);
            node->leftSize = 1 + lsz(node->left) + lsz(node->right);
            node->maxHi = std::max({node->iv.hi, mhi(node->left.get()), mhi(node->right.get())});
            return node;
        }
        if (iv < node->iv) {
            node->left = erase_(std::move(node->left), iv);
        } else {
            node->right = erase_(std::move(node->right), iv);
        }
        if (node) {
            node->leftSize = 1 + lsz(node->left) + lsz(node->right);
            node->maxHi = std::max({node->iv.hi, mhi(node->left.get()), mhi(node->right.get())});
        }
        return node;
    }

    std::unique_ptr<Node> eraseRight(std::unique_ptr<Node> node, const Interval& target) {
        if (!node) return nullptr;
        if (node->iv == target) {
            auto left = std::move(node->left);
            auto right = std::move(node->right);
            if (!right) return left;
            if (!left) return right;
            Node* cur = right.get();
            while (cur->left) cur = cur->left.get();
            node->iv = cur->iv;
            Interval rep = cur->iv;
            node->right = eraseRight(std::move(right), rep);
            node->left = std::move(left);
            node->leftSize = 1 + lsz(node->left) + lsz(node->right);
            node->maxHi = std::max({node->iv.hi, mhi(node->left.get()), mhi(node->right.get())});
            return node;
        }
        if (target < node->iv) {
            node->left = eraseRight(std::move(node->left), target);
        } else {
            node->right = eraseRight(std::move(node->right), target);
        }
        node->leftSize = 1 + lsz(node->left) + lsz(node->right);
        node->maxHi = std::max({node->iv.hi, mhi(node->left.get()), mhi(node->right.get())});
        return node;
    }

    void collectOverlapping(const Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->left && pt <= node->left->maxHi) {
            collectOverlapping(node->left.get(), pt, out);
        }
        if (node->iv.lo <= pt && pt <= node->iv.hi) {
            out.push_back(node->iv);
        }
        if (node->right && node->iv.lo <= pt) {
            collectOverlapping(node->right.get(), pt, out);
        }
    }

public:
    void insert(Interval iv) { root_ = insert(std::move(root_), std::move(iv)); }

    bool erase(const Interval& iv) {
        if (!contains(root_.get(), iv)) return false;
        root_ = erase_(std::move(root_), iv);
        return true;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        collectOverlapping(root_.get(), pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }

    int size() const { return sz_; }

private:
    static bool contains(const Node* node, const Interval& iv) {
        if (!node) return false;
        if (node->iv == iv) return true;
        if (iv < node->iv) return contains(node->left.get(), iv);
        return contains(node->right.get(), iv);
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        auto r = t.query(0);
        assert(r.empty());
        assert(t.size() == 0);
        assert(!t.erase({5, 10}));
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({6, 10});
        t.insert({3, 8});
        t.insert({0, 1});
        assert(t.size() == 4);

        auto r = t.query(4);
        // [1,5] and [3,8] overlap point 4
        assert(r.size() == 2);
        assert(r[0] == Interval({1, 5}));
        assert(r[1] == Interval({3, 8}));
    }

    // Touching endpoints (point == lo or hi counts as overlap)
    {
        IntervalTree t;
        t.insert({2, 4});
        t.insert({4, 6});
        t.insert({6, 8});

        // Point 4 overlaps [2,4] and [4,6]
        auto r = t.query(4);
        assert(r.size() == 2);

        // Point 6 overlaps [4,6] and [6,8]
        r = t.query(6);
        assert(r.size() == 2);

        // Point 8 overlaps [6,8]
        r = t.query(8);
        assert(r.size() == 1);

        // Point 1 overlaps nothing
        r = t.query(1);
        assert(r.empty());

        // Point 0 overlaps nothing
        r = t.query(0);
        assert(r.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({0, 2});
        assert(t.size() == 4);

        assert(t.erase({3, 8}));
        assert(t.size() == 3);

        auto r = t.query(4);
        // [1,5] overlaps 4, [3,8] erased, [6,10] does not
        assert(r.size() == 1);
        assert(r[0] == Interval({1, 5}));

        // Erase non-existent
        assert(!t.erase({7, 9}));
        assert(t.size() == 3);

        // Erase remaining
        assert(t.erase({1, 5}));
        assert(t.erase({6, 10}));
        assert(t.erase({0, 2}));
        assert(t.size() == 0);
        r = t.query(5);
        assert(r.empty());
    }

    // Duplicates
    {
        IntervalTree t;
        t.insert({3, 7});
        t.insert({3, 7});
        t.insert({3, 7});
        assert(t.size() == 3);

        auto r = t.query(5);
        assert(r.size() == 3);

        assert(t.erase({3, 7}));
        assert(t.size() == 2);
        r = t.query(5);
        assert(r.size() == 2);

        assert(t.erase({3, 7}));
        assert(t.erase({3, 7}));
        assert(t.size() == 0);
    }

    // Point outside all intervals
    {
        IntervalTree t;
        t.insert({10, 20});
        t.insert({30, 40});
        assert(t.query(0).empty());
        assert(t.query(25).empty());
        assert(t.query(100).empty());
        assert(t.query(10).size() == 1);
        assert(t.query(20).size() == 1);
        assert(t.query(30).size() == 1);
        assert(t.query(40).size() == 1);
    }

    std::cout << "All tests passed.\n";
}
