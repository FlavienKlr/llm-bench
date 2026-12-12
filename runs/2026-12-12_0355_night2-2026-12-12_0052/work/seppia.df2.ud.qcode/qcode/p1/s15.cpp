#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int low, high;
    bool operator<(const Interval& o) const { return low < o.low; }
};

struct Node {
    Interval iv;
    int maxHigh;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxHigh(i.high), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;
    static int maxH(Node* n) { return n ? n->maxHigh : INT32_MIN; }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv.low <= node->iv.low) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxHigh = std::max({node->maxHigh, iv.high});
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv.low < node->iv.low) {
            node->left = erase(node->left, iv);
        } else if (iv.low > node->iv.low) {
            node->right = erase(node->right, iv);
        } else {
            // Found the node with matching low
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
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        }
        if (node) {
            node->maxHigh = std::max(node->iv.high,
                             std::max(maxH(node->left), maxH(node->right)));
        }
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& result) const {
        if (!node) return;
        if (node->maxHigh < point) return;
        if (node->left) query(node->left, point, result);
        if (node->iv.low <= point && point <= node->iv.high)
            result.push_back(node->iv);
        if (node->iv.low > point) return;
        if (node->right) query(node->right, point, result);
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
        assert(t.query(0).empty());
        assert(!t.empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert({5, 10});
        t.insert({3, 7});
        t.insert({8, 12});
        t.insert({15, 20});
        t.insert({1, 4});

        // Point 6 overlaps [5,10] and [3,7]
        auto r = t.query(6);
        assert(r.size() == 2);

        // Point 10 overlaps [5,10] and [8,12]
        r = t.query(10);
        assert(r.size() == 2);

        // Point 4 overlaps [3,7] and [1,4] (touching endpoint: 4 <= 4)
        r = t.query(4);
        assert(r.size() == 2);

        // Point 15 overlaps [15,20] (touching start)
        r = t.query(15);
        assert(r.size() == 1);

        // Point 25 overlaps nothing
        r = t.query(25);
        assert(r.empty());
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});

        auto r = t.query(5);
        assert(r.size() == 2); // both include endpoint 5

        r = t.query(0);
        assert(r.empty()); // 0 < 1

        r = t.query(10);
        assert(r.size() == 1); // only [5,10]
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({2, 5});
        t.insert({6, 8});
        t.insert({12, 15});

        // Query before erase
        auto r = t.query(7);
        assert(r.size() == 2); // [1,10] and [6,8]

        // Erase [6,8]
        t.erase({6, 8});
        r = t.query(7);
        assert(r.size() == 1); // only [1,10]

        // Erase [1,10]
        t.erase({1, 10});
        r = t.query(7);
        assert(r.empty());

        // Tree still has [2,5] and [12,15]
        r = t.query(3);
        assert(r.size() == 1);
        r = t.query(14);
        assert(r.size() == 1);
    }

    // Erase from various positions
    {
        IntervalTree t;
        t.insert({10, 20});
        t.insert({5, 15});
        t.insert({12, 18});

        t.erase({10, 20}); // root erase
        auto r = t.query(13);
        assert(r.size() == 2); // [5,15] and [12,18]

        t.erase({5, 15});
        r = t.query(13);
        assert(r.size() == 1); // only [12,18]

        t.erase({12, 18});
        r = t.query(13);
        assert(r.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
