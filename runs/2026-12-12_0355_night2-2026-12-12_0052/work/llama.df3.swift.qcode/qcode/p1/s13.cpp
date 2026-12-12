#include <cassert>
#include <algorithm>
#include <vector>
#include <set>
#include <optional>
#include <iostream>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        if (lo != o.lo) return lo < o.lo;
        return hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    // Each node stores an interval and two sub-trees:
    // left tree holds intervals whose lo is in [center_lo, point]
    // right tree holds intervals whose hi is in [point, center_hi]
    struct Node {
        Interval center;
        std::vector<Interval> left, right; // sorted by center
        std::optional<Node> leftChild, rightChild;
    };

    std::vector<Interval> intervals; // all intervals stored sorted
    bool empty_ = true;

    // We'll use a simpler approach: augmented BST keyed by interval.lo,
    // each node stores max endpoint in its subtree.
    struct TreeNode {
        Interval iv;
        int maxEnd;
        TreeNode* left;
        TreeNode* right;
        TreeNode(const Interval& i) : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
    };

    TreeNode* root = nullptr;

    TreeNode* insertNode(TreeNode* node, const Interval& iv) {
        if (!node) return new TreeNode(iv);
        if (iv < node->iv) {
            node->left = insertNode(node->left, iv);
        } else {
            node->right = insertNode(node->right, iv);
        }
        node->maxEnd = std::max(node->maxEnd, iv.hi);
        return node;
    }

    TreeNode* minNode(TreeNode* node) {
        while (node->left) node = node->left;
        return node;
    }

    TreeNode* eraseNode(TreeNode* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < node->iv) {
            node->left = eraseNode(node->left, iv);
        } else if (node->iv < iv) {
            node->right = eraseNode(node->right, iv);
        } else {
            // Found node to erase
            if (!node->left) {
                auto* r = node->right;
                delete node;
                return r;
            }
            if (!node->right) {
                auto* l = node->left;
                delete node;
                return l;
            }
            auto* succ = minNode(node->right);
            node->iv = succ->iv;
            node->right = eraseNode(node->right, succ->iv);
        }
        if (!node) return nullptr;
        node->maxEnd = node->iv.hi;
        if (node->left) node->maxEnd = std::max(node->maxEnd, node->left->maxEnd);
        if (node->right) node->maxEnd = std::max(node->maxEnd, node->right->maxEnd);
        return node;
    }

    void queryHelper(TreeNode* node, int pt, std::vector<Interval>& result) const {
        if (!node) return;
        // If the max end in this subtree is < pt, no overlap possible from left side
        // Check current node: interval [lo,hi] contains pt if lo <= pt && hi >= pt
        // But we also need intervals from right subtree that might overlap.
        // Simpler exhaustive check with pruning:
        if (node->maxEnd < pt) return; // all intervals in subtree end before pt
        if (node->iv.lo <= pt && node->iv.hi >= pt) {
            result.push_back(node->iv);
        }
        // Go left: only if left subtree might have intervals containing pt
        if (node->left) queryHelper(node->left, pt, result);
        // Go right: only if node's lo <= pt (intervals in right subtree have lo >= node.lo)
        // Actually we need to check right subtree's potential
        if (node->right && node->iv.lo <= pt) {
            queryHelper(node->right, pt, result);
        }
    }

    void destroy(TreeNode* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    ~IntervalTree() { destroy(root); }

    void insert(const Interval& iv) {
        root = insertNode(root, iv);
        empty_ = false;
    }

    void erase(const Interval& iv) {
        root = eraseNode(root, iv);
        if (!root) empty_ = true;
    }

    // Returns all intervals [lo, hi] such that lo <= pt && hi >= pt
    std::vector<Interval> query(int pt) const {
        std::vector<Interval> result;
        if (empty_ || !root) return result;
        queryHelper(root, pt, result);
        std::sort(result.begin(), result.end());
        return result;
    }

    bool empty() const { return empty_ || !root; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        auto r = t.query(0);
        assert(r.empty());
        assert(t.empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 6});
        t.insert({7, 10});
        t.insert({3, 4});

        auto r = t.query(3);
        // [1,5], [2,6], [3,4] overlap point 3
        assert(r.size() == 3);
        assert((r == std::vector<Interval>{{1,5},{2,6},{3,4}}));

        auto r2 = t.query(6);
        // [2,6] overlaps
        assert(r2.size() == 1);
        assert(r2[0] == Interval{2,6});

        auto r3 = t.query(7);
        // [7,10] overlaps
        assert(r3.size() == 1);
        assert(r3[0] == Interval{7,10});

        auto r4 = t.query(0);
        assert(r4.empty());

        auto r5 = t.query(11);
        assert(r5.empty());
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 7});

        auto r = t.query(3);
        // [1,3] and [3,5] both contain point 3
        assert(r.size() == 2);

        auto r2 = t.query(5);
        // [3,5] and [5,7]
        assert(r2.size() == 2);
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 6});
        t.insert({3, 7});

        auto r = t.query(4);
        assert(r.size() == 3);

        t.erase({2, 6});
        auto r2 = t.query(4);
        assert(r2.size() == 2);

        t.erase({1, 5});
        auto r3 = t.query(4);
        assert(r3.size() == 1);
        assert(r3[0] == Interval{3,7});

        t.erase({3, 7});
        auto r4 = t.query(4);
        assert(r4.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
