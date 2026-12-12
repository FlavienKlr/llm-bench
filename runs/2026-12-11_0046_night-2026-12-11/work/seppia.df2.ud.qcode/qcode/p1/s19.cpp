#include <algorithm>
#include <cassert>
#include <iostream>
#include <set>
#include <vector>

class IntervalTree {
    // Each node stores an interval [lo, hi] and a max endpoint for its subtree
    struct Node {
        int lo, hi;
        int max_hi; // max hi in subtree rooted here
    };

    // Ordered by lo; ties broken by hi
    std::multiset<int, std::less<int>> intervals;
    // We'll store pairs (lo, hi) in a set and maintain augmented max via a separate structure
    // Simpler approach: store intervals sorted, build augmented BST

    struct BST {
        int lo, hi, max_hi;
        BST* left;
        BST* right;
        BST(int l, int h) : lo(l), hi(h), max_hi(h), left(nullptr), right(nullptr) {}
    };

    BST* root;

    void destroy(BST* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    void update_max(BST* node) {
        node->max_hi = node->hi;
        if (node->left)  node->max_hi = std::max(node->max_hi, node->left->max_hi);
        if (node->right) node->max_hi = std::max(node->max_hi, node->right->max_hi);
    }

    BST* rotate_right(BST* y) {
        BST* x = y->left;
        y->left = x->right;
        x->right = y;
        update_max(y);
        update_max(x);
        return x;
    }

    BST* rotate_left(BST* x) {
        BST* y = x->right;
        x->right = y->left;
        y->left = x;
        update_max(x);
        update_max(y);
        return y;
    }

    int height(BST* node) { return node ? 1 + std::max(height(node->left), height(node->right)) : 0; }

    BST* insert(BST* node, int lo, int hi) {
        if (!node) return new BST(lo, hi);
        if (lo < node->lo || (lo == node->lo && hi < node->hi))
            node->left = insert(node->left, lo, hi);
        else
            node->right = insert(node->right, lo, hi);

        update_max(node);
        int h = height(node);
        int hl = height(node->left), hr = height(node->right);

        // AVL balance
        if (hl - hr > 1) {
            if (height(node->left->left) >= height(node->left->right))
                return rotate_right(node);
            node->left = rotate_left(node->left);
            return rotate_right(node);
        }
        if (hr - hl > 1) {
            if (height(node->right->right) >= height(node->right->left))
                return rotate_left(node);
            node->right = rotate_right(node->right);
            return rotate_left(node);
        }
        return node;
    }

    BST* minValueNode(BST* node) {
        while (node->left) node = node->left;
        return node;
    }

    BST* remove(BST* node, int lo, int hi) {
        if (!node) return nullptr;
        if (lo < node->lo || (lo == node->lo && hi < node->hi))
            node->left = remove(node->left, lo, hi);
        else if (lo > node->lo || (lo == node->lo && hi > node->hi))
            node->right = remove(node->right, lo, hi);
        else {
            // Found node to delete
            if (!node->left) {
                BST* r = node->right;
                delete node;
                return r;
            }
            if (!node->right) {
                BST* l = node->left;
                delete node;
                return l;
            }
            BST* succ = minValueNode(node->right);
            node->lo = succ->lo;
            node->hi = succ->hi;
            node->right = remove(node->right, succ->lo, succ->hi);
        }
        update_max(node);
        int hl = height(node->left), hr = height(node->right);
        if (hl - hr > 1) {
            if (height(node->left->left) >= height(node->left->right))
                return rotate_right(node);
            node->left = rotate_left(node->left);
            return rotate_right(node);
        }
        if (hr - hl > 1) {
            if (height(node->right->right) >= height(node->right->left))
                return rotate_left(node);
            node->right = rotate_right(node->right);
            return rotate_left(node);
        }
        return node;
    }

    void query_helper(BST* node, int point, std::vector<std::pair<int,int>>& result) const {
        if (!node) return;
        if (node->max_hi < point) return; // no interval in subtree can overlap
        query_helper(node->left, point, result);
        if (node->lo <= point && point <= node->hi)
            result.push_back({node->lo, node->hi});
        if (node->lo > point) return; // all remaining nodes have lo >= node->lo > point
        query_helper(node->right, point, result);
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void insert(int lo, int hi) { root = insert(root, lo, hi); }

    void erase(int lo, int hi) { root = remove(root, lo, hi); }

    std::vector<std::pair<int,int>> query(int point) const {
        std::vector<std::pair<int,int>> result;
        query_helper(root, point, result);
        return result;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());

    // Insert intervals
    t.insert(16, 4); // will normalize below
    // Actually let's design properly: we insert with (lo, hi) where lo <= hi
    // Let me restart with a clean tree
    IntervalTree tree;
    tree.insert(15, 20);
    tree.insert(10, 30);
    tree.insert(17, 19);
    tree.insert(5, 20);
    tree.insert(12, 15);
    tree.insert(30, 40);

    assert(!tree.empty());

    // Query point inside multiple intervals
    {
        auto res = tree.query(18);
        // [15,20], [10,30], [17,19], [5,20] overlap 18
        assert(res.size() == 4);
    }

    // Query point not covered
    {
        auto res = tree.query(45);
        assert(res.empty());
    }

    // Touching endpoints: [15,20] and point 15 — inclusive overlap
    {
        auto res = tree.query(15);
        // [15,20], [10,30], [5,20], [12,15] overlap 15
        assert(res.size() == 4);
    }

    // Touching endpoint at hi of [30,40]
    {
        auto res = tree.query(30);
        // [10,30], [30,40] overlap 30
        assert(res.size() == 2);
    }

    // Erase an interval
    tree.erase(15, 20);
    {
        auto res = tree.query(18);
        // [10,30], [17,19], [5,20] still overlap 18 (15,20 removed)
        assert(res.size() == 3);
    }

    // Erase non-existent interval (should not crash)
    tree.erase(100, 200);
    {
        auto res = tree.query(18);
        assert(res.size() == 3);
    }

    // Single element tree
    {
        IntervalTree single;
        single.insert(7, 7);
        auto res = single.query(7);
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(7, 7));
        auto res2 = single.query(8);
        assert(res2.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
