#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node *left, *right;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };

    Node* root = nullptr;

    static int nodeMaxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    Node* insert(Node* node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->lo) {
            node->left = insert(node->left, lo, hi);
        } else {
            node->right = insert(node->right, lo, hi);
        }
        node->maxHi = std::max({node->hi, nodeMaxHi(node->left), nodeMaxHi(node->right)});
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        if (lo == node->lo && hi == node->hi) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto r = node->left; delete node; return r; }
            Node* succ = minValueNode(node->right);
            node->lo = succ->lo; node->hi = succ->hi;
            node->right = erase(node->right, succ->lo, succ->hi);
        } else if (lo < node->lo) {
            node->left = erase(node->left, lo, hi);
        } else {
            node->right = erase(node->right, lo, hi);
        }
        node->maxHi = std::max({node->hi, nodeMaxHi(node->left), nodeMaxHi(node->right)});
        return node;
    }

    void collectOverlap(Node* node, int pt, std::vector<std::pair<int,int>>& out) const {
        if (!node) return;
        if (node->maxHi < pt) return;
        if (node->left) collectOverlap(node->left, pt, out);
        if (node->lo <= pt && node->hi >= pt) out.emplace_back(node->lo, node->hi);
        if (nodeMaxHi(node->right) >= pt) collectOverlap(node->right, pt, out);
    }

    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> res;
        collectOverlap(root, pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }

    void destroy(Node* n) { if (n) { destroy(n->left); destroy(n->right); delete n; } }
    ~IntervalTree() { destroy(root); }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.query(5).empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.root = t.insert(t.root, 1, 5);
        t.root = t.insert(t.root, 3, 8);
        t.root = t.insert(t.root, 10, 15);
        auto r = t.query(4); // overlaps [1,5] and [3,8]
        assert(r.size() == 2);
        assert((r[0] == std::make_pair(1,5) && r[1] == std::make_pair(3,8)));
        r = t.query(12);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(10,15));
        r = t.query(2);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(1,5));
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.root = t.insert(t.root, 1, 3);
        t.root = t.insert(t.root, 3, 6);
        t.root = t.insert(t.root, 6, 10);
        auto r = t.query(3); // point 3 touches both [1,3] and [3,6]
        assert(r.size() == 2);
        assert((r[0] == std::make_pair(1,3) && r[1] == std::make_pair(3,6)));
        r = t.query(6); // point 6 touches [3,6] and [6,10]
        assert(r.size() == 2);
        assert((r[0] == std::make_pair(3,6) && r[1] == std::make_pair(6,10)));
        r = t.query(0); // outside all
        assert(r.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.root = t.insert(t.root, 1, 5);
        t.root = t.insert(t.root, 3, 8);
        t.root = t.insert(t.root, 10, 15);
        t.root = t.erase(t.root, 3, 8);
        auto r = t.query(4); // only [1,5] overlaps now
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(1,5));
        r = t.query(7);
        assert(r.empty());
        t.root = t.erase(t.root, 1, 5);
        r = t.query(3);
        assert(r.empty());
        r = t.query(12);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(10,15));
    }

    std::cout << "All tests passed.\n";
    return 0;
}
