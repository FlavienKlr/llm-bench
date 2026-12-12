#include <cassert>
#include <iostream>
#include <vector>
#include <algorithm>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
};

struct Node {
    Interval iv;
    int maxHi;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;
    static int maxHi(const Node* n) { return n ? n->maxHi : -2147483647; }
    static void updateMax(Node* n) {
        if (!n) return;
        n->maxHi = n->iv.hi;
        if (n->left) n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }
    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv.lo <= node->iv.lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        updateMax(node);
        return node;
    }
    Node* minNode(Node* node) {
        while (node->left) node = node->left;
        return node;
    }
    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < node->iv) {
            node->left = erase(node->left, iv);
        } else if (node->iv < iv) {
            node->right = erase(node->right, iv);
        } else {
            if (!node->left) {
                auto* r = node->right;
                delete node;
                return r;
            }
            if (!node->right) {
                auto* l = node->left;
                delete node;
                return l;
            }
            Node* succ = minNode(node->right);
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        }
        updateMax(node);
        return node;
    }
    void query(Node* node, int pt, std::vector<Interval>& res) const {
        if (!node) return;
        if (node->maxHi < pt) return;
        if (node->left) query(node->left, pt, res);
        if (node->iv.lo <= pt && pt <= node->iv.hi) res.push_back(node->iv);
        if (node->iv.lo > pt) return;
        if (node->right) query(node->right, pt, res);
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

    void insert(const Interval& iv) { root = insert(root, iv); }
    void erase(const Interval& iv) { root = erase(root, iv); }
    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        query(root, pt, res);
        return res;
    }
    bool empty() const { return root == nullptr; }
    size_t size() const {
        size_t cnt = 0;
        // helper lambda
        struct Counter { 
            static size_t count(Node* n) {
                if (!n) return 0;
                return 1 + count(n->left) + count(n->right);
            }
        };
        return Counter::count(root);
    }
};

int main() {
    // Test empty tree
    IntervalTree tree;
    assert(tree.empty());
    assert(tree.query(0).empty());

    // Insert intervals and test overlap query
    tree.insert({1, 5});
    tree.insert({3, 8});
    tree.insert({10, 15});
    tree.insert({6, 9});

    assert(!tree.empty());

    // Point 4 overlaps [1,5] and [3,8]
    {
        auto res = tree.query(4);
        bool has15 = false, has38 = false;
        for (auto& iv : res) {
            if (iv.lo == 1 && iv.hi == 5) has15 = true;
            if (iv.lo == 3 && iv.hi == 8) has38 = true;
        }
        assert(has15 && has38);
    }

    // Point 10 overlaps [10,15] only
    {
        auto res = tree.query(10);
        assert(res.size() == 1);
        assert(res[0].lo == 10 && res[0].hi == 15);
    }

    // Point 0 overlaps nothing
    {
        auto res = tree.query(0);
        assert(res.empty());
    }

    // Touching endpoint: point 5 is endpoint of [1,5]
    {
        auto res = tree.query(5);
        bool has15 = false, has38 = false;
        for (auto& iv : res) {
            if (iv.lo == 1 && iv.hi == 5) has15 = true;
            if (iv.lo == 3 && iv.hi == 8) has38 = true;
        }
        assert(has15 && has38);
    }

    // Touching endpoint: point 9 is endpoint of [6,9]
    {
        auto res = tree.query(9);
        bool has38 = false, has69 = false;
        for (auto& iv : res) {
            if (iv.lo == 3 && iv.hi == 8) has38 = true;
            if (iv.lo == 6 && iv.hi == 9) has69 = true;
        }
        assert(has38 && has69);
    }

    // Erase test
    tree.erase({3, 8});
    {
        auto res = tree.query(4);
        bool has15 = false, has38 = false;
        for (auto& iv : res) {
            if (iv.lo == 1 && iv.hi == 5) has15 = true;
            if (iv.lo == 3 && iv.hi == 8) has38 = true;
        }
        assert(has15);
        assert(!has38);
    }

    // Erase all, verify empty
    tree.erase({1, 5});
    tree.erase({6, 9});
    tree.erase({10, 15});
    assert(tree.empty());
    assert(tree.query(5).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
