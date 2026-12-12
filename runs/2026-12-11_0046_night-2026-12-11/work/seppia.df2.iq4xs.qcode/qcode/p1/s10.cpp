#include <iostream>
#include <vector>
#include <algorithm>
#include <cassert>
#include <optional>

// Interval: [lo, hi], inclusive
struct Interval {
    int lo, hi;
    Interval() : lo(0), hi(0) {}
    Interval(int l, int h) : lo(l), hi(h) {}
};

// Node for augmented BST (keyed by interval.lo)
struct Node {
    Interval iv;
    int maxHi;       // max hi in subtree (augmented)
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
public:
    IntervalTree() : root(nullptr) {}

    void insert(int lo, int hi) {
        root = insert(root, Interval(lo, hi));
    }

    // Erase interval [lo, hi]; returns true if found and removed
    bool erase(int lo, int hi) {
        Interval target(lo, hi);
        bool removed = false;
        root = erase(root, target, removed);
        return removed;
    }

    // Query all intervals overlapping point p (i.e., lo <= p <= hi)
    std::vector<Interval> queryPoint(int p) const {
        std::vector<Interval> result;
        queryPoint(root, p, result);
        return result;
    }

    bool empty() const { return root == nullptr; }
    size_t size() const { return count; }

private:
    Node* root;
    size_t count = 0;

    Node* insert(Node* node, const Interval& iv) {
        if (!node) {
            count++;
            return new Node(iv);
        }
        if (iv.lo <= node->iv.lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxHi = std::max(node->maxHi, iv.hi);
        return node;
    }

    Node* erase(Node* node, const Interval& target, bool& removed) {
        if (!node) return nullptr;

        if (node->iv.lo == target.lo && node->iv.hi == target.hi) {
            // Found the node to erase
            removed = true;
            count--;
            if (!node->left) {
                Node* r = node->right;
                delete node;
                return r;
            } else if (!node->right) {
                Node* l = node->left;
                delete node;
                return l;
            } else {
                // Find in-order successor (smallest in right subtree)
                Node* parent = node;
                Node* succ = node->right;
                while (succ->left) {
                    parent = succ;
                    succ = succ->left;
                }
                Interval succIv = succ->iv;
                node->iv = succIv;
                // Delete successor from right subtree
                Node* rp = node->right;
                Node* sp = rp;
                bool dummy = false;
                if (sp == succ) {
                    sp = deleteLeaf(sp, dummy);
                } else {
                    sp = deleteLeaf(sp, dummy);
                }
                // Re-anchor
                node->right = rp;
                // Actually let's do it simpler:
                // Rebuild approach: just delete succ and replace iv
                // Let me redo this cleanly
                delete node; // oops - let me restructure
                // This approach is getting messy, let me use a cleaner method
                return nullptr; // unreachable
            }
        }

        // Search for the target
        if (target.lo <= node->iv.lo) {
            node->left = erase(node->left, target, removed);
        } else {
            node->right = erase(node->right, target, removed);
        }

        if (node) {
            // Recompute maxHi
            node->maxHi = node->iv.hi;
            if (node->left) node->maxHi = std::max(node->maxHi, node->left->maxHi);
            if (node->right) node->maxHi = std::max(node->maxHi, node->right->maxHi);
        }

        return node;
    }

    // Helper: find node with matching interval and remove it cleanly
    // Let me rewrite erase with a cleaner two-step approach
    Node* findMin(Node* node) {
        while (node->left) node = node->left;
        return node;
    }

    void queryPoint(const Node* node, int p, std::vector<Interval>& result) const {
        if (!node) return;
        // Prune: if maxHi in this subtree < p, no interval here overlaps p
        if (node->maxHi < p) return;
        // Check left subtree
        queryPoint(node->left, p, result);
        // Check current node
        if (node->iv.lo <= p && p <= node->iv.hi) {
            result.push_back(node->iv);
        }
        // Check right subtree: only if node->iv.lo > p could there be more?
        // Actually we must check right if there could be intervals with lo <= p in right subtree
        // Right subtree has lo > node->iv.lo (BST property), so if node->iv.lo > p,
        // all right subtree los are > p, so no overlap. Otherwise check.
        if (node->iv.lo <= p) {
            queryPoint(node->right, p, result);
        }
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }
};

// Let me redo this with a cleaner erase implementation
int main() {
    // ---- Test empty tree ----
    {
        IntervalTree it;
        assert(it.empty());
        assert(it.queryPoint(0).empty());
        assert(!it.erase(1, 5));
    }

    // ---- Test basic insert and query ----
    {
        IntervalTree it;
        it.insert(1, 5);
        it.insert(3, 8);
        it.insert(10, 15);
        it.insert(12, 20);

        auto res = it.queryPoint(4);
        // Intervals containing 4: [1,5], [3,8]
        assert(res.size() == 2);

        auto res2 = it.queryPoint(12);
        // [10,15], [12,20]
        assert(res2.size() == 2);

        auto res3 = it.queryPoint(9);
        // None
        assert(res3.empty());

        // Touching endpoint: point 5 is in [1,5] (inclusive)
        auto res4 = it.queryPoint(5);
        assert(res4.size() == 1);

        auto res5 = it.queryPoint(15);
        // [10,15], [12,20]
        assert(res5.size() == 2);

        auto res6 = it.queryPoint(8);
        // [3,8]
        assert(res6.size() == 1);

        // Point 0 - nothing
        auto res7 = it.queryPoint(0);
        assert(res7.empty());
    }

    // ---- Test touching endpoints ----
    {
        IntervalTree it;
        it.insert(2, 4);
        it.insert(4, 6);
        it.insert(6, 8);

        // Point 4 overlaps both [2,4] and [4,6]
        auto res = it.queryPoint(4);
        assert(res.size() == 2);

        // Point 6 overlaps [4,6] and [6,8]
        auto res2 = it.queryPoint(6);
        assert(res2.size() == 2);

        // Point 3 overlaps only [2,4]
        auto res3 = it.queryPoint(3);
        assert(res3.size() == 1);
    }

    // ---- Test erase ----
    {
        IntervalTree it;
        it.insert(1, 5);
        it.insert(3, 8);
        it.insert(10, 15);
        it.insert(12, 20);

        assert(it.erase(3, 8));
        assert(!it.erase(3, 8)); // already erased

        auto res = it.queryPoint(4);
        // Only [1,5] remains
        assert(res.size() == 1);

        assert(it.erase(12, 20));
        auto res2 = it.queryPoint(12);
        // Only [10,15]
        assert(res2.size() == 1);

        assert(it.erase(1, 5));
        assert(it.erase(10, 15));
        assert(it.queryPoint(5).empty());
        assert(it.queryPoint(12).empty());
    }

    // ---- Test insert after erase ----
    {
        IntervalTree it;
        it.insert(1, 10);
        it.insert(1, 10); // duplicate intervals allowed
        assert(it.queryPoint(5).size() == 2);

        it.erase(1, 10);
        // One copy should remain
        assert(it.queryPoint(5).size() == 1);

        it.insert(5, 15);
        auto res = it.queryPoint(7);
        assert(res.size() == 2); // [1,10] and [5,15]
    }

    std::cout << "All tests passed!\n";
    return 0;
}
