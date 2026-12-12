#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>
#include <memory>

struct Interval {
    int lo, hi;
    Interval(int l = 0, int h = 0) : lo(l), hi(h) {}
    bool contains(int pt) const { return lo <= pt && pt <= hi; }
};

struct Node {
    Interval interval;
    int max_end;
    int size;
    std::unique_ptr<Node> left, right;
    Node(const Interval& iv) : interval(iv), max_end(iv.hi), size(1) {}
};

class IntervalTree {
    std::unique_ptr<Node> root_;

    static int sz(const std::unique_ptr<Node>& n) { return n ? n->size : 0; }
    static int mx(const std::unique_ptr<Node>& n) { return n ? n->max_end : INT32_MIN; }

    void pull_up(Node* n) {
        n->size = 1 + sz(n->left) + sz(n->right);
        n->max_end = n->interval.hi;
        if (n->left)  n->max_end = std::max(n->max_end, n->left->max_end);
        if (n->right) n->max_end = std::max(n->max_end, n->right->max_end);
    }

    std::unique_ptr<Node> insert_impl(std::unique_ptr<Node> node, const Interval& iv) {
        if (!node) return std::make_unique<Node>(iv);
        if (iv.lo <= node->interval.lo) {
            node->left = insert_impl(std::move(node->left), iv);
        } else {
            node->right = insert_impl(std::move(node->right), iv);
        }
        pull_up(node.get());
        return node;
    }

    std::unique_ptr<Node> erase_impl(std::unique_ptr<Node> node, const Interval& iv) {
        if (!node) return nullptr;
        if (node->interval.lo == iv.lo && node->interval.hi == iv.hi) {
            if (!node->left) return std::move(node->right);
            if (!node->right) return std::move(node->left);
            // find in-order successor (min of right subtree)
            Node* succ = node->right.get();
            while (succ->left) succ = succ->left.get();
            node->interval = succ->interval;
            node->right = erase_impl(std::move(node->right), succ->interval);
        } else if (iv.lo <= node->interval.lo) {
            node->left = erase_impl(std::move(node->left), iv);
        } else {
            node->right = erase_impl(std::move(node->right), iv);
        }
        if (node) pull_up(node.get());
        return node;
    }

    void query_impl(const Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->max_end < pt) return;
        if (node->left) query_impl(node->left.get(), pt, out);
        if (node->interval.contains(pt)) out.push_back(node->interval);
        // only go right if left subtree can't contain more or right subtree could
        if (!node->left || node->left->max_end < pt) {
            // already covered left
        }
        if (node->right) {
            if (!node->left || node->left->interval.lo > node->interval.lo) {
                query_impl(node->right.get(), pt, out);
            }
        }
    }

public:
    IntervalTree() = default;

    void insert(const Interval& iv) {
        root_ = insert_impl(std::move(root_), iv);
    }

    void erase(const Interval& iv) {
        root_ = erase_impl(std::move(root_), iv);
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        // Proper query: visit all nodes, prune by max_end
        query_all(root_.get(), pt, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }

private:
    void query_all(const Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->max_end < pt) return; // no interval in this subtree extends to pt
        // Check left subtree: could contain intervals overlapping pt
        if (node->left) query_all(node->left.get(), pt, out);
        // Check current node
        if (node->interval.contains(pt)) out.push_back(node->interval);
        // Check right subtree only if needed
        if (node->right) {
            // The right subtree contains intervals with lo > node->interval.lo
            // They might still contain pt
            query_all(node->right.get(), pt, out);
        }
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        t.insert(Interval(3, 8));
        t.insert(Interval(6, 10));
        t.insert(Interval(12, 15));
        assert(!t.empty());

        auto res = t.query(4);
        // Intervals containing 4: [1,5], [3,8]
        assert(res.size() == 2);

        res = t.query(7);
        // Intervals containing 7: [3,8], [6,10]
        assert(res.size() == 2);

        res = t.query(1);
        // [1,5]
        assert(res.size() == 1);

        res = t.query(13);
        // [12,15]
        assert(res.size() == 1);

        res = t.query(20);
        assert(res.empty());
    }

    // Touching endpoints (inclusive intervals)
    {
        IntervalTree t;
        t.insert(Interval(1, 3));
        t.insert(Interval(3, 6));
        t.insert(Interval(6, 9));

        auto res = t.query(3);
        // [1,3] and [3,6] both contain 3
        assert(res.size() == 2);

        res = t.query(6);
        // [3,6] and [6,9] both contain 6
        assert(res.size() == 2);

        res = t.query(0);
        assert(res.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        t.insert(Interval(3, 8));
        t.insert(Interval(6, 10));
        t.insert(Interval(12, 15));

        t.erase(Interval(3, 8));
        auto res = t.query(4);
        // Only [1,5] contains 4 now
        assert(res.size() == 1);
        assert(res[0].lo == 1 && res[0].hi == 5);

        res = t.query(7);
        // Only [6,10] contains 7
        assert(res.size() == 1);
        assert(res[0].lo == 6 && res[0].hi == 10);

        t.erase(Interval(1, 5));
        t.erase(Interval(6, 10));
        t.erase(Interval(12, 15));
        assert(t.empty());
        assert(t.query(4).empty());
    }

    // Erase root and re-insert
    {
        IntervalTree t;
        t.insert(Interval(10, 20));
        t.insert(Interval(5, 15));
        t.erase(Interval(10, 20));
        t.insert(Interval(1, 3));
        auto res = t.query(2);
        assert(res.size() == 1);
        assert(res[0].lo == 1 && res[0].hi == 3);
    }

    // Many intervals
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i) {
            t.insert(Interval(i * 2, i * 2 + 5));
        }
        auto res = t.query(10);
        for (auto& iv : res) {
            assert(iv.contains(10));
        }
        // Verify no false negatives
        for (int i = 0; i < 50; ++i) {
            Interval iv(i * 2, i * 2 + 5);
            if (iv.contains(10)) {
                bool found = false;
                for (auto& r : res) {
                    if (r.lo == iv.lo && r.hi == iv.hi) { found = true; break; }
                }
                assert(found);
            }
        }
    }

    std::cout << "All tests passed.\n";
    return 0;
}
