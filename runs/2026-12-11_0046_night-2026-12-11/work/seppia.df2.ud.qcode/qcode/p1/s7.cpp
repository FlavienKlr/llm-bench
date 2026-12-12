#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
    int low, high;
    bool operator<(const Interval& o) const {
        if (low != o.low) return low < o.low;
        return high < o.high;
    }
    bool operator==(const Interval& o) const { return low == o.low && high == o.high; }
};

struct Node {
    Interval iv;
    int maxHigh;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxHigh(i.high), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;
    static int maxH(Node* n) { return n ? n->maxHigh : -2147483648; }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv.low <= node->iv.low) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        if (iv.high > node->maxHigh) node->maxHigh = iv.high;
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (!(iv < node->iv) && !(node->iv < iv)) {
            // Found the interval
            if (!node->left) {
                Node* r = node->right;
                delete node;
                return r;
            }
            Node* tmp = minValueNode(node->left);
            node->iv = tmp->iv;
            node->maxHigh = node->iv.high;
            node->left = erase(node->left, tmp->iv);
        } else if (iv.low <= node->iv.low) {
            node->left = erase(node->left, iv);
        } else {
            node->right = erase(node->right, iv);
        }
        if (!node) return nullptr;
        node->maxHigh = std::max(maxH(node->left), maxH(node->right));
        if (node->iv.high > node->maxHigh) node->maxHigh = node->iv.high;
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& result) const {
        if (!node) return;
        if (node->maxHigh < point) return;
        query(node->left, point, result);
        if (node->iv.low <= point && point <= node->iv.high)
            result.push_back(node->iv);
        if (node->iv.low <= point)
            query(node->right, point, result);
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

    void insert(const Interval& iv) { root = insert(root, iv); }

    void erase(const Interval& iv) { root = erase(root, iv); }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        query(root, point, result);
        std::sort(result.begin(), result.end());
        return result;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Test on empty tree
    IntervalTree tree;
    assert(tree.empty());
    auto res = tree.query(5);
    assert(res.empty());

    // Insert intervals
    tree.insert({15, 20});
    tree.insert({10, 30});
    tree.insert({17, 19});
    tree.insert({5, 20});

    // Query point 10: should find [10,30], [5,20]
    res = tree.query(10);
    assert(res.size() == 2);
    assert(res[0] == Interval{5, 20});
    assert(res[1] == Interval{10, 30});

    // Query point 18: should find [15,20], [10,30], [17,19], [5,20]
    res = tree.query(18);
    assert(res.size() == 4);

    // Query point 25: should find [10,30]
    res = tree.query(25);
    assert(res.size() == 1);
    assert(res[0] == Interval{10, 30});

    // Touching endpoints: query at 20 should include [15,20] and [5,20] and [10,30]
    res = tree.query(20);
    assert(res.size() == 3);

    // Touching endpoints: query at 30 should include [10,30]
    res = tree.query(30);
    assert(res.size() == 1);
    assert(res[0] == Interval{10, 30});

    // Query outside all intervals
    res = tree.query(100);
    assert(res.empty());

    res = tree.query(0);
    assert(res.empty());

    // Erase [10,30]
    tree.erase({10, 30});
    res = tree.query(25);
    assert(res.empty());

    res = tree.query(18);
    assert(res.size() == 3); // [15,20],[17,19],[5,20]

    // Erase [5,20]
    tree.erase({5, 20});
    res = tree.query(18);
    assert(res.size() == 2); // [15,20],[17,19]

    // Erase remaining
    tree.erase({15, 20});
    tree.erase({17, 19});
    assert(tree.empty());
    res = tree.query(18);
    assert(res.empty());

    // Duplicate intervals
    tree.insert({1, 5});
    tree.insert({1, 5});
    res = tree.query(3);
    assert(res.size() == 2);

    // Erase one duplicate
    tree.erase({1, 5});
    res = tree.query(3);
    assert(res.size() == 1);

    // Erase last
    tree.erase({1, 5});
    assert(tree.empty());

    // Single-element point interval
    tree.insert({7, 7});
    res = tree.query(7);
    assert(res.size() == 1);
    res = tree.query(6);
    assert(res.empty());
    res = tree.query(8);
    assert(res.empty());

    std::cout << "All tests passed.\n";
    return 0;
}
