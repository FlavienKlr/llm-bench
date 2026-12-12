#include <cassert>
#include <algorithm>
#include <vector>
#include <iostream>

struct Interval {
    int low, high;
    Interval(int l = 0, int h = 0) : low(l), high(h) {}
    bool valid() const { return low <= high; }
    bool contains(int pt) const { return low <= pt && pt <= high; }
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

    static int maxHigh(Node* n) { return n ? n->maxHigh : INT32_MIN; }

    static void updateMax(Node* n) {
        if (!n) return;
        n->maxHigh = n->iv.high;
        if (n->left) n->maxHigh = std::max(n->maxHigh, n->left->maxHigh);
        if (n->right) n->maxHigh = std::max(n->maxHigh, n->right->maxHigh);
    }

    // Build from a vector by repeatedly picking the median as root
    static Node* build(std::vector<Interval>& ivs, int lo, int hi) {
        if (lo > hi) return nullptr;
        int mid = lo + (hi - lo) / 2;
        // nth_element so ivs[mid] is the median by low endpoint
        std::nth_element(ivs.begin() + lo, ivs.begin() + mid, ivs.begin() + hi + 1,
                         [](const Interval& a, const Interval& b) { return a.low < b.low; });
        Node* node = new Node(ivs[mid]);
        node->left  = build(ivs, lo, mid - 1);
        node->right = build(ivs, mid + 1, hi);
        // Compute maxHigh bottom-up
        node->maxHigh = node->iv.high;
        if (node->left)  node->maxHigh = std::max(node->maxHigh, node->left->maxHigh);
        if (node->right) node->maxHigh = std::max(node->maxHigh, node->right->maxHigh);
        return node;
    }

    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }

    // Insert with BST property: intervals with lower low go left, else right
    Node* insertNode(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv.low <= node->iv.low)
            node->left = insertNode(node->left, iv);
        else
            node->right = insertNode(node->right, iv);
        updateMax(node);
        return node;
    }

    // Erase one matching interval (by exact match); returns true if found
    bool eraseNode(Node*& node, const Interval& iv) {
        if (!node) return false;
        if (node->iv.low == iv.low && node->iv.high == iv.high) {
            // Found the node to erase
            if (!node->left) {
                Node* tmp = node->right;
                delete node;
                node = tmp;
            } else {
                // Find in-order predecessor (rightmost in left subtree)
                Node* par = node->left;
                while (par->right) par = par->right;
                node->iv = par->iv;  // replace with predecessor's interval
                eraseNode(node->left, par->iv);
            }
            if (node) updateMax(node);
            return true;
        }
        if (iv.low <= node->iv.low)
            return eraseNode(node->left, iv);
        else
            return eraseNode(node->right, iv);
    }

    void queryNode(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (maxHigh(node) < pt) return;  // prune
        queryNode(node->left, pt, out);
        if (node->iv.contains(pt))
            out.push_back(node->iv);
        // Only go right if the right subtree could have overlaps
        // (right subtree has lows >= node->iv.low, so check if they could reach pt)
        if (node->right && node->right->iv.low <= pt)
            queryNode(node->right, pt, out);
        else if (!node->right) {
            // nothing
        } else {
            // right subtree's minimum low > pt, but a descendant might still have
            // high >= pt — however all its lows > pt, so no interval contains pt
            // Actually we need a more careful check: even if right->iv.low > pt,
            // intervals deeper could have low <= pt? No — BST guarantees all in
            // right subtree have low >= node->iv.low but could be > pt.
            // Safe to skip if right subtree's minimum low > pt.
        }
    }

public:
    IntervalTree() : root(nullptr) {}

    explicit IntervalTree(std::vector<Interval> ivs) {
        if (ivs.empty()) { root = nullptr; return; }
        root = build(ivs, 0, (int)ivs.size() - 1);
    }

    ~IntervalTree() { clear(root); }

    // Copy/move suppressed for simplicity
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) {
        assert(iv.valid());
        root = insertNode(root, iv);
    }

    bool erase(const Interval& iv) {
        return eraseNode(root, iv);
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        queryNode(root, pt, out);
        return out;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // --- 1. Empty tree ---
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
    }

    // --- 2. Basic overlaps ---
    {
        IntervalTree t({{1, 5}, {3, 7}, {8, 10}, {12, 15}});
        // Query point 4: [1,5] and [3,7] overlap
        auto res = t.query(4);
        assert(res.size() == 2);

        // Query point 9: only [8,10]
        res = t.query(9);
        assert(res.size() == 1);
        assert(res[0].low == 8 && res[0].high == 10);

        // Query point 20: nothing
        res = t.query(20);
        assert(res.empty());
    }

    // --- 3. Touching endpoints (inclusive) ---
    {
        IntervalTree t({{1, 3}, {3, 6}, {6, 9}});
        // Point 3: [1,3] and [3,6] both contain 3
        auto res = t.query(3);
        assert(res.size() == 2);

        // Point 6: [3,6] and [6,9] both contain 6
        res = t.query(6);
        assert(res.size() == 2);

        // Point 0: nothing
        res = t.query(0);
        assert(res.empty());
    }

    // --- 4. Single-interval tree ---
    {
        IntervalTree t;
        t.insert({5, 10});
        auto res = t.query(7);
        assert(res.size() == 1);
        res = t.query(11);
        assert(res.empty());
    }

    // --- 5. Erase operations ---
    {
        IntervalTree t({{1, 5}, {3, 7}, {8, 10}, {12, 15}});

        // Erase [3,7]
        assert(t.erase({3, 7}));

        // Now query 4 should return only [1,5]
        auto res = t.query(4);
        assert(res.size() == 1);
        assert(res[0].low == 1 && res[0].high == 5);

        // Query 6 should return nothing (only remaining that could cover 6 is [1,5])
        res = t.query(6);
        assert(res.empty());

        // Erase something that doesn't exist
        assert(!t.erase({100, 200}));
    }

    // --- 6. Insert after construction ---
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({5, 15});
        t.insert({12, 20});

        auto res = t.query(13);
        assert(res.size() == 2); // [5,15] and [12,20]

        res = t.query(2);
        assert(res.size() == 1); // [1,10]
    }

    // --- 7. Erase all intervals ---
    {
        IntervalTree t({{1, 2}, {3, 4}});
        assert(t.erase({1, 2}));
        assert(t.erase({3, 4}));
        assert(t.empty());
        auto res = t.query(3);
        assert(res.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
