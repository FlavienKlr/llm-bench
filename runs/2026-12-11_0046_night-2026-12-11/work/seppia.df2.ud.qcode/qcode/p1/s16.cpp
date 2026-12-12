#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

class IntervalTree {
    struct Node {
        int lo, hi;
        int maxHi;
        Node* left;
        Node* right;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };

    static int maxHiOf(Node* n) { return n ? n->maxHi : -2000000000; }

    Node* insert(Node* node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->lo) node->left = insert(node->left, lo, hi);
        else node->right = insert(node->right, lo, hi);
        if (hi > node->maxHi) node->maxHi = hi;
        return node;
    }

    Node* minValueNode(Node* node) {
        while (node && node->left) node = node->left;
        return node;
    }

    Node* eraseNode(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        if (lo < node->lo) {
            node->left = eraseNode(node->left, lo, hi);
        } else if (lo > node->lo) {
            node->right = eraseNode(node->right, lo, hi);
        } else if (hi != node->hi) {
            node->right = eraseNode(node->right, lo, hi);
        } else {
            if (!node->left) { Node* r = node->right; delete node; return r; }
            if (!node->right) { Node* l = node->left; delete node; return l; }
            Node* succ = minValueNode(node->right);
            node->lo = succ->lo; node->hi = succ->hi;
            node->right = eraseNode(node->right, succ->lo, succ->hi);
        }
        if (node->left) node->maxHi = std::max(node->lo, node->left->maxHi);
        else node->maxHi = node->lo;
        if (node->right) node->maxHi = std::max(node->maxHi, node->right->maxHi);
        return node;
    }

    void query(Node* node, int point, std::vector<std::pair<int,int>>& out) const {
        if (!node) return;
        if (point < node->lo) return;
        if (node->maxHi < point) return;
        query(node->left, point, out);
        if (node->lo <= point && point <= node->hi)
            out.push_back({node->lo, node->hi});
        query(node->right, point, out);
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    Node* root;
public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }
    void insert(int lo, int hi) { root = insert(root, lo, hi); }
    void erase(int lo, int hi)  { root = eraseNode(root, lo, hi); }
    std::vector<std::pair<int,int>> query(int point) const {
        std::vector<std::pair<int,int>> res;
        query(root, point, res);
        std::sort(res.begin(), res.end());
        return res;
    }
    bool empty() const { return root == nullptr; }
};

int main() {
    // 1. Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto r = t.query(0);
        assert(r.empty());
    }

    // 2. Basic overlap: insert [1,5],[3,8],[10,12]; query point 4
    {
        IntervalTree t;
        t.insert(1, 5); t.insert(3, 8); t.insert(10, 12);
        auto r = t.query(4);
        assert(r.size() == 2);
        assert((r[0] == std::make_pair(1,5)));
        assert((r[1] == std::make_pair(3,8)));
    }

    // 3. Touching endpoints: [1,3] and [3,6] share endpoint 3
    {
        IntervalTree t;
        t.insert(1, 3); t.insert(3, 6);
        auto r = t.query(3);
        assert(r.size() == 2);
        assert((r[0] == std::make_pair(1,3)));
        assert((r[1] == std::make_pair(3,6)));
    }

    // 4. No overlap
    {
        IntervalTree t;
        t.insert(1, 5); t.insert(7, 10);
        auto r = t.query(6);
        assert(r.empty());
    }

    // 5. Erase removes correct interval
    {
        IntervalTree t;
        t.insert(1, 5); t.insert(3, 8); t.insert(10, 12);
        t.erase(3, 8);
        auto r = t.query(4);
        assert(r.size() == 1);
        assert((r[0] == std::make_pair(1,5)));
        // erased interval not found at its point
        r = t.query(7);
        assert(r.empty());
    }

    // 6. Erase all then query empty
    {
        IntervalTree t;
        t.insert(2, 4); t.insert(5, 7);
        t.erase(2, 4); t.erase(5, 7);
        auto r = t.query(3);
        assert(r.empty());
        assert(t.empty());
    }

    // 7. Multiple intervals overlapping same point
    {
        IntervalTree t;
        t.insert(0, 10); t.insert(1, 9); t.insert(2, 8); t.insert(3, 7);
        auto r = t.query(5);
        assert(r.size() == 4);
    }

    // 8. Point outside all intervals
    {
        IntervalTree t;
        t.insert(10, 20); t.insert(15, 25);
        auto r = t.query(5);
        assert(r.empty());
        r = t.query(100);
        assert(r.empty());
    }

    // 9. Single-point intervals
    {
        IntervalTree t;
        t.insert(5, 5); t.insert(5, 5);
        auto r = t.query(5);
        assert(r.size() == 2);
    }

    // 10. Erase non-existent interval (no crash)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.erase(99, 100);
        auto r = t.query(3);
        assert(r.size() == 1);
    }

    std::cout << "All tests passed." << std::endl;
    return 0;
}
