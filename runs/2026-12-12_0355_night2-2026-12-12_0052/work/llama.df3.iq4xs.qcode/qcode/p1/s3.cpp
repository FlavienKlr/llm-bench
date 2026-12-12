#include <cassert>
#include <algorithm>
#include <vector>
#include <optional>
#include <iostream>

struct Interval {
    int lo, hi;
};

struct Node {
    int lo, hi, maxHi;
    Node *left = nullptr, *right = nullptr;
    Node(int lo, int hi) : lo(lo), hi(hi), maxHi(hi) {}
};

class IntervalTree {
    Node* root = nullptr;
    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    Node* insert(Node* node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->lo) {
            node->right = insert(node->right, lo, hi);
        } else {
            node->left = insert(node->left, lo, hi);
        }
        node->maxHi = std::max({node->maxHi, hi, maxHi(node->left), maxHi(node->right)});
        return node;
    }

    Node* minNode(Node* node) {
        while (node && node->left) node = node->left;
        return node;
    }

    Node* erase(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        if (lo < node->lo) {
            node->left = erase(node->left, lo, hi);
        } else if (lo > node->lo) {
            node->right = erase(node->right, lo, hi);
        } else if (hi != node->hi) {
            // find a duplicate to remove in subtree
            if (node->left) {
                node->left = erase(node->left, lo, hi);
            } else if (node->right) {
                node->right = erase(node->right, lo, hi);
            }
        } else {
            // exact match (lo, hi) at this node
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
            Node* succ = minNode(node->right);
            node->lo = succ->lo;
            node->hi = succ->hi;
            node->right = erase(node->right, succ->lo, succ->hi);
        }
        if (!node) return nullptr;
        node->maxHi = std::max({node->hi, maxHi(node->left), maxHi(node->right)});
        return node;
    }

    void query(Node* node, int pt, std::vector<Interval>& out) {
        if (!node) return;
        if (node->maxHi < pt) return;
        if (node->lo <= pt) {
            // interval might contain pt; check all overlapping
            if (node->lo <= pt && pt <= node->hi)
                out.push_back({node->lo, node->hi});
            query(node->left, pt, out);
            // also search right subtree for intervals with lo <= pt
            if (node->right && node->right->lo <= pt)
                query(node->right, pt, out);
        } else {
            // node->lo > pt, search both subtrees
            query(node->left, pt, out);
            query(node->right, pt, out);
        }
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) { root = insert(root, lo, hi); }
    void erase(int lo, int hi) { root = erase(root, lo, hi); }

    std::vector<Interval> query(int pt) {
        std::vector<Interval> out;
        query(root, pt, out);
        return out;
    }

    bool empty() { return root == nullptr; }
};

int main() {
    // Test 1: Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(0);
        assert(res.empty());
    }

    // Test 2: Basic overlap
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(6, 10);
        t.insert(3, 8);
        auto res = t.query(4);
        // [1,5] overlaps 4, [3,8] overlaps 4, [6,10] does not
        assert(res.size() == 2);
    }

    // Test 3: Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        auto res = t.query(5);
        // Both intervals include 5
        assert(res.size() == 2);
    }

    // Test 4: Point not overlapping any interval
    {
        IntervalTree t;
        t.insert(1, 3);
        t.insert(7, 9);
        auto res = t.query(5);
        assert(res.empty());
    }

    // Test 5: Erase an interval
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(6, 10);
        auto res = t.query(7);
        assert(res.size() == 2); // [3,8] and [6,10]
        t.erase(3, 8);
        res = t.query(7);
        assert(res.size() == 1); // only [6,10]
        res = t.query(4);
        assert(res.size() == 1); // only [1,5]
    }

    // Test 6: Erase all intervals
    {
        IntervalTree t;
        t.insert(2, 4);
        t.erase(2, 4);
        assert(t.empty());
        auto res = t.query(3);
        assert(res.empty());
    }

    // Test 7: Multiple intervals overlapping at boundary
    {
        IntervalTree t;
        t.insert(0, 10);
        t.insert(10, 20);
        t.insert(20, 30);
        auto res = t.query(10);
        assert(res.size() == 2); // [0,10] and [10,20]
    }

    // Test 8: Insert after erase
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.erase(5, 10);
        t.insert(5, 10);
        auto res = t.query(5);
        assert(res.size() == 2); // [1,5] and [5,10]
    }

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
