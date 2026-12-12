#include <iostream>
#include <vector>
#include <algorithm>
#include <cassert>

struct Interval {
    int low, high;
    Interval(int l = 0, int h = 0) : low(l), high(h) {}
    bool operator<(const Interval& other) const {
        return low < other.low;
    }
    bool overlaps(int point) const {
        return low <= point && point <= high;
    }
};

class IntervalTree {
private:
    struct Node {
        Interval interval;
        int max_end;
        Node* left;
        Node* right;
        Node(const Interval& inv) 
            : interval(inv), max_end(inv.high), left(nullptr), right(nullptr) {}
    };

    Node* root;

    int maxEnd(const Interval& a, const Interval& b) {
        if (a.high > b.high) return a.high;
        return b.high;
    }

    int maxEnd(Node* node) {
        if (node == nullptr) return 0;
        return node->max_end;
    }

    Node* insert(Node* node, const Interval& interval) {
        if (node == nullptr) {
            return new Node(interval);
        }

        if (interval.low <= node->interval.low) {
            node->left = insert(node->left, interval);
        } else {
            node->right = insert(node->right, interval);
        }

        node->max_end = maxEnd(node->max_end, interval.high);

        return node;
    }

    Node* minValueNode(Node* node) {
        Node* current = node;
        while (current->left != nullptr) {
            current = current->left;
        }
        return current;
    }

    Node* erase(Node* node, const Interval& interval) {
        if (node == nullptr) {
            return nullptr;
        }

        if (interval.low < node->interval.low) {
            node->left = erase(node->left, interval);
        } else if (interval.low > node->interval.low) {
            node->right = erase(node->right, interval);
        } else {
            // Found the node to delete (by low value)
            // Note: if multiple intervals have same low, we delete first found
            if (node->interval.high != interval.high) {
                // Search in subtrees for exact match
                if (node->left != nullptr && node->left->interval.low == interval.low && 
                    node->left->interval.high == interval.high) {
                    node->left = erase(node->left, interval);
                } else if (node->right != nullptr && node->right->interval.low == interval.low && 
                          node->right->interval.high == interval.high) {
                    node->right = erase(node->right, interval);
                }
                return node;
            }

            // Node with one or no child
            if (node->left == nullptr) {
                Node* temp = node->right;
                delete node;
                return temp;
            } else if (node->right == nullptr) {
                Node* temp = node->left;
                delete node;
                return temp;
            }

            // Node with two children: get inorder successor
            Node* temp = minValueNode(node->right);
            node->interval = temp->interval;
            node->right = erase(node->right, temp->interval);
        }

        if (node == nullptr) {
            return nullptr;
        }

        // Update max_end
        node->max_end = node->interval.high;
        if (node->left != nullptr) {
            node->max_end = maxEnd(node->max_end, node->left->max_end);
        }
        if (node->right != nullptr) {
            node->max_end = maxEnd(node->max_end, node->right->max_end);
        }

        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& result) {
        if (node == nullptr) {
            return;
        }

        // If max_end of this subtree is less than point, no interval can overlap
        if (node->max_end < point) {
            return;
        }

        // Check left subtree
        if (node->left != nullptr && node->left->max_end >= point) {
            query(node->left, point, result);
        }

        // Check current node
        if (node->interval.overlaps(point)) {
            result.push_back(node->interval);
        }

        // Check right subtree (only if node's low <= point, since right subtree has higher lows)
        if (node->right != nullptr && node->right->interval.low <= point) {
            query(node->right, point, result);
        }
    }

    void destroyTree(Node* node) {
        if (node == nullptr) {
            return;
        }
        destroyTree(node->left);
        destroyTree(node->right);
        delete node;
    }

public:
    IntervalTree() : root(nullptr) {}

    ~IntervalTree() {
        destroyTree(root);
    }

    void insert(const Interval& interval) {
        root = insert(root, interval);
    }

    void erase(const Interval& interval) {
        root = erase(root, interval);
    }

    std::vector<Interval> query(int point) {
        std::vector<Interval> result;
        query(root, point, result);
        return result;
    }

    bool empty() {
        return root == nullptr;
    }
};

int main() {
    // Test 1: Empty tree
    IntervalTree tree1;
    assert(tree1.empty());
    auto result1 = tree1.query(5);
    assert(result1.empty());

    // Test 2: Basic insert and query
    IntervalTree tree2;
    tree2.insert(Interval(15, 20));
    tree2.insert(Interval(10, 30));
    tree2.insert(Interval(17, 19));
    tree2.insert(Interval(5, 20));
    tree2.insert(Interval(12, 15));
    tree2.insert(Interval(30, 40));

    // Query point 10 - should find [5,20], [10,30], [12,15]
    auto result2 = tree2.query(10);
    assert(result2.size() == 3);
    
    // Query point 25 - should find [10,30], [30,40]
    result2 = tree2.query(25);
    assert(result2.size() == 2);
    
    // Query point 35 - should find [30,40]
    result2 = tree2.query(35);
    assert(result2.size() == 1);
    assert(result2[0].low == 30 && result2[0].high == 40);

    // Test 3: Touching endpoints
    IntervalTree tree3;
    tree3.insert(Interval(1, 5));
    tree3.insert(Interval(5, 10));
    tree3.insert(Interval(10, 15));

    // Query at endpoint 5 - should find both [1,5] and [5,10]
    auto result3 = tree3.query(5);
    assert(result3.size() == 2);

    // Query at endpoint 10 - should find both [5,10] and [10,15]
    result3 = tree3.query(10);
    assert(result3.size() == 2);

    // Query outside range
    result3 = tree3.query(0);
    assert(result3.empty());
    result3 = tree3.query(20);
    assert(result3.empty());

    // Test 4: Erase functionality
    IntervalTree tree4;
    tree4.insert(Interval(1, 10));
    tree4.insert(Interval(5, 15));
    tree4.insert(Interval(12, 20));
    tree4.insert(Interval(8, 12));

    auto result4 = tree4.query(10);
    assert(result4.size() == 4);  // All overlap with 10

    // Erase [5,15]
    tree4.erase(Interval(5, 15));
    result4 = tree4.query(10);
    assert(result4.size() == 3);  // [1,10], [12,20] doesn't overlap, [8,12] overlaps

    // Erase [1,10]
    tree4.erase(Interval(1, 10));
    result4 = tree4.query(10);
    assert(result4.size() == 2);  // [12,20] doesn't overlap with 10, only [8,12]

    // Test 5: Single interval operations
    IntervalTree tree5;
    tree5.insert(Interval(5, 5));
    auto result5 = tree5.query(5);
    assert(result5.size() == 1);
    result5 = tree5.query(4);
    assert(result5.empty());
    result5 = tree5.query(6);
    assert(result5.empty());

    tree5.erase(Interval(5, 5));
    assert(tree5.empty());
    result5 = tree5.query(5);
    assert(result5.empty());

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
