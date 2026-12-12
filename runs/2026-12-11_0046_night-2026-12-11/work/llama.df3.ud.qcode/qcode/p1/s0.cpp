#include <cassert>
#include <iostream>
#include <vector>
#include <algorithm>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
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

    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    void pull(Node* n) {
        n->maxHi = std::max({n->iv.hi, maxHi(n->left), maxHi(n->right)});
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        pull(node);
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    bool eraseNode(Node*& node, const Interval& iv) {
        if (!node) return false;
        if (iv < node->iv) {
            if (eraseNode(node->left, iv)) { pull(node); return true; }
            return false;
        }
        if (node->iv == iv) {
            if (!node->left && !node->right) { delete node; node = nullptr; return true; }
            if (!node->left) {
                Node* tmp = node->right; delete node; node = tmp; return true;
            }
            if (!node->right) {
                Node* tmp = node->left; delete node; node = tmp; return true;
            }
            Node* succ = minValueNode(node->right);
            node->iv = succ->iv;
            eraseNode(node->right, succ->iv);
            pull(node);
            return true;
        }
        if (eraseNode(node->right, iv)) { pull(node); return true; }
        return false;
    }

    void query(Node* node, int point, std::vector<Interval>& out) {
        if (!node) return;
        if (maxHi(node) < point) return;
        query(node->left, point, out);
        if (node->iv.lo <= point && point <= node->iv.hi)
            out.push_back(node->iv);
        if (node->iv.lo > point) return;
        query(node->right, point, out);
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

    void insert(const Interval& iv) { root = insert(root, iv); }
    bool erase(const Interval& iv) { return eraseNode(root, iv); }

    std::vector<Interval> query(int point) {
        std::vector<Interval> result;
        query(root, point, result);
        std::sort(result.begin(), result.end());
        return result;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree tree;
    assert(tree.empty());
    assert(tree.query(5).empty());
    assert(!tree.erase({1, 10}));

    // Basic insert and query
    tree.insert({1, 5});
    tree.insert({3, 8});
    tree.insert({10, 15});
    tree.insert({6, 9});

    auto res = tree.query(4);
    assert(res.size() == 2);
    assert(res[0] == Interval({1, 5}));
    assert(res[1] == Interval({3, 8}));

    res = tree.query(10);
    assert(res.size() == 2);
    assert(res[0] == Interval({3, 8}) || res[0] == Interval({10, 15}));

    // Touching endpoints: interval [5,7] touches point 5 and 7
    tree.insert({5, 7});
    res = tree.query(5);
    bool found15 = false, found57 = false;
    for (auto& iv : res) {
        if (iv == Interval({1, 5})) found15 = true;
        if (iv == Interval({5, 7})) found57 = true;
    }
    assert(found15);
    assert(found57);

    // Point not covered by any interval
    res = tree.query(100);
    assert(res.empty());

    // Erase
    assert(tree.erase({3, 8}));
    assert(!tree.erase({3, 8})); // already erased
    res = tree.query(4);
    for (auto& iv : res) assert(iv != Interval({3, 8}));

    // Erase leaf
    assert(tree.erase({6, 9}));
    res = tree.query(7);
    for (auto& iv : res) assert(iv != Interval({6, 9}));

    // After erasing most, query still works
    tree.erase({1, 5});
    tree.erase({10, 15});
    tree.erase({5, 7});
    assert(tree.empty());
    assert(tree.query(3).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
