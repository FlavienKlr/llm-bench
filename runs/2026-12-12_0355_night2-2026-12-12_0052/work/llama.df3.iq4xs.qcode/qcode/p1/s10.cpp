#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

struct IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node *left = nullptr, *right = nullptr;
    };

    Node *root = nullptr;

    static Node* makeNode(int lo, int hi) {
        return new Node{lo, hi, hi, nullptr, nullptr};
    }

    void insert(int lo, int hi) {
        root = insert(root, lo, hi);
    }

    void erase(int lo, int hi) {
        root = erase(root, lo, hi);
    }

    void query(int point, std::vector<std::pair<int,int>>& out) const {
        out.clear();
        queryPoint(root, point, out);
    }

private:
    static int nodeMax(Node* n) { return n ? n->maxHi : -2000000000; }

    void freeTree(Node* n) {
        if (!n) return;
        freeTree(n->left);
        freeTree(n->right);
        delete n;
    }

    Node* minNode(Node* n) {
        while (n->left) n = n->left;
        return n;
    }

    Node* insert(Node* node, int lo, int hi) {
        if (!node) return makeNode(lo, hi);
        if (lo <= node->lo) {
            node->left = insert(node->left, lo, hi);
        } else {
            node->right = insert(node->right, lo, hi);
        }
        if (hi > node->maxHi) node->maxHi = hi;
        return node;
    }

    Node* erase(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        if (node->lo == lo && node->hi == hi) {
            if (!node->left && !node->right) { delete node; return nullptr; }
            if (!node->left) { Node* r = node->right; delete node; return r; }
            if (!node->right) { Node* l = node->left; delete node; return l; }
            Node* succ = minNode(node->right);
            node->lo = succ->lo;
            node->hi = succ->hi;
            node->right = erase(node->right, succ->lo, succ->hi);
        } else if (lo <= node->lo) {
            node->left = erase(node->left, lo, hi);
        } else {
            node->right = erase(node->right, lo, hi);
        }
        if (!node) return nullptr;
        node->maxHi = std::max(node->hi, std::max(nodeMax(node->left), nodeMax(node->right)));
        return node;
    }

    void queryPoint(Node* node, int point, std::vector<std::pair<int,int>>& out) const {
        if (!node) return;
        if (point < node->lo) {
            queryPoint(node->left, point, out);
            return;
        }
        if (node->lo <= point && point <= node->hi)
            out.push_back({node->lo, node->hi});
        if (node->maxHi >= point) {
            queryPoint(node->left, point, out);
            queryPoint(node->right, point, out);
        }
    }

public:
    ~IntervalTree() { freeTree(root); }
};

int main() {
    // Test empty tree
    {
        IntervalTree t;
        std::vector<std::pair<int,int>> res;
        t.query(5, res);
        assert(res.empty());
    }

    // Test basic insert and overlap
    {
        IntervalTree t;
        t.insert(10, 20);
        t.insert(5, 30);
        t.insert(15, 25);
        t.insert(35, 40);
        t.insert(0, 5);

        std::vector<std::pair<int,int>> res;

        // Query point 10: intervals [0,5] no, [5,30] yes, [10,20] yes, [15,25] no, [35,40] no
        t.query(10, res);
        assert(res.size() == 2);

        // Query point 25: [5,30] yes, [10,20] no, [15,25] yes
        t.query(25, res);
        assert(res.size() == 2);

        // Query point 45: nothing
        t.query(45, res);
        assert(res.empty());

        // Query point 0: [0,5] yes, [5,30] yes
        t.query(0, res);
        assert(res.size() == 2);

        // Query point 5: touching endpoint [0,5] yes, [5,30] yes
        t.query(5, res);
        assert(res.size() == 2);
    }

    // Test touching endpoints
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);

        std::vector<std::pair<int,int>> res;
        // Point 5: [1,5] yes, [5,10] yes
        t.query(5, res);
        assert(res.size() == 2);

        // Point 10: [5,10] yes, [10,15] yes
        t.query(10, res);
        assert(res.size() == 2);

        // Point 15: [10,15] yes
        t.query(15, res);
        assert(res.size() == 1);
    }

    // Test erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        t.insert(25, 35);

        std::vector<std::pair<int,int>> res;

        // Before erase, point 7 should hit [1,10] and [5,15]
        t.query(7, res);
        assert(res.size() == 2);

        // Erase [1,10]
        t.erase(1, 10);

        // After erase, point 7 should only hit [5,15]
        t.query(7, res);
        assert(res.size() == 1);

        // Erase [5,15]
        t.erase(5, 15);

        // Now point 7 should hit nothing
        t.query(7, res);
        assert(res.empty());

        // Erase [20,30]
        t.erase(20, 30);

        // Point 25 should only hit [25,35]
        t.query(25, res);
        assert(res.size() == 1);
    }

    // Test single interval edge cases
    {
        IntervalTree t;
        t.insert(5, 5); // point interval
        std::vector<std::pair<int,int>> res;

        t.query(5, res);
        assert(res.size() == 1);
        t.query(4, res);
        assert(res.empty());
        t.query(6, res);
        assert(res.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
