#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

class IntervalTree {
    struct Node {
        int low, high;
        int maxHigh;
        Node* left;
        Node* right;
        Node(int l, int h) : low(l), high(h), maxHigh(h), left(nullptr), right(nullptr) {}
    };

    int maxVal(int a, int b) { return a > b ? a : b; }

    int maxHigh(Node* node) { return node ? node->maxHigh : INT32_MIN; }

    Node* newNode(int l, int h) { return new Node(l, h); }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    Node* insert(Node* node, int low, int high) {
        if (!node) return newNode(low, high);
        if (low <= node->low) {
            node->left = insert(node->left, low, high);
        } else {
            node->right = insert(node->right, low, high);
        }
        node->maxHigh = maxVal(node->maxHigh, high);
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, int low, int high) {
        if (!node) return nullptr;
        if (low < node->low) {
            node->left = erase(node->left, low, high);
        } else if (low > node->low) {
            node->right = erase(node->right, low, high);
        } else {
            // Found node with matching low. Check if high also matches.
            if (node->high == high) {
                // Exact match found, remove this node
                if (!node->left) {
                    Node* r = node->right;
                    delete node;
                    return r;
                } else if (!node->right) {
                    Node* l = node->left;
                    delete node;
                    return l;
                } else {
                    Node* succ = minValueNode(node->right);
                    node->low = succ->low;
                    node->high = succ->high;
                    node->right = erase(node->right, succ->low, succ->high);
                }
            } else {
                // Low matches but high doesn't, continue searching in right subtree
                node->right = erase(node->right, low, high);
            }
        }
        if (!node) return nullptr;
        // Recompute maxHigh
        node->maxHigh = node->high;
        node->maxHigh = maxVal(node->maxHigh, maxHigh(node->left));
        node->maxHigh = maxVal(node->maxHigh, maxHigh(node->right));
        return node;
    }

    void queryHelper(Node* node, int point, std::vector<std::pair<int,int>>& result) const {
        if (!node) return;
        if (point < node->low) return;
        if (maxHigh(node->left) >= point) {
            queryHelper(node->left, point, result);
        }
        if (node->low <= point && point <= node->high) {
            result.push_back({node->low, node->high});
        }
        if (node->low <= point) {
            queryHelper(node->right, point, result);
        }
    }

    Node* root;

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void insert(int low, int high) {
        root = insert(root, low, high);
    }

    void erase(int low, int high) {
        root = erase(root, low, high);
    }

    std::vector<std::pair<int,int>> query(int point) const {
        std::vector<std::pair<int,int>> result;
        queryHelper(root, point, result);
        return result;
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.query(5).empty());
        assert(t.query(0).empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert(16, 21);
        t.insert(4, 9);
        t.insert(15, 23);
        t.insert(6, 12);
        t.insert(5, 12);
        t.insert(10, 15);
        t.insert(17, 19);

        auto res = t.query(7);
        // [4,9], [6,12], [5,12] overlap 7
        assert(res.size() == 3);

        res = t.query(14);
        // [6,12] no, [5,12] no, [10,15] yes, [16,21] no, [15,23] no, [17,19] no, [4,9] no
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(10, 15));

        res = t.query(16);
        // [16,21], [15,23], [17,19] overlap 16
        assert(res.size() == 3);
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);

        auto res = t.query(5);
        // [1,5] and [5,10] both contain 5
        assert(res.size() == 2);

        res = t.query(10);
        // [5,10] and [10,15]
        assert(res.size() == 2);

        res = t.query(3);
        // only [1,5]
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(1, 5));
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);
        t.insert(3, 7);

        auto res = t.query(5);
        assert(res.size() == 3); // [1,5],[5,10],[3,7]

        t.erase(5, 10);
        res = t.query(5);
        assert(res.size() == 2); // [1,5],[3,7]

        t.erase(1, 5);
        res = t.query(5);
        assert(res.size() == 1); // [3,7]

        t.erase(3, 7);
        res = t.query(5);
        assert(res.size() == 0);
    }

    // Erase non-existent interval
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(20, 30);
        t.erase(5, 7); // doesn't exist, no crash
        auto res = t.query(5);
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(1, 10));
    }

    // Point outside all intervals
    {
        IntervalTree t;
        t.insert(1, 3);
        t.insert(7, 9);
        assert(t.query(0).empty());
        assert(t.query(5).empty());
        assert(t.query(10).empty());
        assert(t.query(-1).empty());
    }

    std::cout << "All tests passed." << std::endl;
    return 0;
}
