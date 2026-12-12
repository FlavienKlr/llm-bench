#include <cassert>
#include <algorithm>
#include <vector>
#include <iostream>

struct Interval {
    int lo, hi;
};

struct Node {
    int maxEnd;
    Interval iv;
    Node *left, *right;
    Node(const Interval &i) : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node *root;

    int maxEnd(const Node *n) { return n ? n->maxEnd : -2147483648; }

    Node *insert(Node *node, const Interval &iv) {
        if (!node) return new Node(iv);
        if (iv.lo <= node->iv.lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxEnd = std::max({node->maxEnd, iv.hi, maxEnd(node->left), maxEnd(node->right)});
        return node;
    }

    Node *minNode(Node *node) {
        while (node->left) node = node->left;
        return node;
    }

    Node *erase(Node *node, const Interval &iv) {
        if (!node) return nullptr;
        if (node->iv.lo == iv.lo && node->iv.hi == iv.hi) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto l = node->left; delete node; return l; }
            Node *succ = minNode(node->right);
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        } else if (iv.lo <= node->iv.lo) {
            node->left = erase(node->left, iv);
        } else {
            node->right = erase(node->right, iv);
        }
        if (!node) return nullptr;
        node->maxEnd = std::max({node->iv.hi, maxEnd(node->left), maxEnd(node->right)});
        return node;
    }

    void query(Node *node, int pt, std::vector<Interval> &res) const {
        if (!node) return;
        if (node->maxEnd < pt) return;
        query(node->left, pt, res);
        if (node->iv.lo <= pt && pt <= node->iv.hi) res.push_back(node->iv);
        if (node->iv.lo <= pt) query(node->right, pt, res);
    }

    void destroy(Node *node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void insert(const Interval &iv) { root = insert(root, iv); }

    void erase(const Interval &iv) { root = erase(root, iv); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        query(root, pt, res);
        return res;
    }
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
        t.insert({1, 5});
        t.insert({2, 8});
        t.insert({6, 10});
        t.insert({12, 15});

        auto r = t.query(3);
        assert(r.size() == 2); // [1,5] and [2,8]

        r = t.query(7);
        assert(r.size() == 2); // [2,8] and [6,10]

        r = t.query(11);
        assert(r.empty()); // no overlap at 11
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 7});

        auto r = t.query(3);
        assert(r.size() == 2); // [1,3] and [3,5] share point 3

        r = t.query(5);
        assert(r.size() == 2); // [3,5] and [5,7] share point 5

        r = t.query(7);
        assert(r.size() == 1); // only [5,7]
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({5, 15});
        t.insert({12, 20});

        assert(t.query(13).size() == 2); // [5,15] and [12,20]

        t.erase({5, 15});
        auto r = t.query(13);
        assert(r.size() == 1);
        assert(r[0].lo == 12 && r[0].hi == 20);

        t.erase({12, 20});
        r = t.query(13);
        assert(r.empty());

        r = t.query(5);
        assert(r.size() == 1);
        assert(r[0].lo == 1 && r[0].hi == 10);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
