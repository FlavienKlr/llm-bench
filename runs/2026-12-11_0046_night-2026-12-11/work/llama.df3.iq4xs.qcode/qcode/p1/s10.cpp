#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        Node* left;
        Node* right;
        Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };

    Node* root;

    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    void pullUp(Node* n) {
        if (n) n->maxHi = std::max({n->iv.hi, maxHi(n->left), maxHi(n->right)});
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxHi = std::max(node->maxHi, iv.hi);
        return node;
    }

    Node* eraseNode(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < node->iv) {
            node->left = eraseNode(node->left, iv);
        } else if (node->iv.lo == iv.lo && node->iv.hi == iv.hi) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto l = node->left; delete node; return l; }
            // find in-order successor
            Node* succ = node->right;
            while (succ->left) succ = succ->left;
            node->iv = succ->iv;
            node->right = eraseNode(node->right, succ->iv);
            if (node->right) node->maxHi = std::max(node->iv.hi, maxHi(node->right));
            return node;
        } else {
            node->right = eraseNode(node->right, iv);
        }
        pullUp(node);
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxHi < point) return;
        query(node->left, point, out);
        if (node->iv.lo <= point && point <= node->iv.hi)
            out.push_back(node->iv);
        if (node->right && node->iv.lo <= point)
            query(node->right, point, out);
    }

    void clear(Node* node) {
        if (!node) return;
        clear(node->left);
        clear(node->right);
        delete node;
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { clear(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root = insert(root, iv); }
    void erase(const Interval& iv) { root = eraseNode(root, iv); }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> out;
        query(root, point, out);
        return out;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({6, 6});

        auto r = t.query(4);
        assert(r.size() == 2);

        r = t.query(10);
        assert(r.size() == 1);

        r = t.query(6);
        assert(r.size() == 3);

        r = t.query(20);
        assert(r.empty());

        assert(!t.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 7});

        auto r = t.query(3);
        assert(r.size() == 2);

        r = t.query(5);
        assert(r.size() == 2);

        r = t.query(4);
        assert(r.size() == 1);
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({6, 6});

        t.erase({3, 8});
        auto r = t.query(4);
        assert(r.size() == 1);

        t.erase({1, 5});
        t.erase({6, 6});
        r = t.query(4);
        assert(r.empty());

        t.erase({10, 15});
        assert(t.empty());
        assert(t.query(10).empty());
    }

    std::cout << "All tests passed.\n";
}
