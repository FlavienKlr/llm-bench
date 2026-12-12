#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    Interval iv;
    int max_hi;
    Node *left = nullptr, *right = nullptr;
    Node(const Interval &i) : iv(i), max_hi(i.hi) {}
};

class IntervalTree {
    Node *root = nullptr;
    static int maxHi(Node *n) { return n ? n->max_hi : -2147483647; }

    Node *insert(Node *node, const Interval &iv) {
        if (!node) return new Node(iv);
        if (iv.lo <= node->iv.lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->max_hi = std::max(node->max_hi, iv.hi);
        return node;
    }

    Node *minNode(Node *node) {
        while (node && node->left) node = node->left;
        return node;
    }

    Node *erase(Node *node, const Interval &iv) {
        if (!node) return nullptr;
        if (iv.lo < node->iv.lo) {
            node->left = erase(node->left, iv);
        } else if (iv.lo > node->iv.lo) {
            node->right = erase(node->right, iv);
        } else if (iv.hi != node->iv.hi) {
            node->right = erase(node->right, iv);
        } else {
            if (!node->left) {
                auto *r = node->right;
                delete node;
                return r;
            }
            auto *succ = minNode(node->right);
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        }
        if (!node) return nullptr;
        node->max_hi = maxHi(node);
        if (node->left)  node->max_hi = std::max(node->max_hi, node->left->max_hi);
        if (node->right) node->max_hi = std::max(node->max_hi, node->right->max_hi);
        return node;
    }

    void query(Node *node, int point, std::vector<Interval> &out) const {
        if (!node) return;
        if (node->max_hi < point) return;
        query(node->left, point, out);
        if (node->iv.lo <= point && point <= node->iv.hi)
            out.push_back(node->iv);
        if (!node->right || node->right->iv.lo > point) return;
        query(node->right, point, out);
    }

    void destroy(Node *node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    ~IntervalTree() { destroy(root); }

    void insert(const Interval &iv) { root = insert(root, iv); }

    void erase(const Interval &iv) { root = erase(root, iv); }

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
        assert(t.query(5).empty());
    }

    // Basic overlapping queries
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 7});
        t.insert({8, 10});
        t.insert({12, 15});
        assert(!t.empty());

        auto r = t.query(4);
        assert(r.size() == 2); // [1,5] and [3,7]

        r = t.query(9);
        assert(r.size() == 1); // [8,10]

        r = t.query(20);
        assert(r.empty());

        r = t.query(0);
        assert(r.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({2, 4});
        t.insert({4, 6});
        t.insert({6, 8});

        auto r = t.query(4);
        assert(r.size() == 2); // [2,4] and [4,6] touch at 4

        r = t.query(6);
        assert(r.size() == 2); // [4,6] and [6,8] touch at 6

        r = t.query(2);
        assert(r.size() == 1); // only [2,4]

        r = t.query(8);
        assert(r.size() == 1); // only [6,8]
    }

    // Erase functionality
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 7});
        t.insert({8, 10});
        t.insert({12, 15});

        auto r = t.query(4);
        assert(r.size() == 2);

        t.erase({3, 7});

        r = t.query(4);
        assert(r.size() == 1); // only [1,5] remains

        t.erase({1, 5});
        r = t.query(4);
        assert(r.empty());

        t.erase({12, 15});
        r = t.query(13);
        assert(r.empty());
    }

    // Duplicate intervals
    {
        IntervalTree t;
        t.insert({2, 3});
        t.insert({2, 3});

        auto r = t.query(3);
        assert(r.size() == 2);

        t.erase({2, 3});
        r = t.query(3);
        assert(r.size() == 1);

        t.erase({2, 3});
        r = t.query(3);
        assert(r.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
