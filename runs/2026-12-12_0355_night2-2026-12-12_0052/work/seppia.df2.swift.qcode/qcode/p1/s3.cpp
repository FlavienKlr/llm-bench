#include <cassert>
#include <algorithm>
#include <vector>
#include <iostream>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    Interval iv;
    int maxEnd;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
};

int maxVal(int a, int b) { return a > b ? a : b; }

Node* insert(Node* node, const Interval& iv) {
    if (!node) return new Node(iv);
    if (iv < node->iv) {
        node->left = insert(node->left, iv);
    } else {
        node->right = insert(node->right, iv);
    }
    node->maxEnd = maxVal(node->maxEnd, iv.hi);
    return node;
}

Node* erase(Node* node, const Interval& iv) {
    if (!node) return nullptr;
    if (iv < node->iv) {
        node->left = erase(node->left, iv);
    } else if (node->iv.lo == iv.lo && node->iv.hi == iv.hi) {
        if (!node->left) {
            Node* r = node->right;
            delete node;
            return r;
        }
        if (!node->right) {
            Node* l = node->left;
            delete node;
            return l;
        }
        // Find in-order successor
        Node* succ = node->right;
        while (succ->left) succ = succ->left;
        node->iv = succ->iv;
        node->right = erase(node->right, succ->iv);
    } else {
        node->right = erase(node->right, iv);
    }
    if (!node) return nullptr;
    // Recompute maxEnd
    node->maxEnd = node->iv.hi;
    if (node->left) node->maxEnd = maxVal(node->maxEnd, node->left->maxEnd);
    if (node->right) node->maxEnd = maxVal(node->maxEnd, node->right->maxEnd);
    return node;
}

void query(const Node* node, int pt, std::vector<Interval>& result) {
    if (!node) return;
    if (node->maxEnd < pt) return;
    if (node->left) query(node->left, pt, result);
    if (node->iv.lo <= pt && pt <= node->iv.hi) result.push_back(node->iv);
    if (node->iv.lo > pt) return;
    if (node->right) query(node->right, pt, result);
}

void destroy(Node* node) {
    if (!node) return;
    destroy(node->left);
    destroy(node->right);
    delete node;
}

int main() {
    Node* root = nullptr;

    // Test: empty tree query
    std::vector<Interval> res;
    query(root, 5, res);
    assert(res.empty());

    // Insert intervals
    root = insert(root, {1, 5});
    root = insert(root, {3, 8});
    root = insert(root, {6, 10});
    root = insert(root, {12, 15});
    root = insert(root, {0, 2});

    // Query point 4 -> overlaps [1,5] and [3,8]
    res.clear();
    query(root, 4, res);
    std::sort(res.begin(), res.end());
    assert(res.size() == 2);
    assert(res[0].lo == 1 && res[0].hi == 5);
    assert(res[1].lo == 3 && res[1].hi == 8);

    // Touching endpoints: point 6 overlaps [6,10] and [3,8]
    res.clear();
    query(root, 6, res);
    std::sort(res.begin(), res.end());
    assert(res.size() == 2);

    // Point 0 overlaps [0,2] and [1,5]
    res.clear();
    query(root, 0, res);
    assert(res.size() == 2);

    // Point 16 overlaps nothing
    res.clear();
    query(root, 16, res);
    assert(res.empty());

    // Erase [3,8]
    root = erase(root, {3, 8});

    // Query point 4 -> overlaps [1,5] only
    res.clear();
    query(root, 4, res);
    assert(res.size() == 1);
    assert(res[0].lo == 1 && res[0].hi == 5);

    // Erase non-existent interval (no-op)
    root = erase(root, {100, 200});

    // Erase all remaining
    root = erase(root, {0, 2});
    root = erase(root, {1, 5});
    root = erase(root, {6, 10});
    root = erase(root, {12, 15});

    // Empty tree query
    res.clear();
    query(root, 5, res);
    assert(res.empty());

    std::cout << "All tests passed.\n";
    destroy(root);
    return 0;
}
