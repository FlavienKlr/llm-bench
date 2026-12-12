#include <cassert>
#include <vector>
#include <algorithm>

// Interval tree node
struct Node {
    int low, high;   // interval [low, high]
    int maxHigh;     // max high in this subtree
    Node* left;
    Node* right;
    Node(int l, int h) : low(l), high(h), maxHigh(h), left(nullptr), right(nullptr) {}
};

class IntervalTree {
public:
    IntervalTree() : root(nullptr) {}

    void insert(int low, int high) {
        root = insert(root, low, high);
    }

    bool erase(int low, int high) {
        bool removed = false;
        root = erase(root, low, high, removed);
        return removed;
    }

    // Returns all intervals overlapping point p (i.e., low <= p <= high)
    std::vector<std::pair<int,int>> query(int p) const {
        std::vector<std::pair<int,int>> result;
        query(root, p, result);
        return result;
    }

    bool empty() const { return root == nullptr; }

private:
    Node* root;

    static int maxHigh(Node* n) { return n ? n->maxHigh : INT32_MIN; }

    Node* insert(Node* node, int low, int high) {
        if (!node) return new Node(low, high);
        if (low <= node->low) {
            node->left = insert(node->left, low, high);
        } else {
            node->right = insert(node->right, low, high);
        }
        if (high > node->maxHigh) node->maxHigh = high;
        return node;
    }

    Node* erase(Node* node, int low, int high, bool& removed) {
        if (!node) return nullptr;
        if (node->low == low && node->high == high) {
            removed = true;
            // Two children case
            if (node->left && node->right) {
                Node* succ = node->right;
                while (succ->left) succ = succ->left;
                node->low = succ->low;
                node->high = succ->high;
                bool dummy;
                node->right = erase(node->right, succ->low, succ->high, dummy);
                node->maxHigh = recalcMax(node);
            } else {
                Node* child = node->left ? node->left : node->right;
                delete node;
                return child;
            }
        } else if (low <= node->low) {
            node->left = erase(node->left, low, high, removed);
            node->maxHigh = recalcMax(node);
        } else {
            node->right = erase(node->right, low, high, removed);
            node->maxHigh = recalcMax(node);
        }
        return node;
    }

    static int recalcMax(Node* node) {
        if (!node) return INT32_MIN;
        int m = node->high;
        if (node->left) m = std::max(m, node->left->maxHigh);
        if (node->right) m = std::max(m, node->right->maxHigh);
        return m;
    }

    void query(Node* node, int p, std::vector<std::pair<int,int>>& result) const {
        if (!node) return;
        if (node->maxHigh < p) return;
        if (node->left) query(node->left, p, result);
        if (node->low <= p && p <= node->high) {
            result.emplace_back(node->low, node->high);
        }
        // Only go right if right subtree could contain overlapping intervals
        if (!node->right || node->right->low > p) return;
        query(node->right, p, result);
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    ~IntervalTree() { destroy(root); }
    // Prevent copying
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
};

int main() {
    // Test: empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Test: basic insert and query
    {
        IntervalTree t;
        t.insert(15, 20);
        t.insert(10, 30);
        t.insert(5, 12);
        t.insert(25, 35);

        // Point 11 overlaps [5,12], [10,30]
        auto r = t.query(11);
        assert(r.size() == 2);

        // Point 15 overlaps [15,20], [10,30]
        r = t.query(15);
        assert(r.size() == 2);

        // Point 25 overlaps [10,30], [25,35]
        r = t.query(25);
        assert(r.size() == 2);

        // Point 5 overlaps [5,12]
        r = t.query(5);
        assert(r.size() == 1);

        // Point 35 overlaps [25,35]
        r = t.query(35);
        assert(r.size() == 1);

        // Point 3 overlaps nothing
        r = t.query(3);
        assert(r.empty());
    }

    // Test: touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);

        auto r = t.query(5);
        assert(r.size() == 2); // [1,5] and [5,10] touch at 5

        r = t.query(10);
        assert(r.size() == 2); // [5,10] and [10,15]
    }

    // Test: erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(12, 20);

        assert(t.query(7).size() == 2); // [1,10], [5,15]
        bool ok = t.erase(1, 10);
        assert(ok);
        assert(t.query(7).size() == 1); // only [5,15]

        // Erase non-existent interval
        ok = t.erase(100, 200);
        assert(!ok);

        // Erase all remaining
        t.erase(5, 15);
        t.erase(12, 20);
        assert(t.empty());
        assert(t.query(7).empty());
    }

    return 0;
}
