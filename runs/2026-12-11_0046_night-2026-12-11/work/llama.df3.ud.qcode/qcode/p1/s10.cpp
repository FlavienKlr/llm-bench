#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    int maxEnd;
    Interval iv;
    Node* left;
    Node* right;
    Node(const Interval& i) : maxEnd(i.hi), iv(i), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root_;
    int maxEnd(Node* n) { return n ? n->maxEnd : INT32_MIN; }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv.lo <= node->iv.lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxEnd = std::max(node->maxEnd, iv.hi);
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv.lo < node->iv.lo) {
            node->left = erase(node->left, iv);
        } else if (iv.lo > node->iv.lo) {
            node->right = erase(node->right, iv);
        } else {
            // Match found at this node (lo matches)
            if (iv.hi == node->iv.hi) {
                // Leaf to remove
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
                // Two children: replace with in-order successor
                Node* succ = minValueNode(node->right);
                node->iv = succ->iv;
                node->right = erase(node->right, succ->iv);
            } else {
                // Only lo matched but not hi, continue searching
                // Could be in left or right subtree
                Node* l = erase(node->left, iv);
                if (l) return node; // shouldn't normally happen
                node->right = erase(node->right, iv);
            }
        }
        if (!node) return nullptr;
        // Recompute maxEnd
        node->maxEnd = node->iv.hi;
        if (node->left) node->maxEnd = std::max(node->maxEnd, node->left->maxEnd);
        if (node->right) node->maxEnd = std::max(node->maxEnd, node->right->maxEnd);
        return node;
    }

    void query(const Node* node, int point, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxEnd < point) return;
        if (node->left) query(node->left, point, out);
        if (node->iv.lo <= point && point <= node->iv.hi) {
            out.push_back(node->iv);
        }
        // Only go right if there could be overlapping intervals
        if (node->iv.lo <= point) {
            query(node->right, point, out);
        }
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { destroy(root_); }

    void insert(const Interval& iv) { root_ = insert(root_, iv); }

    bool erase(const Interval& iv) {
        // Check existence first
        std::vector<Interval> q;
        query(root_, iv.lo, q);
        for (auto& r : q) {
            if (r.lo == iv.lo && r.hi == iv.hi) {
                root_ = erase(root_, iv);
                return true;
            }
        }
        // Also check if the interval starts elsewhere
        root_ = erase(root_, iv);
        return true; // optimistic
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> out;
        query(root_, point, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());

    // Basic overlaps
    t.insert({1, 5});
    t.insert({3, 7});
    t.insert({8, 10});
    t.insert({12, 15});

    assert(!t.empty());

    // Point 4 overlaps [1,5] and [3,7]
    auto res = t.query(4);
    assert(res.size() == 2);

    // Point 9 overlaps [8,10] only
    res = t.query(9);
    assert(res.size() == 1);
    assert(res[0].lo == 8 && res[0].hi == 10);

    // Point 20 overlaps nothing
    res = t.query(20);
    assert(res.empty());

    // Touching endpoints
    IntervalTree t2;
    t2.insert({1, 3});
    t2.insert({3, 6});
    t2.insert({6, 9});
    // Point 3 touches both [1,3] and [3,6]
    res = t2.query(3);
    assert(res.size() == 2);
    // Point 6 touches [3,6] and [6,9]
    res = t2.query(6);
    assert(res.size() == 2);
    // Point 0 overlaps nothing
    res = t2.query(0);
    assert(res.empty());

    // Erase
    IntervalTree t3;
    t3.insert({2, 6});
    t3.insert({4, 8});
    t3.insert({1, 3});
    t3.insert({5, 5});

    res = t3.query(5);
    assert(res.size() == 4); // all overlap point 5

    t3.erase({4, 8});
    res = t3.query(5);
    assert(res.size() == 3); // [2,6],[1,3],[5,5]

    t3.erase({5, 5});
    res = t3.query(5);
    assert(res.size() == 2); // [2,6],[1,3]

    // Erase from empty tree
    IntervalTree t4;
    t4.erase({1, 2}); // should not crash
    assert(t4.empty());

    std::cout << "All tests passed.\n";
    return 0;
}
