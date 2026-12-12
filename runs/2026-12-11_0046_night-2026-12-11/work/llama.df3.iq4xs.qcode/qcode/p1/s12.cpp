#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct Interval {
    int low, high;
    bool operator<(const Interval& o) const { return low < o.low || (low == o.low && high < o.high); }
    bool operator==(const Interval& o) const { return low == o.low && high == o.high; }
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHigh;
        Node* left;
        Node* right;
        Node(const Interval& i) : iv(i), maxHigh(i.high), left(nullptr), right(nullptr) {}
    };

    int maxHigh(Node* n) { return n ? n->maxHigh : INT32_MIN; }

    void pullUp(Node* n) {
        if (n) n->maxHigh = std::max({n->iv.high, maxHigh(n->left), maxHigh(n->right)});
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxHigh = std::max(node->maxHigh, iv.high);
        return node;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (node->iv == iv) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto r = node->left; delete node; return r; }
            // find in-order successor
            Node* succ = node->right;
            while (succ->left) succ = succ->left;
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        } else if (iv < node->iv) {
            node->left = erase(node->left, iv);
        } else {
            node->right = erase(node->right, iv);
        }
        if (node) pullUp(node);
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& result) const {
        if (!node) return;
        if (maxHigh(node) < point) return;
        if (node->iv.low <= point && point <= node->iv.high)
            result.push_back(node->iv);
        if (node->left && node->left->iv.low <= point)
            query(node->left, point, result);
        if (!node->right || node->right->iv.low <= point)
            query(node->right, point, result);
        else if (maxHigh(node->right) >= point)
            query(node->right, point, result);
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    Node* root;

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void insert(const Interval& iv) { root = insert(root, iv); }

    bool erase(const Interval& iv) {
        // Check existence first
        auto* cur = root;
        bool found = false;
        while (cur) {
            if (cur->iv == iv) { found = true; break; }
            else if (iv < cur->iv) cur = cur->left;
            else cur = cur->right;
        }
        if (!found) return false;
        root = erase(root, iv);
        return true;
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        query(root, point, result);
        std::sort(result.begin(), result.end());
        return result;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree tree;
    assert(tree.empty());
    assert(tree.query(5).empty());
    assert(!tree.erase({1, 10}));

    // Insert and query overlapping
    tree.insert({1, 10});
    tree.insert({2, 5});
    tree.insert({12, 15});
    tree.insert({5, 8});
    assert(!tree.empty());

    {
        auto res = tree.query(5);
        // [1,10], [2,5], [5,8] all overlap point 5
        assert(res.size() == 3);
    }
    {
        auto res = tree.query(13);
        assert(res.size() == 1);
        assert(res[0] == Interval{12, 15});
    }
    {
        auto res = tree.query(100);
        assert(res.empty());
    }

    // Touching endpoints (point == low or point == high)
    {
        auto res = tree.query(1);
        // [1,10] overlaps at point 1 (inclusive)
        assert(res.size() == 1);
        assert(res[0] == Interval{1, 10});
    }
    {
        auto res = tree.query(10);
        // [1,10] overlaps at point 10
        assert(res.size() == 1);
        assert(res[0] == Interval{1, 10});
    }

    // Erase
    assert(tree.erase({2, 5}));
    assert(!tree.erase({2, 5})); // already erased
    {
        auto res = tree.query(5);
        // [1,10], [5,8] remain (2,5 removed)
        assert(res.size() == 2);
    }
    {
        auto res = tree.query(3);
        // [1,10] only
        assert(res.size() == 1);
        assert(res[0] == Interval{1, 10});
    }

    // Erase everything, verify empty
    tree.erase({1, 10});
    tree.erase({5, 8});
    tree.erase({12, 15});
    assert(tree.empty());
    assert(tree.query(7).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
