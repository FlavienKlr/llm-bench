#include <vector>
#include <algorithm>
#include <optional>
#include <cassert>
#include <iostream>

struct Interval {
    int low, high;
    bool operator<(const Interval& o) const {
        if (low != o.low) return low < o.low;
        return high < o.high;
    }
    bool operator==(const Interval& o) const { return low == o.low && high == o.high; }
};

class IntervalTree {
    struct Node {
        Interval interval;
        int maxHigh;
        Node* left;
        Node* right;
        Node(const Interval& iv) : interval(iv), maxHigh(iv.high), left(nullptr), right(nullptr) {}
    };

    static int maxHigh(const Node* n) { return n ? n->maxHigh : INT32_MIN; }
    static void update(Node* n) {
        if (n) n->maxHigh = std::max(n->interval.high, std::max(maxHigh(n->left), maxHigh(n->right)));
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->interval) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxHigh = std::max(node->maxHigh, iv.high);
        return node;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (node->interval == iv) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto r = node->left; delete node; return r; }
            // find in-order successor
            Node* succ = node->right;
            while (succ->left) succ = succ->left;
            node->interval = succ->interval;
            node->right = erase(node->right, succ->interval);
            update(node);
            return node;
        } else if (iv < node->interval) {
            node->left = erase(node->left, iv);
        } else {
            node->right = erase(node->right, iv);
        }
        update(node);
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& result) const {
        if (!node) return;
        if (node->maxHigh < point) return;
        query(node->left, point, result);
        if (node->interval.low <= point && point <= node->interval.high) {
            result.push_back(node->interval);
        }
        // prune right subtree only if its minimum possible low > point
        // but since BST is ordered by low, we can't easily prune without min; 
        // just recurse
        query(node->right, point, result);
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
        query(root, point, result);
        return result;
    }
    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto r = t.query(5);
        assert(r.empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});

        // point 4 overlaps [1,5] and [3,8]
        auto r = t.query(4);
        assert(r.size() == 2);

        // point 7 overlaps [3,8] and [6,10]
        r = t.query(7);
        assert(r.size() == 2);

        // point 12 overlaps [12,15]
        r = t.query(12);
        assert(r.size() == 1);

        // point 0 overlaps nothing
        r = t.query(0);
        assert(r.empty());

        // point 20 overlaps nothing
        r = t.query(20);
        assert(r.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});

        // point 3 is on both endpoints
        auto r = t.query(3);
        assert(r.size() == 2);

        r = t.query(2);
        assert(r.size() == 1);
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});

        t.erase({3, 8});
        auto r = t.query(4);
        // [1,5] still overlaps, [3,8] erased
        assert(r.size() == 1);

        t.erase({1, 5});
        r = t.query(4);
        assert(r.empty());

        t.erase({6, 10});
        assert(t.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
