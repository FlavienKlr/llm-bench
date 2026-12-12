#include <cassert>
#include <vector>
#include <algorithm>

struct Interval {
    int low, high;
};

struct Node {
    int high;
    int maxHigh;
    Interval interval;
    Node* left;
    Node* right;
    Node(Interval iv) : interval(iv), high(iv.high), maxHigh(iv.high), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;
    int getMaxHigh(Node* n) { return n ? n->maxHigh : -2147483647; }

    Node* insert(Node* node, Interval iv) {
        if (!node) return new Node(iv);
        if (iv.low <= node->interval.low) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxHigh = std::max({node->high, getMaxHigh(node->left), getMaxHigh(node->right)});
        return node;
    }

    Node* minimum(Node* node) {
        while (node && node->left) node = node->left;
        return node;
    }

    Node* erase(Node* node, Interval iv) {
        if (!node) return nullptr;
        if (iv.low == node->interval.low && iv.high == node->interval.high) {
            if (!node->left) { Node* r = node->right; delete node; return r; }
            if (!node->right) { Node* l = node->left; delete node; return l; }
            Node* succ = minimum(node->right);
            node->interval = succ->interval;
            node->high = node->interval.high;
            node->right = erase(node->right, succ->interval);
        } else if (iv.low <= node->interval.low) {
            node->left = erase(node->left, iv);
        } else {
            node->right = erase(node->right, iv);
        }
        if (!node) return nullptr;
        node->maxHigh = std::max({node->high, getMaxHigh(node->left), getMaxHigh(node->right)});
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& result) {
        if (!node) return;
        if (node->maxHigh < point) return;
        query(node->left, point, result);
        if (node->interval.low <= point && node->interval.high >= point) {
            result.push_back(node->interval);
        }
        if (point <= node->interval.low) {
            query(node->right, point, result);
        }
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
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) { root = insert(root, iv); }
    void erase(Interval iv) { root = erase(root, iv); }

    std::vector<Interval> query(int point) {
        std::vector<Interval> result;
        query(root, point, result);
        return result;
    }

    bool empty() { return root == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t1;
    assert(t1.empty());
    assert(t1.query(5).empty());

    // Basic overlaps
    IntervalTree t2;
    t2.insert({1, 5});
    t2.insert({3, 8});
    t2.insert({10, 12});
    t2.insert({6, 9});
    t2.insert({14, 20});

    auto res = t2.query(4);
    assert(res.size() == 2);

    res = t2.query(7);
    assert(res.size() == 2);

    res = t2.query(11);
    assert(res.size() == 1);

    res = t2.query(0);
    assert(res.empty());

    res = t2.query(25);
    assert(res.empty());

    // Touching endpoints (inclusive)
    IntervalTree t3;
    t3.insert({1, 5});
    t3.insert({5, 10});
    res = t3.query(5);
    assert(res.size() == 2);

    // Erase
    IntervalTree t4;
    t4.insert({1, 10});
    t4.insert({3, 7});
    t4.insert({8, 15});
    assert(t4.query(9).size() == 2);

    t4.erase({3, 7});
    assert(t4.query(9).size() == 1);
    res = t4.query(5);
    assert(res.empty());

    t4.erase({8, 15});
    assert(t4.query(9).empty());

    t4.erase({1, 10});
    assert(t4.empty());
    assert(t4.query(5).empty());

    // Erase then reinsert
    t4.insert({2, 4});
    assert(!t4.empty());
    assert(t4.query(3).size() == 1);

    return 0;
}
