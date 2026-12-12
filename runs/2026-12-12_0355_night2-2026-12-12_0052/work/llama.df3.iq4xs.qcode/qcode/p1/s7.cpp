#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct IntervalTree {
    struct Node {
        int low, high;
        int maxHigh;
        Node* left;
        Node* right;
        Node(int l, int h) : low(l), high(h), maxHigh(h), left(nullptr), right(nullptr) {}
    };

    Node* root;

    IntervalTree() : root(nullptr) {}

    ~IntervalTree() { destroy(root); }

    static int maxHigh(Node* n) { return n ? n->maxHigh : -2147483647; }

    void updateMax(Node* n) {
        n->maxHigh = n->high;
        if (n->left) n->maxHigh = std::max(n->maxHigh, n->left->maxHigh);
        if (n->right) n->maxHigh = std::max(n->maxHigh, n->right->maxHigh);
    }

    Node* rotateRight(Node* y) {
        Node* x = y->left;
        Node* t = x->right;
        x->right = y;
        y->left = t;
        updateMax(y);
        updateMax(x);
        return x;
    }

    Node* rotateLeft(Node* x) {
        Node* y = x->right;
        Node* t = y->left;
        y->left = x;
        x->right = t;
        updateMax(x);
        updateMax(y);
        return y;
    }

    int getBalance(Node* n) {
        if (!n) return 0;
        int hL = height(n->left);
        int hR = height(n->right);
        return hL - hR;
    }

    int height(Node* n) {
        if (!n) return 0;
        return 1 + std::max(height(n->left), height(n->right));
    }

    Node* rebalance(Node* n) {
        updateMax(n);
        int bal = getBalance(n);
        if (bal > 1) {
            if (getBalance(n->left) < 0) n->left = rotateLeft(n->left);
            return rotateRight(n);
        }
        if (bal < -1) {
            if (getBalance(n->right) > 0) n->right = rotateRight(n->right);
            return rotateLeft(n);
        }
        return n;
    }

    Node* insert(Node* node, int low, int high) {
        if (!node) return new Node(low, high);
        if (low <= node->low) node->left = insert(node->left, low, high);
        else node->right = insert(node->right, low, high);
        return rebalance(node);
    }

    void insert(int low, int high) { root = insert(root, low, high); }

    Node* findMin(Node* n) {
        while (n->left) n = n->left;
        return n;
    }

    Node* eraseNode(Node* node, int low, int high) {
        if (!node) return nullptr;
        if (low < node->low) node->left = eraseNode(node->left, low, high);
        else if (low > node->low) node->right = eraseNode(node->right, low, high);
        else {
            if (node->high != high) {
                node->right = insert(node->right, low, high);
                return rebalance(node);
            }
            if (!node->left || !node->right) {
                Node* child = node->left ? node->left : node->right;
                if (!child) { delete node; return nullptr; }
                *node = *child;
                node->left = node->right = nullptr;
                node->maxHigh = node->high;
                return node;
            }
            Node* succ = findMin(node->right);
            node->low = succ->low;
            node->high = succ->high;
            node->right = eraseNode(node->right, succ->low, succ->high);
        }
        return rebalance(node);
    }

    void erase(int low, int high) { root = eraseNode(root, low, high); }

    void query(Node* node, int point, std::vector<std::pair<int,int>>& result) const {
        if (!node) return;
        if (maxHigh(node) < point) return;
        if (node->low <= point) result.push_back({node->low, node->high});
        if (!node->left || node->left->maxHigh >= point)
            query(node->left, point, result);
        if (node->low < point)
            query(node->right, point, result);
    }

    std::vector<std::pair<int,int>> query(int point) const {
        std::vector<std::pair<int,int>> result;
        query(root, point, result);
        return result;
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
};

bool contains(const std::vector<std::pair<int,int>>& v, int lo, int hi) {
    for (auto& p : v) if (p.first == lo && p.second == hi) return true;
    return false;
}

int main() {
    // Empty tree
    {
        IntervalTree t;
        auto res = t.query(5);
        assert(res.empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(2, 5);
        t.insert(15, 20);
        t.insert(5, 15);

        auto res = t.query(7);
        assert(contains(res, 1, 10));
        assert(contains(res, 5, 15));
        assert(!contains(res, 2, 5));
        assert(!contains(res, 15, 20));
        assert(res.size() == 2);
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 3);
        t.insert(3, 5);
        t.insert(5, 8);

        auto res = t.query(3);
        assert(contains(res, 1, 3));
        assert(contains(res, 3, 5));
        assert(!contains(res, 5, 8));
        assert(res.size() == 2);

        auto res2 = t.query(5);
        assert(contains(res2, 3, 5));
        assert(contains(res2, 5, 8));
        assert(res2.size() == 2);
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(2, 5);
        t.insert(15, 20);
        t.insert(5, 15);

        t.erase(2, 5);
        auto res = t.query(3);
        assert(!contains(res, 2, 5));
        assert(contains(res, 1, 10));

        t.erase(15, 20);
        auto res2 = t.query(17);
        assert(res2.empty());

        t.erase(5, 15);
        auto res3 = t.query(7);
        assert(res3.size() == 1);
        assert(contains(res3, 1, 10));
    }

    // No overlap cases
    {
        IntervalTree t;
        t.insert(1, 3);
        t.insert(10, 12);

        assert(t.query(5).empty());
        assert(t.query(100).empty());
        assert(t.query(0).empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
