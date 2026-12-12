#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int low, high;
    bool operator<(const Interval& o) const { return low < o.low; }
};

struct Node {
    Interval interval;
    int maxHigh;
    Node* left;
    Node* right;
    Node(const Interval& i) : interval(i), maxHigh(i.high), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root_;
    int maxHigh(Node* n) { return n ? n->maxHigh : INT32_MIN; }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv.low <= node->interval.low) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxHigh = std::max(node->maxHigh, iv.high);
        return node;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (node->interval.low == iv.low && node->interval.high == iv.high) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto r = node->left; delete node; return r; }
            // find in-order successor (min of right subtree)
            Node* succ = node->right;
            while (succ->left) succ = succ->left;
            node->interval = succ->interval;
            node->right = erase(node->right, succ->interval);
        } else if (iv.low <= node->interval.low) {
            node->left = erase(node->left, iv);
        } else {
            node->right = erase(node->right, iv);
        }
        if (node) {
            node->maxHigh = std::max(node->interval.high,
                                     std::max(maxHigh(node->left), maxHigh(node->right)));
        }
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& out) const {
        if (!node) return;
        if (maxHigh(node) < point) return;
        if (node->interval.low <= point && point <= node->interval.high)
            out.push_back(node->interval);
        query(node->left, point, out);
        if (node->interval.low <= point)
            query(node->right, point, out);
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insert(root_, iv); }
    void erase(const Interval& iv) { root_ = erase(root_, iv); }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        query(root_, point, result);
        return result;
    }

    bool empty() const { return root_ == nullptr; }
};

int main() {
    // Test 1: empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
    }

    // Test 2: basic overlaps
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});
        assert(!t.empty());

        auto res = t.query(4);
        // [1,5] and [3,8] overlap point 4
        assert(res.size() == 2);

        auto res2 = t.query(7);
        // [3,8] and [6,10] overlap point 7
        assert(res2.size() == 2);

        auto res3 = t.query(13);
        // [12,15] overlaps point 13
        assert(res3.size() == 1);

        auto res4 = t.query(0);
        assert(res4.empty());

        auto res5 = t.query(20);
        assert(res5.empty());
    }

    // Test 3: touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({2, 6});
        t.insert({6, 10});

        // point 6 is on the boundary of both intervals (inclusive)
        auto res = t.query(6);
        assert(res.size() == 2);

        // point 2 is the start of [2,6]
        auto res2 = t.query(2);
        assert(res2.size() == 1);

        // point 10 is the end of [6,10]
        auto res3 = t.query(10);
        assert(res3.size() == 1);
    }

    // Test 4: erase
    {
        IntervalTree t;
        t.insert({1, 4});
        t.insert({3, 7});
        t.insert({8, 12});

        auto res = t.query(5);
        assert(res.size() == 1); // only [3,7]

        t.erase({3, 7});

        auto res2 = t.query(5);
        assert(res2.empty());

        auto res3 = t.query(3);
        assert(res3.size() == 1); // [1,4] still contains 3

        t.erase({1, 4});
        auto res4 = t.query(3);
        assert(res4.empty());

        // tree still works after erasing some elements
        auto res5 = t.query(10);
        assert(res5.size() == 1); // [8,12]
    }

    // Test 5: duplicate intervals
    {
        IntervalTree t;
        t.insert({2, 5});
        t.insert({2, 5});

        auto res = t.query(3);
        assert(res.size() == 2);

        t.erase({2, 5});
        auto res2 = t.query(3);
        assert(res2.size() == 1);
    }

    // Test 6: many intervals, verify correctness on subset
    {
        IntervalTree t;
        for (int i = 0; i < 20; i += 2) {
            t.insert({i, i + 3});
        }
        // point 1: [0,3] and [2,5] overlap
        auto res = t.query(1);
        assert(res.size() == 2);

        // point 10: [8,11], [10,13] overlap
        auto res2 = t.query(10);
        assert(res2.size() == 2);

        // point 21: [20,23] overlaps
        auto res3 = t.query(21);
        assert(res3.size() == 1);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
