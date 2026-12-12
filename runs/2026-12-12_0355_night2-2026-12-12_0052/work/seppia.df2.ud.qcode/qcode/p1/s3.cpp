#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

// Simple interval tree supporting insert, erase, and query(point).
// Intervals are inclusive: [lo, hi]. Overlap with point p means lo <= p <= hi.

struct Interval {
    int lo, hi;
    Interval(int l, int h) : lo(l), hi(h) {}
};

struct Node {
    Interval interval;
    int maxHi; // max hi in this subtree
    Node* left;
    Node* right;
    // Use a sentinel so we can match intervals for erasure
    Node(const Interval& iv) : interval(iv), maxHi(iv.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
public:
    IntervalTree() : root(nullptr) {}

    ~IntervalTree() { destroy(root); }

    void insert(int lo, int hi) {
        root = insertNode(root, Interval(lo, hi));
    }

    bool erase(int lo, int hi) {
        Interval target(lo, hi);
        bool removed = false;
        root = eraseNode(root, target, removed);
        return removed;
    }

    // Returns all intervals [l, r] such that l <= point <= r
    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        queryNode(root, point, result);
        return result;
    }

    bool empty() const { return root == nullptr; }

    size_t size() const { return count(root); }

private:
    Node* root;

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    static size_t count(Node* n) {
        if (!n) return 0;
        return 1 + count(n->left) + count(n->right);
    }

    static void updateMax(Node* n) {
        if (!n) return;
        n->maxHi = n->interval.hi;
        if (n->left)  n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }

    static Node* insertNode(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv.lo <= n->interval.lo)
            n->left = insertNode(n->left, iv);
        else
            n->right = insertNode(n->right, iv);
        updateMax(n);
        return n;
    }

    static Node* eraseNode(Node* n, const Interval& target, bool& removed) {
        if (!n) return nullptr;
        if (n->interval.lo == target.lo && n->interval.hi == target.hi) {
            removed = true;
            if (!n->left) {
                Node* r = n->right;
                delete n;
                return r;
            }
            if (!n->right) {
                Node* l = n->left;
                delete n;
                return l;
            }
            // Two children: find in-order successor
            Node* succ = n->right;
            while (succ->left) succ = succ->left;
            n->interval = succ->interval;
            n->right = eraseNode(n->right, succ->interval, removed);
            updateMax(n);
            return n;
        }
        if (target.lo <= n->interval.lo)
            n->left = eraseNode(n->left, target, removed);
        else
            n->right = eraseNode(n->right, target, removed);
        updateMax(n);
        return n;
    }

    static void queryNode(const Node* n, int point, std::vector<Interval>& result) {
        if (!n) return;
        if (n->maxHi < point) return; // no interval in this subtree can overlap
        queryNode(n->left, point, result);
        if (n->interval.lo <= point && point <= n->interval.hi)
            result.push_back(n->interval);
        if (n->interval.lo <= point) // prune right subtree
            queryNode(n->right, point, result);
    }
};

int main() {
    // --- Empty tree ---
    IntervalTree tree;
    assert(tree.empty());
    assert(tree.query(5).empty());
    assert(!tree.erase(1, 10)); // erase from empty tree
    std::cout << "empty tree tests passed\n";

    // --- Basic insert and single query ---
    tree.insert(15, 20);
    tree.insert(10, 30);
    tree.insert(5, 12);
    tree.insert(0, 5);
    assert(!tree.empty());
    assert(tree.size() == 4);

    auto res = tree.query(10);
    // Intervals containing point 10: [5,12], [10,30]
    assert(res.size() == 2);
    std::cout << "basic insert/query passed\n";

    // --- Touching endpoints (inclusive) ---
    // [5,12] covers 5, [0,5] covers 5
    res = tree.query(5);
    // [0,5] and [5,12] both contain point 5
    assert(res.size() == 2);
    // Point 15: [15,20] and [10,30]
    res = tree.query(15);
    assert(res.size() == 2);
    std::cout << "touching endpoints passed\n";

    // --- Point outside all intervals ---
    res = tree.query(100);
    assert(res.empty());
    res = tree.query(-1);
    assert(res.empty());
    std::cout << "outside point passed\n";

    // --- Erase ---
    assert(tree.erase(10, 30));
    assert(tree.size() == 3);
    // [10,30] is gone, query 15 should now return only [15,20]
    res = tree.query(15);
    assert(res.size() == 1);
    std::cout << "erase passed\n";

    // --- Erase nonexistent ---
    assert(!tree.erase(99, 100));
    assert(tree.size() == 3);

    // --- Erase and query after removal ---
    assert(tree.erase(0, 5));
    assert(tree.size() == 2);
    res = tree.query(5);
    // Only [5,12] remains containing 5
    assert(res.size() == 1);
    std::cout << "erase + query passed\n";

    // --- Erase all, verify empty ---
    assert(tree.erase(15, 20));
    assert(tree.erase(5, 12));
    assert(tree.empty());
    assert(tree.query(10).empty());
    std::cout << "erase all passed\n";

    // --- Overlapping intervals ---
    IntervalTree t2;
    t2.insert(1, 5);
    t2.insert(3, 7);
    t2.insert(4, 10);
    t2.insert(6, 8);
    res = t2.query(4);
    // [1,5], [3,7], [4,10] all contain 4
    assert(res.size() == 3);
    res = t2.query(6);
    // [3,7], [4,10], [6,8] all contain 6
    assert(res.size() == 3);
    res = t2.query(8);
    // [4,10], [6,8] contain 8
    assert(res.size() == 2);
    std::cout << "overlapping intervals passed\n";

    std::cout << "All tests passed!\n";
    return 0;
}
