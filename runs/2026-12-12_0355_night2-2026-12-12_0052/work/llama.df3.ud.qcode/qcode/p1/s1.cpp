#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
    int low, high;
};

struct Node {
    Interval interval;
    int maxHigh;
    Node* left;
    Node* right;
    Node(const Interval& iv) : interval(iv), maxHigh(iv.high), left(nullptr), right(nullptr) {}
};

class IntervalTree {
  private:
    Node* root;

    int maxVal(int a, int b) { return a > b ? a : b; }
    int maxVal(Node* node, int val) { return node ? maxVal(node->maxHigh, val) : val; }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv.low <= node->interval.low) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxHigh = maxVal(node->maxHigh, iv.high);
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* current = node;
        while (current && current->left != nullptr) current = current->left;
        return current;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;

        if (iv.low < node->interval.low) {
            node->left = erase(node->left, iv);
        } else if (iv.low > node->interval.low) {
            node->right = erase(node->right, iv);
        } else {
            // Matched the interval to erase
            // Check if left or right child has overlapping intervals
            // To be safe, we recompute maxHigh by traversing children
            if (!node->left && !node->right) {
                delete node;
                return nullptr;
            } else if (!node->left) {
                Node* temp = node->right;
                delete node;
                return temp;
            } else if (!node->right) {
                Node* temp = node->left;
                delete node;
                return temp;
            } else {
                Node* temp = minValueNode(node->right);
                node->interval = temp->interval;
                node->right = erase(node->right, temp->interval);
            }
        }

        if (!node) return nullptr;

        // Recompute maxHigh
        node->maxHigh = node->interval.high;
        if (node->left) node->maxHigh = maxVal(node->maxHigh, node->left->maxHigh);
        if (node->right) node->maxHigh = maxVal(node->maxHigh, node->right->maxHigh);

        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& result) const {
        if (!node) return;
        if (point < node->minBound()) return; // Optimization, but minBound not stored. We rely on maxHigh.
        if (node->maxHigh < point) return;

        // If left child exists, its maxHigh might cover point
        // We must check left child first
        if (node->left && node->left->maxHigh >= point) {
            query(node->left, point, result);
        }

        // Check current node
        if (node->interval.low <= point && point <= node->interval.high) {
            result.push_back(node->interval);
        }

        // Check right child if it exists
        // Only if right child could contain overlapping intervals
        if (node->right) {
            query(node->right, point, result);
        }
    }

  public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    void insert(const Interval& iv) { root = insert(root, iv); }

    void erase(const Interval& iv) { root = erase(root, iv); }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        query(root, point, result);
        return result;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Test 1: Empty tree
    IntervalTree tree;
    assert(tree.empty());
    auto res = tree.query(5);
    assert(res.empty());

    // Test 2: Basic insert and query overlaps
    // [1, 5], [3, 7], [8, 10], [12, 15]
    tree.insert({1, 5});
    tree.insert({3, 7});
    tree.insert({8, 10});
    tree.insert({12, 15});

    res = tree.query(4);
    // Overlaps: [1, 5] and [3, 7]
    assert(res.size() == 2);

    res = tree.query(8);
    // Overlaps: [8, 10]
    assert(res.size() == 1);

    // Test 3: Touching endpoints
    // Intervals: [2, 4], [4, 6]
    // Point 4 should overlap both (inclusive)
    tree.insert({2, 4});
    tree.insert({4, 6});
    res = tree.query(4);
    // Should contain [1,5], [3,7], [2,4], [4,6]
    // Let's count manually.
    // 1 in [1,5]
    // 2 in [2,4]
    // 3 in [3,7]
    // 4 in [4,6]
    // 5 in [1,5]
    assert(res.size() == 4);

    // Test 4: Erase
    tree.erase({3, 7});
    res = tree.query(3);
    // Should contain [1,5], [2,4] (and potentially others if valid)
    // [3,7] is gone.
    // [1,5] contains 3.
    // [2,4] contains 3.
    assert(res.size() == 2);

    // Test 5: Erase specific node from middle
    tree.erase({1, 5});
    res = tree.query(4);
    // [1,5] gone. [3,7] gone.
    // Should have [2,4] and [4,6]
    assert(res.size() == 2);

    return 0;
}
