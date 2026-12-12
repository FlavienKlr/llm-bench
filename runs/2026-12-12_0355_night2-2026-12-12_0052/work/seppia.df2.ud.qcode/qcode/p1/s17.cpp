#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node* left = nullptr;
        Node* right = nullptr;
        explicit Node(const Interval& iv) : lo(iv.lo), hi(iv.hi), maxHi(iv.hi) {}
    };

    void updateMax(Node* n) {
        maxHi = n->hi;
        if (n->left) maxHi = std::max(maxHi, n->left->maxHi);
        if (n->right) maxHi = std::max(maxHi, n->right->maxHi);
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < *node) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        updateMax(node);
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < *node) {
            node->left = erase(node->left, iv);
        } else if (iv.lo < node->lo) {
            // iv.lo < node->lo, go right
            node->right = erase(node->right, iv);
        } else if (iv.lo > node->lo) {
            node->right = erase(node->right, iv);
        } else {
            // iv.lo == node->lo; check if this is the match (same hi)
            if (iv.hi == node->hi) {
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
                node->right = erase(node->right, Interval{succ->lo, succ->hi});
            } else {
                node->right = erase(node->right, iv);
            }
        }
        updateMax(node);
        return node;
    }

    void queryHelper(Node* node, int point, std::vector<Interval>& out) const {
        if (!node) return;
        if (point < node->lo) return; // all intervals in this subtree start after point
        if (node->maxHi < point) return; // no interval in this subtree reaches point
        // Check left subtree
        queryHelper(node->left, point, out);
        // Check current node: interval overlaps point if lo <= point <= hi
        if (node->lo <= point && point <= node->hi) {
            out.push_back({node->lo, node->hi});
        }
        // Check right subtree (only if right subtree could contain intervals with lo <= point)
        if (node->right) {
            queryHelper(node->right, point, out);
        }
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

    void insert(const Interval& iv) { root = insert(root, iv); }

    void erase(const Interval& iv) { root = erase(root, iv); }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        queryHelper(root, point, result);
        return result;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Test empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 7});
        t.insert({8, 10});
        t.insert({10, 15});
        assert(!t.empty());

        // Point 4 overlaps [1,5] and [3,7]
        auto r = t.query(4);
        assert(r.size() == 2);

        // Point 6 overlaps only [3,7]
        r = t.query(6);
        assert(r.size() == 1);
        assert(r[0] == Interval{3, 7});

        // Point 9 overlaps only [8,10]
        r = t.query(9);
        assert(r.size() == 1);
        assert(r[0] == Interval{8, 10});

        // Point 11 overlaps [8,10] no... wait 11 > 10, and [10,15] yes
        r = t.query(11);
        assert(r.size() == 1);
        assert(r[0] == Interval{10, 15});

        // Point 0 overlaps nothing
        r = t.query(0);
        assert(r.empty());
    }

    // Touching endpoints (inclusive intervals)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 8});

        // Point 3 overlaps both [1,3] and [3,5] (inclusive endpoints)
        auto r = t.query(3);
        assert(r.size() == 2);

        // Point 5 overlaps [3,5] and [5,8]
        r = t.query(5);
        assert(r.size() == 2);

        // Point 2 overlaps only [1,3]
        r = t.query(2);
        assert(r.size() == 1);
        assert(r[0] == Interval{1, 3});

        // Point 4 overlaps only [3,5]
        r = t.query(4);
        assert(r.size() == 1);
        assert(r[0] == Interval{3, 5});
    }

    // Erase tests
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 7});
        t.insert({8, 10});
        t.insert({10, 15});

        // Erase [3,7]
        t.erase({3, 7});

        // Point 4 now overlaps only [1,5]
        auto r = t.query(4);
        assert(r.size() == 1);
        assert(r[0] == Interval{1, 5});

        // Erase [8,10]
        t.erase({8, 10});

        // Point 9 now overlaps nothing
        r = t.query(9);
        assert(r.empty());

        // Point 10 overlaps [10,15]
        r = t.query(10);
        assert(r.size() == 1);
        assert(r[0] == Interval{10, 15});

        // Erase all remaining
        t.erase({1, 5});
        t.erase({10, 15});
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Overlapping intervals sharing endpoints
    {
        IntervalTree t;
        t.insert({0, 10});
        t.insert({5, 15});
        t.insert({10, 20});

        // Point 0 -> [0,10]
        auto r = t.query(0);
        assert(r.size() == 1);
        assert(r[0] == Interval{0, 10});

        // Point 10 -> [0,10] and [10,20]
        r = t.query(10);
        assert(r.size() == 2);

        // Point 12 -> [5,15] and [10,20]
        r = t.query(12);
        assert(r.size() == 2);

        // Point 20 -> [10,20]
        r = t.query(20);
        assert(r.size() == 1);
        assert(r[0] == Interval{10, 20});

        // Point 21 -> nothing
        r = t.query(21);
        assert(r.empty());
    }

    // Erase non-existent interval (should not crash)
    {
        IntervalTree t;
        t.insert({1, 5});
        t.erase({2, 3}); // not present, no effect on query
        auto r = t.query(3);
        assert(r.size() == 1);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
