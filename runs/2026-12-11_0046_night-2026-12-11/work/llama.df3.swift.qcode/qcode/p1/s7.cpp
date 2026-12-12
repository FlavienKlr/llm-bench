#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <set>
#include <utility>
#include <vector>

struct Interval {
    int lo, hi;
    int id;
    bool operator<(const Interval& o) const {
        if (lo != o.lo) return lo < o.lo;
        if (hi != o.hi) return hi < o.hi;
        return id < o.id;
    }
    bool operator==(const Interval& o) const {
        return lo == o.lo && hi == o.hi && id == o.id;
    }
};

class IntervalTree {
    struct Node;
    using NodePtr = std::unique_ptr<Node>;

    struct Node {
        Interval iv;
        int max_end;
        NodePtr left, right;
        Node(Interval iv) : iv(std::move(iv)), max_end(iv.hi) {}
    };

    NodePtr root;

    void update_max(Node* n) {
        n->max_end = n->iv.hi;
        if (n->left)
            n->max_end = std::max(n->max_end, n->left->max_end);
        if (n->right)
            n->max_end = std::max(n->max_end, n->right->max_end);
    }

    NodePtr insert_impl(NodePtr node, const Interval& iv) {
        if (!node) return std::make_unique<Node>(iv);
        if (iv < node->iv) {
            node->left = insert_impl(std::move(node->left), iv);
        } else {
            node->right = insert_impl(std::move(node->right), iv);
        }
        update_max(node.get());
        return node;
    }

    // find the minimum node in subtree
    Node* find_min(Node* node) const {
        while (node->left) node = node->left.get();
        return node;
    }

    NodePtr erase_impl(NodePtr node, const Interval& iv) {
        if (!node) return nullptr;
        if (node->iv == iv) {
            // found the node to erase
            if (!node->left) return std::move(node->right);
            if (!node->right) return std::move(node->left);
            // two children: replace with in-order successor
            Node* succ = find_min(node->right.get());
            node->iv = succ->iv;
            node->right = erase_impl(std::move(node->right), succ->iv);
            update_max(node.get());
            return node;
        }
        if (iv < node->iv) {
            node->left = erase_impl(std::move(node->left), iv);
        } else {
            node->right = erase_impl(std::move(node->right), iv);
        }
        update_max(node.get());
        return node;
    }

    void query_impl(Node* node, int pt, std::vector<int>& out) const {
        if (!node) return;
        // prune: if max_end <= pt, no interval in this subtree can overlap pt
        if (node->max_end <= pt) return;
        // recurse left
        query_impl(node->left.get(), pt, out);
        // check current node: interval overlaps pt iff iv.lo <= pt && iv.hi >= pt
        // (closed intervals [lo, hi] overlap point pt)
        if (node->iv.lo <= pt && node->iv.hi >= pt) {
            out.push_back(node->iv.id);
        }
        // if pt < node->iv.lo, then all intervals in right subtree have lo >= node->iv.lo > pt
        // so we can skip right subtree
        if (pt < node->iv.lo) return;
        query_impl(node->right.get(), pt, out);
    }

public:
    IntervalTree() = default;
    IntervalTree(std::vector<Interval> ivs) {
        for (auto& iv : ivs) insert(iv);
    }

    void insert(const Interval& iv) {
        root = insert_impl(std::move(root), iv);
    }

    void erase(const Interval& iv) {
        root = erase_impl(std::move(root), iv);
    }

    // returns IDs of intervals overlapping point pt (closed intervals)
    std::vector<int> query(int pt) const {
        std::vector<int> out;
        query_impl(root.get(), pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root == nullptr; }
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
        t.insert({1, 5, 0});
        t.insert({3, 7, 1});
        t.insert({8, 10, 2});
        t.insert({10, 12, 3});
        assert(!t.empty());

        // point 2 overlaps [1,5] and [3,7]? No, [3,7] starts at 3, so only [1,5]
        auto r = t.query(2);
        assert(r == std::vector<int>{0});

        // point 4 overlaps [1,5] and [3,7]
        r = t.query(4);
        assert(r == std::vector<int>({0, 1}));

        // point 8 overlaps [8,10]
        r = t.query(8);
        assert(r == std::vector<int>{2});

        // point 5 overlaps [1,5] and [3,7]
        r = t.query(5);
        assert(r == std::vector<int>({0, 1}));
    }

    // Touching endpoints (closed intervals)
    {
        IntervalTree t;
        t.insert({1, 3, 0});
        t.insert({3, 5, 1});  // touches at 3

        auto r = t.query(3);
        assert(r == std::vector<int>({0, 1}));  // both include endpoint 3

        r = t.query(0);
        assert(r.empty());

        r = t.query(6);
        assert(r.empty());
    }

    // Erase operations
    {
        IntervalTree t;
        t.insert({1, 5, 0});
        t.insert({3, 7, 1});
        t.insert({8, 10, 2});
        t.insert({10, 12, 3});

        auto r = t.query(4);
        assert(r == std::vector<int>({0, 1}));

        t.erase({3, 7, 1});
        r = t.query(4);
        assert(r == std::vector<int>{0});  // [3,7] erased

        t.erase({1, 5, 0});
        r = t.query(4);
        assert(r.empty());  // [1,5] erased

        r = t.query(9);
        assert(r == std::vector<int>{2});  // [8,10] still there

        t.erase({8, 10, 2});
        t.erase({10, 12, 3});
        assert(t.empty());
        assert(t.query(9).empty());
    }

    // Overlapping intervals at boundaries
    {
        IntervalTree t;
        t.insert({5, 5, 0});   // degenerate interval
        t.insert({5, 10, 1});
        t.insert({0, 5, 2});

        auto r = t.query(5);
        assert(r == std::vector<int>({0, 1, 2}));  // all include 5

        r = t.query(4);
        assert(r == std::vector<int>{2});  // only [0,5]

        r = t.query(6);
        assert(r == std::vector<int>{1});  // only [5,10]
    }

    std::cout << "All tests passed!\n";
    return 0;
}
