#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

namespace {

struct Interval {
    int lo, hi; // inclusive
};

struct Node {
    int center; // center of this node's range
    std::vector<int> left, right; // intervals whose range is fully inside left/right half
    std::vector<int> overlaps;   // intervals that contain the center
    int cLo, cHi;               // center-point interval (not used in center mode)
    Node* left_child = nullptr;
    Node* right_child = nullptr;
};

// Simpler approach: use an augmented BST keyed on interval start,
// storing max-end at each subtree.

struct ITNode {
    Interval iv;
    int max_hi;
    ITNode* left = nullptr;
    ITNode* right = nullptr;
    ITNode(int l, int h) : iv{l, h}, max_hi(h) {}
};

void update_max(ITNode* n) {
    if (!n) return;
    n->max_hi = n->iv.hi;
    if (n->left)  n->max_hi = std::max(n->max_hi, n->left->max_hi);
    if (n->right) n->max_hi = std::max(n->max_hi, n->right->max_hi);
}

void insert(ITNode*& node, int lo, int hi) {
    if (!node) { node = new ITNode(lo, hi); return; }
    // order by lo, then hi
    if (std::make_tuple(lo, hi) < std::make_tuple(node->iv.lo, node->iv.hi))
        node->left = (node->left, insert_helper(node->left, lo, hi));
    else
        node->right = insert_helper(node->right, lo, hi);
    update_max(node);
}

// helper for clean recursion
ITNode* insert_helper(ITNode* node, int lo, int hi) {
    if (!node) return new ITNode(lo, hi);
    if (std::make_tuple(lo, hi) < std::make_tuple(node->iv.lo, node->iv.hi))
        node->left = insert_helper(node->left, lo, hi);
    else
        node->right = insert_helper(node->right, lo, hi);
    update_max(node);
    return node;
}

void collect_overlapping(ITNode* node, int point, std::vector<Interval>& out) {
    if (!node) return;
    if (node->max_hi < point) return; // no interval in this subtree reaches point
    collect_overlapping(node->left, point, out);
    if (node->iv.lo <= point && point <= node->iv.hi)
        out.push_back(node->iv);
    collect_overlapping(node->right, point, out);
}

void erase(ITNode*& node, int lo, int hi) {
    if (!node) return;
    if (node->iv.lo == lo && node->iv.hi == hi) {
        if (!node->left && !node->right) { delete node; node = nullptr; return; }
        if (!node->left) { ITNode* r = node->right; delete node; node = r; return; }
        if (!node->right) { ITNode* l = node->left; delete node; node = l; return; }
        // two children: find in-order successor (min of right)
        ITNode* par = node->right;
        while (par->left) par = par->left;
        node->iv = par->iv;
        node->max_hi = par->max_hi;
        erase(node->right, par->iv.lo, par->iv.hi);
        update_max(node);
        return;
    }
    if (std::make_tuple(lo, hi) < std::make_tuple(node->iv.lo, node->iv.hi))
        erase(node->left, lo, hi);
    else
        erase(node->right, lo, hi);
    update_max(node);
}

void destroy(ITNode* node) {
    if (!node) return;
    destroy(node->left);
    destroy(node->right);
    delete node;
}

struct IntervalTree {
    ITNode* root = nullptr;

    void insert(int lo, int hi) { root = insert_helper(root, lo, hi); }

    void erase(int lo, int hi) { erase(root, lo, hi); }

    std::vector<Interval> query(int point) {
        std::vector<Interval> res;
        collect_overlapping(root, point, res);
        return res;
    }

    bool empty() const { return root == nullptr; }

    ~IntervalTree() { destroy(root); }
    IntervalTree() {}
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
};

} // anonymous namespace

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());

    // Basic inserts
    t.insert(1, 10);
    t.insert(2, 5);
    t.insert(8, 15);
    t.insert(12, 20);
    assert(!t.empty());

    // Overlap queries
    auto r = t.query(3);
    // (1,10) and (2,5) overlap 3
    assert(r.size() == 2);

    r = t.query(9);
    // (1,10) and (8,15) overlap 9
    assert(r.size() == 2);

    r = t.query(14);
    // (8,15) and (12,20) overlap 14
    assert(r.size() == 2);

    // Point outside all intervals
    r = t.query(0);
    assert(r.empty());
    r = t.query(25);
    assert(r.empty());

    // Touching endpoints (inclusive)
    t.insert(30, 40);
    t.insert(50, 60);
    r = t.query(30); // (30,40) includes 30
    assert(r.size() == 1);
    r = t.query(40); // (30,40) includes 40
    assert(r.size() == 1);
    r = t.query(45); // nothing overlaps 45
    assert(r.empty());

    // Erase
    t.erase(1, 10);
    r = t.query(9);
    // (1,10) removed; only (8,15) remains
    bool found_8_15 = false;
    for (auto& iv : r) if (iv.lo == 8 && iv.hi == 15) found_8_15 = true;
    assert(found_8_15);

    t.erase(8, 15);
    r = t.query(9);
    assert(r.empty());

    // Erase all, then query
    t.erase(2, 5);
    t.erase(12, 20);
    t.erase(30, 40);
    t.erase(50, 60);
    assert(t.empty());
    assert(t.query(10).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
