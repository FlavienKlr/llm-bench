#include <vector>
#include <algorithm>
#include <cassert>

struct IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node* left{nullptr};
        Node* right{nullptr};
    };

    Node* root{nullptr};

    static int maxHi(Node* n) { return n ? n->maxHi : -1; }

    Node* insert(Node* node, int lo, int hi) {
        if (!node) return new Node{lo, hi, hi, nullptr, nullptr};
        if (lo <= node->lo) {
            node->left = insert(node->left, lo, hi);
        } else {
            node->right = insert(node->right, lo, hi);
        }
        node->maxHi = std::max({node->hi, maxHi(node->left), maxHi(node->right)});
        return node;
    }

    Node* minNode(Node* node) {
        while (node->left) node = node->left;
        return node;
    }

    Node* erase(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        if (lo < node->lo) {
            node->left = erase(node->left, lo, hi);
        } else if (lo > node->lo) {
            node->right = erase(node->right, lo, hi);
        } else if (hi == node->hi) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto l = node->left; delete node; return l; }
            Node* succ = minNode(node->right);
            node->lo = succ->lo; node->hi = succ->hi;
            node->right = erase(node->right, succ->lo, succ->hi);
        } else {
            // find a node with matching lo to remove, or partial - just rebuild
            // For simplicity: collect all, remove, reinsert
            std::vector<std::pair<int,int>> all;
            collectAll(node, all);
            delete node;
            Node* newRoot = nullptr;
            for (auto& [l, h] : all) {
                if (l == lo && h == hi) continue;
                newRoot = insert(newRoot, l, h);
            }
            return newRoot;
        }
        node->maxHi = std::max({node->hi, maxHi(node->left), maxHi(node->right)});
        return node;
    }

    void collectAll(Node* n, std::vector<std::pair<int,int>>& out) {
        if (!n) return;
        out.emplace_back(n->lo, n->hi);
        collectAll(n->left, out);
        collectAll(n->right, out);
    }

    void query(Node* node, int pt, std::vector<std::pair<int,int>>& res) {
        if (!node) return;
        if (maxHi(node) < pt) return;
        query(node->left, pt, res);
        if (node->lo <= pt && node->hi >= pt)
            res.emplace_back(node->lo, node->hi);
        if (node->lo > pt) return;
        query(node->right, pt, res);
    }

    void insert(int lo, int hi) { root = insert(root, lo, hi); }
    void erase(int lo, int hi) { root = erase(root, lo, hi); }
    std::vector<std::pair<int,int>> query(int pt) {
        std::vector<std::pair<int,int>> res;
        query(root, pt, res);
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
    // Basic insert and overlap
    {
        IntervalTree t;
        t.insert(15, 20);
        t.insert(10, 30);
        t.insert(5, 10);
        // query at 10: [5,10], [10,30] overlap (touching endpoints count)
        auto res = t.query(10);
        assert(res.size() == 2);
        assert((res[0] == std::make_pair(5,10)));
        assert((res[1] == std::make_pair(10,30)));
    }
    // Query at point with no overlap
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(10, 15);
        assert(t.query(7).empty());
        assert(t.query(3).size() == 1);
        assert(t.query(12).size() == 1);
    }
    // Touching endpoints
    {
        IntervalTree t;
        t.insert(1, 10);
        assert(t.query(0).empty());
        assert(t.query(1).size() == 1);
        assert(t.query(10).size() == 1);
        assert(t.query(11).empty());
    }
    // Erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        assert(t.query(7).size() == 2);
        t.erase(5, 15);
        assert(t.query(7).size() == 1);
        assert(t.query(7)[0] == std::make_pair(1, 10));
        assert(t.query(25).size() == 1);
    }
    // Multiple overlaps
    {
        IntervalTree t;
        t.insert(1, 100);
        t.insert(50, 60);
        t.insert(55, 70);
        auto res = t.query(57);
        assert(res.size() == 3);
    }
    return 0;
}
