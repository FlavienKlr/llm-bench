#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    int mx;
    int lo, hi;
    Node* left;
    Node* right;
    Node(int l, int h) : mx(std::max(l, h)), lo(l), hi(h), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;

    int nodeMax(Node* n) { return n ? n->mx : -2000000000; }

    void insert(Node*& node, int lo, int hi) {
        if (!node) {
            node = new Node(lo, hi);
            return;
        }
        if (lo <= node->lo) {
            insert(node->left, lo, hi);
        } else {
            insert(node->right, lo, hi);
        }
        node->mx = std::max({node->mx, lo, hi});
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* eraseNode(Node*& node, int lo, int hi) {
        if (!node) return nullptr;
        if (lo < node->lo) {
            node->left = eraseNode(node->left, lo, hi);
        } else if (lo > node->lo) {
            node->right = eraseNode(node->right, lo, hi);
        } else if (hi == node->hi) {
            // Found exact match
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
            Node* succ = minValueNode(node->right);
            node->lo = succ->lo;
            node->hi = succ->hi;
            node->right = eraseNode(node->right, succ->lo, succ->hi);
        } else {
            // lo matches but hi doesn't — go right
            node->right = eraseNode(node->right, lo, hi);
        }
        if (!node) return nullptr;
        node->mx = std::max(nodeMax(node->left), nodeMax(node->right));
        node->mx = std::max(node->mx, std::max(node->lo, node->hi));
        return node;
    }

    void query(Node* node, int pt, std::vector<std::pair<int,int>>& res) const {
        if (!node) return;
        if (node->mx < pt) return;
        query(node->left, pt, res);
        if (node->lo <= pt && pt <= node->hi) {
            res.push_back({node->lo, node->hi});
        }
        if (node->lo < pt) {
            query(node->right, pt, res);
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

    void insert(int lo, int hi) { insert(root, lo, hi); }

    void erase(int lo, int hi) { eraseNode(root, lo, hi); }

    std::vector<std::pair<int,int>> queryPoint(int pt) const {
        std::vector<std::pair<int,int>> res;
        query(root, pt, res);
        return res;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.queryPoint(5);
        assert(res.empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert(16, 4);
        t.insert(5, 9);
        t.insert(12, 18);
        t.insert(10, 14);
        t.insert(17, 21);

        auto res = t.queryPoint(14);
        // [10,14], [12,18], [16,4]->[4,16]
        bool found10_14 = false, found12_18 = false, found4_16 = false;
        for (auto& p : res) {
            int lo = std::min(p.first, p.second);
            int hi = std::max(p.first, p.second);
            if (lo == 10 && hi == 14) found10_14 = true;
            if (lo == 12 && hi == 18) found12_18 = true;
            if (lo == 4 && hi == 16) found4_16 = true;
        }
        assert(found10_14);
        assert(found12_18);
        assert(found4_16);
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);

        auto res = t.queryPoint(5);
        // [1,5] and [5,10] both touch point 5
        bool found1_5 = false, found5_10 = false;
        for (auto& p : res) {
            int lo = std::min(p.first, p.second);
            int hi = std::max(p.first, p.second);
            if (lo == 1 && hi == 5) found1_5 = true;
            if (lo == 5 && hi == 10) found5_10 = true;
        }
        assert(found1_5);
        assert(found5_10);
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(12, 20);

        t.erase(1, 10);

        auto res = t.queryPoint(7);
        // [5,15] covers 7, [1,10] removed, [12,20] does not cover 7
        bool found5_15 = false, found1_10 = false;
        for (auto& p : res) {
            int lo = std::min(p.first, p.second);
            int hi = std::max(p.first, p.second);
            if (lo == 5 && hi == 15) found5_15 = true;
            if (lo == 1 && hi == 10) found1_10 = true;
        }
        assert(found5_15);
        assert(!found1_10);
    }

    // Query no overlap
    {
        IntervalTree t;
        t.insert(1, 3);
        t.insert(7, 9);

        auto res = t.queryPoint(5);
        assert(res.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
