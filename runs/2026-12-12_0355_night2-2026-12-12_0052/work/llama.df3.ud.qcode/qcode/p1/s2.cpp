#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

class IntervalTree {
    struct Node {
        int lo, hi;
        int maxHi;
        Node* left;
        Node* right;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };

    Node* root;

    static int nodeMaxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    void pullUp(Node* n) {
        n->maxHi = n->hi;
        if (n->left) n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }

    Node* insert(Node* node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->lo) {
            node->left = insert(node->left, lo, hi);
        } else {
            node->right = insert(node->right, lo, hi);
        }
        node->maxHi = std::max(node->maxHi, hi);
        return node;
    }

    // Find a node whose interval contains point p (for deletion purposes)
    Node* findNode(Node* node, int p) const {
        if (!node) return nullptr;
        if (p >= node->lo && p <= node->hi) return node;
        if (node->left && node->left->maxHi >= p) return findNode(node->left, p);
        return findNode(node->right, p);
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur && cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        if (lo < node->lo) {
            node->left = erase(node->left, lo, hi);
        } else if (lo > node->lo) {
            node->right = erase(node->right, lo, hi);
        } else if (hi == node->hi) {
            // Found exact match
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
            Node* succ = minValueNode(node->right);
            node->lo = succ->lo;
            node->hi = succ->hi;
            node->right = erase(node->right, succ->lo, succ->hi);
        } else {
            // lo matches but hi doesn't — recurse right to find and remove deeper
            node->right = erase(node->right, lo, hi);
        }
        if (node) pullUp(node);
        return node;
    }

    void queryHelper(Node* node, int p, std::vector<std::pair<int,int>>& result) const {
        if (!node) return;
        if (node->maxHi < p) return; // no interval in this subtree overlaps p
        queryHelper(node->left, p, result);
        if (node->lo <= p && p <= node->hi) {
            result.push_back({node->lo, node->hi});
        }
        // Only go right if right subtree's leftmost possible interval could contain p
        if (!node->right || p <= nodeMaxHi(node->right) || node->right->lo <= p) {
            // Check: the right subtree might have intervals with lo <= p
            // We always recurse right to be safe (interval tree guarantee)
            queryHelper(node->right, p, result);
        }
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void insert(int lo, int hi) {
        root = insert(root, lo, hi);
    }

    void erase(int lo, int hi) {
        root = erase(root, lo, hi);
    }

    std::vector<std::pair<int,int>> query(int p) const {
        std::vector<std::pair<int,int>> result;
        queryHelper(root, p, result);
        return result;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Test 1: Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
    }

    // Test 2: Basic overlap queries
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 15);
        t.insert(12, 20);

        auto res = t.query(4);
        // [1,5] and [3,8] overlap point 4
        assert(res.size() == 2);
        for (auto& [lo, hi] : res) {
            assert(lo <= 4 && 4 <= hi);
        }

        res = t.query(12);
        // [10,15] and [12,20] overlap point 12
        assert(res.size() == 2);
        for (auto& [lo, hi] : res) {
            assert(lo <= 12 && 12 <= hi);
        }

        res = t.query(100);
        assert(res.empty());
    }

    // Test 3: Touching endpoints (inclusive intervals)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);

        auto res = t.query(5);
        // Both [1,5] and [5,10] include point 5
        assert(res.size() == 2);

        res = t.query(4);
        // Only [1,5] includes 4
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(1, 5));

        res = t.query(6);
        // Only [5,10] includes 6
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(5, 10));
    }

    // Test 4: Erase
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 15);

        auto res = t.query(4);
        assert(res.size() == 2);

        t.erase(1, 5);

        res = t.query(4);
        // Only [3,8] remains
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(3, 8));

        res = t.query(12);
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(10, 15));
    }

    // Test 5: Erase all, then query
    {
        IntervalTree t;
        t.insert(2, 4);
        t.erase(2, 4);
        auto res = t.query(3);
        assert(res.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
