#include <algorithm>
#include <cassert>
#include <vector>

class IntervalTree {
    struct Node {
        int low, high, maxHigh;
        Node *left, *right;
        Node(int l, int h) : low(l), high(h), maxHigh(h), left(nullptr), right(nullptr) {}
    };
    Node *root;

    int maxVal(int a, int b) { return a > b ? a : b; }

    Node* insert(Node* node, int low, int high) {
        if (!node) return new Node(low, high);
        if (low <= node->low) node->left = insert(node->left, low, high);
        else node->right = insert(node->right, low, high);
        node->maxHigh = maxVal(node->maxHigh, maxVal(low, high));
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, int low, int high) {
        if (!node) return nullptr;
        if (node->low == low && node->high == high) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto r = node->left; delete node; return r; }
            Node* succ = minValueNode(node->right);
            node->low = succ->low;
            node->high = succ->high;
            node->right = erase(node->right, succ->low, succ->high);
        } else if (low <= node->low) {
            node->left = erase(node->left, low, high);
        } else {
            node->right = erase(node->right, low, high);
        }
        if (!node) return nullptr;
        node->maxHigh = node->high;
        if (node->left) node->maxHigh = maxVal(node->maxHigh, node->left->maxHigh);
        if (node->right) node->maxHigh = maxVal(node->maxHigh, node->right->maxHigh);
        return node;
    }

    void queryHelper(Node* node, int pt, std::vector<std::pair<int,int>>& res) const {
        if (!node) return;
        if (node->maxHigh < pt) return;
        if (node->left) queryHelper(node->left, pt, res);
        if (node->low <= pt && pt <= node->high) res.push_back({node->low, node->high});
        else if (node->right && node->low > pt) queryHelper(node->right, pt, res);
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

    void insert(int low, int high) { root = insert(root, low, high); }
    void erase(int low, int high) { root = erase(root, low, high); }
    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> res;
        queryHelper(root, pt, res);
        return res;
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        auto r = t.query(5);
        assert(r.empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(2, 8);
        t.insert(10, 15);
        auto r = t.query(3);
        assert(r.size() == 2);
    }

    // Point not overlapping any interval
    {
        IntervalTree t;
        t.insert(1, 3);
        t.insert(7, 9);
        auto r = t.query(5);
        assert(r.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        auto r = t.query(5);
        assert(r.size() == 2); // both touch at 5
        auto r2 = t.query(1);
        assert(r2.size() == 1);
        auto r3 = t.query(10);
        assert(r3.size() == 1);
    }

    // Single point interval
    {
        IntervalTree t;
        t.insert(3, 3);
        t.insert(1, 10);
        auto r = t.query(3);
        assert(r.size() == 2);
        auto r2 = t.query(4);
        assert(r2.size() == 1);
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(3, 7);
        t.insert(15, 20);
        auto r = t.query(5);
        assert(r.size() == 2);
        t.erase(3, 7);
        auto r2 = t.query(5);
        assert(r2.size() == 1);
        t.erase(1, 10);
        auto r3 = t.query(5);
        assert(r3.empty());
        auto r4 = t.query(17);
        assert(r4.size() == 1);
    }

    // Erase non-existent (no-op)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.erase(10, 20);
        auto r = t.query(3);
        assert(r.size() == 1);
    }

    // Many intervals at same point
    {
        IntervalTree t;
        for (int i = 0; i < 5; i++) t.insert(i, i + 10);
        auto r = t.query(5);
        assert(r.size() == 5);
    }

    return 0;
}
