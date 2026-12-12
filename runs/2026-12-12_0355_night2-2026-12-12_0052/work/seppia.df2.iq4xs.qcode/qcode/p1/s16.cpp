#include <algorithm>
#include <cassert>
#include <vector>
#include <utility>

using Interval = std::pair<int,int>;

struct Node {
    Interval interval;
    int max_end;
    Node *left = nullptr, *right = nullptr;
    Node(Interval ivt) : interval(ivt), max_end(ivt.second) {}
};

class IntervalTree {
    Node* root = nullptr;
    int nodeCount = 0;

    int maxEnd(Node* n) {
        return n ? n->max_end : -1e9;
    }

    Node* insert(Node* node, Interval ivt) {
        if (!node) { ++nodeCount; return new Node(ivt); }
        if (ivt.first <= node->interval.first) {
            node->left = insert(node->left, ivt);
        } else {
            node->right = insert(node->right, ivt);
        }
        node->max_end = std::max(node->max_end, ivt.second);
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, Interval ivt) {
        if (!node) return nullptr;
        if (node->interval == ivt) {
            if (!node->left && !node->right) { delete node; --nodeCount; return nullptr; }
            if (!node->left) { Node* r = node->right; delete node; --nodeCount; return r; }
            if (!node->right) { Node* l = node->left; delete node; --nodeCount; return l; }
            Node* succ = minValueNode(node->right);
            node->interval = succ->interval;
            node->max_end = succ->interval.second;
            node->right = erase(node->right, succ->interval);
        } else if (ivt.first <= node->interval.first) {
            node->left = erase(node->left, ivt);
        } else {
            node->right = erase(node->right, ivt);
        }
        if (node) {
            node->max_end = maxEnd(node);
            if (node->left) node->max_end = std::max(node->max_end, node->left->max_end);
            if (node->right) node->max_end = std::max(node->max_end, node->right->max_end);
        }
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& result) {
        if (!node) return;
        if (node->max_end < point) return;
        if (node->interval.first <= point && point <= node->interval.second)
            result.push_back(node->interval);
        if (node->left && node->left->interval.first <= point)
            query(node->left, point, result);
        if (node->right)
            query(node->right, point, result);
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    ~IntervalTree() { destroy(root); }

    void insert(Interval ivt) { root = insert(root, ivt); }

    void erase(Interval ivt) { root = erase(root, ivt); }

    std::vector<Interval> query(int point) {
        std::vector<Interval> result;
        query(root, point, result);
        return result;
    }

    bool empty() const { return nodeCount == 0; }
    int size() const { return nodeCount; }
};

int main() {
    // Empty tree
    IntervalTree tree;
    assert(tree.empty());
    assert(tree.query(5).empty());

    // Basic insert and overlap
    tree.insert({10, 20});
    tree.insert({15, 25});
    tree.insert({5, 12});
    assert(!tree.empty());
    assert(tree.size() == 3);

    // Point 17 overlaps [10,20] and [15,25] but not [5,12]
    auto res = tree.query(17);
    assert(res.size() == 2);

    // Point 11 overlaps [10,20] and [5,12]
    res = tree.query(11);
    assert(res.size() == 2);

    // Point 25 overlaps [15,25] only (endpoint inclusive)
    res = tree.query(25);
    assert(res.size() == 1);
    assert(res[0] == Interval{15, 25});

    // Point 10 overlaps [10,20] and [5,12] (start endpoint inclusive)
    res = tree.query(10);
    assert(res.size() == 2);

    // Touching endpoints: [10,20] and point 20 is included
    // Point 21 no overlap for that interval
    res = tree.query(21);
    // [15,25] contains 21, [10,20] does not
    assert(res.size() == 1);

    // Point outside all intervals
    res = tree.query(100);
    assert(res.empty());
    res = tree.query(0);
    assert(res.empty());

    // Erase test
    tree.erase({15, 25});
    assert(tree.size() == 2);
    res = tree.query(17);
    assert(res.size() == 1); // only [10,20]
    assert(res[0] == Interval{10, 20});

    // Erase non-existent interval (should not crash)
    tree.erase({100, 200});
    assert(tree.size() == 2);

    // Erase remaining, tree becomes empty
    tree.erase({10, 20});
    tree.erase({5, 12});
    assert(tree.empty());
    assert(tree.query(10).empty());

    // Additional test: overlapping intervals at boundaries
    IntervalTree t2;
    t2.insert({1, 5});
    t2.insert({5, 10});
    t2.insert({10, 15});
    // Point 5 overlaps [1,5] and [5,10]
    res = t2.query(5);
    assert(res.size() == 2);
    // Point 15 overlaps [10,15]
    res = t2.query(15);
    assert(res.size() == 1);
    // Point 1 overlaps [1,5]
    res = t2.query(1);
    assert(res.size() == 1);
    // Point 0 overlaps nothing
    res = t2.query(0);
    assert(res.empty());

    return 0;
}
