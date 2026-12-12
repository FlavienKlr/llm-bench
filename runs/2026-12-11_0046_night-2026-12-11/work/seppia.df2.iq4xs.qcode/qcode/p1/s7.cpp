#include <iostream>
#include <vector>
#include <algorithm>
#include <cassert>

struct IntervalTree {
    struct Node {
        int low, high;
        int maxHigh;
        Node* left;
        Node* right;
        int size;
        Node(int l, int h) : low(l), high(h), maxHigh(h), left(nullptr), right(nullptr), size(1) {}
    };

    Node* root;

    IntervalTree() : root(nullptr) {}

    ~IntervalTree() { destroy(root); }

    int getSize(Node* node) { return node ? node->size : 0; }
    int getMaxHigh(Node* node) { return node ? node->maxHigh : INT32_MIN; }

    void nodeUpdate(Node* node) {
        if (!node) return;
        node->size = 1 + getSize(node->left) + getSize(node->right);
        node->maxHigh = node->high;
        if (node->left) node->maxHigh = std::max(node->maxHigh, node->left->maxHigh);
        if (node->right) node->maxHigh = std::max(node->maxHigh, node->right->maxHigh);
    }

    Node* rotateRight(Node* y) {
        Node* x = y->left;
        Node* t = x->right;
        x->right = y;
        y->left = t;
        nodeUpdate(y);
        nodeUpdate(x);
        return x;
    }

    Node* rotateLeft(Node* x) {
        Node* y = x->right;
        Node* t = y->left;
        y->left = x;
        x->right = t;
        nodeUpdate(x);
        nodeUpdate(y);
        return y;
    }

    int getBalance(Node* node) {
        if (!node) return 0;
        return getSize(node->left) - getSize(node->right);
    }

    Node* insert(Node* node, int low, int high) {
        if (!node) return new Node(low, high);

        if (low < node->low || (low == node->low && high < node->high))
            node->left = insert(node->left, low, high);
        else
            node->right = insert(node->right, low, high);

        nodeUpdate(node);

        int balance = getBalance(node);

        // Left heavy
        if (balance > 1 && low < node->left->low)
            return rotateRight(node);
        if (balance > 1 && low > node->left->low) {
            node->left = rotateLeft(node->left);
            return rotateRight(node);
        }
        // Right heavy
        if (balance < -1 && high > node->right->high)
            return rotateLeft(node);
        if (balance < -1 && high < node->right->high) {
            node->right = rotateRight(node->right);
            return rotateLeft(node);
        }

        return node;
    }

    void insert(int low, int high) {
        root = insert(root, low, high);
    }

    Node* minValueNode(Node* node) {
        Node* current = node;
        while (current && current->left)
            current = current->left;
        return current;
    }

    Node* eraseNode(Node* node, int low, int high) {
        if (!node) return nullptr;

        if (low < node->low || (low == node->low && high < node->high))
            node->left = eraseNode(node->left, low, high);
        else if (low > node->low || (low == node->low && high > node->high))
            node->right = eraseNode(node->right, low, high);
        else {
            // Found the node to delete
            if (!node->left) {
                Node* rightChild = node->right;
                delete node;
                return rightChild;
            } else if (!node->right) {
                Node* leftChild = node->left;
                delete node;
                return leftChild;
            } else {
                Node* successor = minValueNode(node->right);
                node->low = successor->low;
                node->high = successor->high;
                node->right = eraseNode(node->right, successor->low, successor->high);
            }
        }

        nodeUpdate(node);

        int balance = getBalance(node);

        if (balance > 1 && getBalance(node->left) >= 0)
            return rotateRight(node);
        if (balance > 1 && getBalance(node->left) < 0) {
            node->left = rotateLeft(node->left);
            return rotateRight(node);
        }
        if (balance < -1 && getBalance(node->right) <= 0)
            return rotateLeft(node);
        if (balance < -1 && getBalance(node->right) > 0) {
            node->right = rotateRight(node->right);
            return rotateLeft(node);
        }

        return node;
    }

    void erase(int low, int high) {
        root = eraseNode(root, low, high);
    }

    void queryHelper(Node* node, int point, std::vector<std::pair<int,int>>& result) {
        if (!node) return;
        if (node->maxHigh < point) return;

        queryHelper(node->left, point, result);

        if (node->low <= point && node->high >= point)
            result.push_back({node->low, node->high});

        if (node->low > point) return;
        queryHelper(node->right, point, result);
    }

    std::vector<std::pair<int,int>> query(int point) {
        std::vector<std::pair<int,int>> result;
        queryHelper(root, point, result);
        std::sort(result.begin(), result.end());
        return result;
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }
};

int main() {
    // Empty tree test
    IntervalTree tree;
    auto res = tree.query(5);
    assert(res.empty());

    // Insert and basic overlap test
    tree.insert(1, 10);
    tree.insert(2, 5);
    tree.insert(7, 12);
    tree.insert(15, 20);
    tree.insert(0, 1);

    // Query point 3: should find [1,10] and [2,5]
    res = tree.query(3);
    assert(res.size() == 2);
    assert((res[0] == std::make_pair(1,10) || res[0] == std::make_pair(2,5)));
    assert((res[1] == std::make_pair(1,10) || res[1] == std::make_pair(2,5)));

    // Query point 0: touching endpoint [0,1]
    res = tree.query(0);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(0,1));

    // Query point 1: touching endpoint of [0,1] and [1,10]
    res = tree.query(1);
    assert(res.size() == 2);
    assert(res[0] == std::make_pair(0,1));
    assert(res[1] == std::make_pair(1,10));

    // Query point 7: overlaps [1,10] and [7,12]
    res = tree.query(7);
    assert(res.size() == 2);

    // Query point 25: no overlaps
    res = tree.query(25);
    assert(res.empty());

    // Erase test
    tree.erase(1, 10);
    res = tree.query(3);
    // [2,5] still covers 3, [1,10] removed
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(2,5));

    res = tree.query(7);
    // only [7,12] covers 7 now
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(7,12));

    // Erase [2,5]
    tree.erase(2, 5);
    res = tree.query(3);
    assert(res.empty());

    // Touching endpoints after erase
    tree.insert(10, 15);
    res = tree.query(10);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(10,15));

    res = tree.query(20);
    // [15,20] covers 20
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(15,20));

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
