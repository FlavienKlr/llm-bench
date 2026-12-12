#include <iostream>
#include <vector>
#include <algorithm>
#include <cassert>
#include <string>

struct Interval {
    int lo, hi;
    Interval(int l = 0, int h = 0) : lo(l), hi(h) {}
    bool contains(int pt) const { return lo <= pt && pt <= hi; }
};

struct IntervalTree {
    struct Node {
        Interval iv;
        int max_end;
        Node* left;
        Node* right;
        Node(const Interval& i) : iv(i), max_end(i.hi), left(nullptr), right(nullptr) {}
    };

    Node* root;

    IntervalTree() : root(nullptr) {}

    ~IntervalTree() { destroy(root); }

    // prevent copying
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    static int maxEnd(Node* n) { return n ? n->max_end : INT32_MIN; }

    static int maxVal(int a, int b) { return a > b ? a : b; }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        // insert by low endpoint; tie-break by high endpoint
        if (iv.lo < node->iv.lo || (iv.lo == node->iv.lo && iv.hi < node->iv.hi)) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->max_end = maxVal(node->max_end, iv.hi);
        return node;
    }

    void insert(const Interval& iv) { root = insert(root, iv); }

    // Find the interval with the smallest low endpoint >= lo
    Node* searchMin(Node* node, int lo) {
        if (!node) return nullptr;
        if (node->iv.lo >= lo) {
            // this could be the answer, but check left subtree for a smaller one
            Node* leftResult = searchMin(node->left, lo);
            return leftResult ? leftResult : node;
        }
        return searchMin(node->right, lo);
    }

    bool overlap(Node* node, int pt, std::vector<Interval>& results) const {
        if (!node) return false;
        if (node->max_end < pt) return false;
        bool found = false;
        // If left child could contain overlapping intervals, search it
        if (node->left && node->left->max_end >= pt) {
            found = overlap(node->left, pt, results) || found;
        }
        // Check current node
        if (node->iv.contains(pt)) {
            results.push_back(node->iv);
            found = true;
        }
        // If current node's low > pt, no need to search right (all further have higher lo)
        if (node->iv.lo <= pt) {
            found = overlap(node->right, pt, results) || found;
        }
        return found;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> results;
        overlap(root, pt, results);
        std::sort(results.begin(), results.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
        });
        return results;
    }

    Node* findMinNode(Node* node) {
        if (!node) return nullptr;
        if (!node->left) return node;
        return findMinNode(node->left);
    }

    Node* erase(Node* node, const Interval& target) {
        if (!node) return nullptr;
        if (node->iv.lo == target.lo && node->iv.hi == target.hi) {
            // Found it
            if (!node->left) {
                Node* rightChild = node->right;
                delete node;
                return rightChild;
            }
            if (!node->right) {
                Node* leftChild = node->left;
                delete node;
                return leftChild;
            }
            // Two children: replace with in-order successor
            Node* succ = findMinNode(node->right);
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        } else if (node->iv.lo < target.lo ||
                   (node->iv.lo == target.lo && node->iv.hi < target.hi)) {
            node->right = erase(node->right, target);
        } else {
            node->left = erase(node->left, target);
        }
        if (!node) return nullptr;
        node->max_end = maxVal(node->iv.hi, maxVal(maxEnd(node->left), maxEnd(node->right)));
        return node;
    }

    bool erase(const Interval& iv) {
        Node* old = root;
        root = erase(root, iv);
        return root != old || findExact(old, iv) != nullptr;
    }

    Node* findExact(Node* node, const Interval& target) const {
        if (!node) return nullptr;
        if (node->iv.lo == target.lo && node->iv.hi == target.hi) return node;
        if (node->iv.lo < target.lo ||
            (node->iv.lo == target.lo && node->iv.hi < target.hi)) {
            return findExact(node->right, target);
        }
        return findExact(node->left, target);
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Test on empty tree
    {
        IntervalTree tree;
        assert(tree.empty());
        auto res = tree.query(5);
        assert(res.empty());
    }

    // Basic insert and query
    {
        IntervalTree tree;
        tree.insert(Interval(1, 5));
        tree.insert(Interval(3, 7));
        tree.insert(Interval(8, 10));
        tree.insert(Interval(12, 15));
        tree.insert(Interval(6, 6)); // point interval
        assert(!tree.empty());

        // Query at point 4 -> [1,5], [3,7]
        auto res = tree.query(4);
        assert(res.size() == 2);

        // Query at point 6 -> [3,7], [6,6]
        res = tree.query(6);
        assert(res.size() == 2);

        // Query at point 9 -> [8,10]
        res = tree.query(9);
        assert(res.size() == 1);

        // Query at point 0 -> empty
        res = tree.query(0);
        assert(res.empty());

        // Query at point 20 -> empty
        res = tree.query(20);
        assert(res.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree tree;
        tree.insert(Interval(1, 3));
        tree.insert(Interval(3, 5));
        tree.insert(Interval(5, 7));

        // Point 3 overlaps [1,3] and [3,5]
        auto res = tree.query(3);
        assert(res.size() == 2);

        // Point 5 overlaps [3,5] and [5,7]
        res = tree.query(5);
        assert(res.size() == 2);

        // Point 1 overlaps [1,3] only
        res = tree.query(1);
        assert(res.size() == 1);
    }

    // Erase tests
    {
        IntervalTree tree;
        tree.insert(Interval(1, 5));
        tree.insert(Interval(3, 7));
        tree.insert(Interval(8, 10));
        tree.insert(Interval(12, 15));

        // Erase [3,7]
        tree.erase(Interval(3, 7));

        // Query at 4 -> only [1,5]
        auto res = tree.query(4);
        assert(res.size() == 1);
        assert(res[0].lo == 1 && res[0].hi == 5);

        // Query at 6 -> empty (no interval covers 6 now)
        res = tree.query(6);
        assert(res.empty());

        // Erase non-existent interval should still work (no crash)
        tree.erase(Interval(100, 200));

        // Query at 13 -> [12,15]
        res = tree.query(13);
        assert(res.size() == 1);
        assert(res[0].lo == 12 && res[0].hi == 15);
    }

    // Erase all intervals -> empty tree
    {
        IntervalTree tree;
        tree.insert(Interval(1, 2));
        tree.insert(Interval(3, 4));
        tree.erase(Interval(1, 2));
        tree.erase(Interval(3, 4));
        assert(tree.empty());
        auto res = tree.query(1);
        assert(res.empty());
    }

    // Duplicate intervals
    {
        IntervalTree tree;
        tree.insert(Interval(2, 6));
        tree.insert(Interval(2, 6));
        auto res = tree.query(4);
        assert(res.size() == 2);

        tree.erase(Interval(2, 6));
        res = tree.query(4);
        assert(res.size() == 1);

        tree.erase(Interval(2, 6));
        res = tree.query(4);
        assert(res.empty());
    }

    // Single-element tree
    {
        IntervalTree tree;
        tree.insert(Interval(5, 10));
        auto res = tree.query(7);
        assert(res.size() == 1);
        res = tree.query(11);
        assert(res.empty());
        tree.erase(Interval(5, 10));
        assert(tree.empty());
    }

    std::cout << "All tests passed!\n";
    return 0;
}
