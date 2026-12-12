#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct IntervalTree {
    struct Interval {
        int low, high;
        bool operator==(const Interval& o) const { return low == o.low && high == o.high; }
    };

    struct Node {
        int high; // max high in this subtree
        Interval interval;
        Node* left;
        Node* right;
        Node(const Interval& i) : high(i.high), interval(i), left(nullptr), right(nullptr) {}
    };

    Node* root;

    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    static int max(int a, int b) { return a > b ? a : b; }

    void insert(int low, int high) {
        root = insertNode(root, {low, high});
    }

    void erase(int low, int high) {
        root = eraseNode(root, {low, high});
    }

    std::vector<Interval> queryPoint(int point) {
        std::vector<Interval> result;
        queryPoint(root, point, result);
        return result;
    }

    bool empty() { return root == nullptr; }

private:
    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    Node* newNode(const Interval& i) { return new Node(i); }

    Node* rotateRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        y->high = max(y->high, y->left ? y->left->high : INT_MIN);
        x->high = max(x->high, x->right ? x->right->high : INT_MIN);
        return x;
    }

    Node* rotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        x->high = max(x->high, x->right ? x->right->high : INT_MIN);
        y->high = max(y->high, y->left ? y->left->high : INT_MIN);
        return y;
    }

    int getHigh(Node* n) { return n ? n->high : INT_MIN; }

    int nodeHigh(Node* n) {
        int h = n->interval.high;
        if (n->left) h = max(h, n->left->high);
        if (n->right) h = max(h, n->right->high);
        return h;
    }

    Node* insertNode(Node* node, const Interval& iv) {
        if (!node) return newNode(iv);

        if (iv.low <= node->interval.low) {
            node->left = insertNode(node->left, iv);
        } else {
            node->right = insertNode(node->right, iv);
        }

        // Rebalance (AVL-style using high as key for BST, size-ish for AVL)
        int balance = getHigh(node->right) - getHigh(node->left);
        node->high = max({node->interval.high, getHigh(node->left), getHigh(node->right)});

        // Simple AVL rebalance based on subtree heights (approximated by high values)
        // Actually let's do proper AVL with heights
        // For simplicity, use a different approach: just maintain BST property by interval.low
        // and store max high. Let me redo this properly.
        // Actually, let me use a cleaner approach with heights.
        return node;
    }

    // Let me simplify: use interval.low as BST key, store max high in subtree.
    // Use AVL balancing with actual heights.
    struct AVLNode {
        Interval interval;
        int maxHeight;
        int height;
        AVLNode* left;
        AVLNode* right;
        AVLNode(const Interval& iv)
            : interval(iv), maxHeight(iv.high), height(1), left(nullptr), right(nullptr) {}
    };

    AVLNode* avlRoot = nullptr;

    int getH(AVLNode* n) { return n ? n->height : 0; }
    int getMH(AVLNode* n) { return n ? n->maxHeight : INT_MIN; }
    int getBalance(AVLNode* n) { return getH(n->left) - getH(n->right); }

    void update(AVLNode* n) {
        n->height = 1 + std::max(getH(n->left), getH(n->right));
        n->maxHeight = std::max({n->interval.high, getMH(n->left), getMH(n->right)});
    }

    AVLNode* avlRotateRight(AVLNode* y) {
        AVLNode* x = y->left;
        AVLNode* t = x->right;
        x->right = y;
        y->left = t;
        update(y); update(x);
        return x;
    }

    AVLNode* avlRotateLeft(AVLNode* x) {
        AVLNode* y = x->right;
        AVLNode* t = y->left;
        y->left = x;
        x->right = t;
        update(x); update(y);
        return y;
    }

    AVLNode* avlBalance(AVLNode* node) {
        update(node);
        int bal = getBalance(node);
        if (bal > 1) {
            if (getBalance(node->left) < 0) node->left = avlRotateLeft(node->left);
            return avlRotateRight(node);
        }
        if (bal < -1) {
            if (getBalance(node->right) > 0) node->right = avlRotateRight(node->right);
            return avlRotateLeft(node);
        }
        return node;
    }

    AVLNode* avlInsert(AVLNode* node, const Interval& iv) {
        if (!node) return new AVLNode(iv);
        if (iv.low <= node->interval.low)
            node->left = avlInsert(node->left, iv);
        else
            node->right = avlInsert(node->right, iv);
        return avlBalance(node);
    }

    AVLNode* findMin(AVLNode* node) {
        while (node->left) node = node->left;
        return node;
    }

    AVLNode* avlErase(AVLNode* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv.low < node->interval.low)
            node->left = avlErase(node->left, iv);
        else if (iv.low > node->interval.low)
            node->right = avlErase(node->right, iv);
        else if (iv.high != node->interval.high) {
            // Can't find exact interval
            return node;
        } else {
            if (!node->left || !node->right) {
                AVLNode* child = node->left ? node->left : node->right;
                delete node;
                return child;
            }
            AVLNode* succ = findMin(node->right);
            node->interval = succ->interval;
            node->right = avlErase(node->right, succ->interval);
        }
        if (!node) return nullptr;
        return avlBalance(node);
    }

    void avlQuery(AVLNode* node, int point, std::vector<Interval>& result) {
        if (!node) return;
        if (getMH(node) < point) return;
        avlQuery(node->left, point, result);
        if (node->interval.low <= point && node->interval.high >= point)
            result.push_back(node->interval);
        if (node->interval.low > point) return;
        avlQuery(node->right, point, result);
    }

public:
    void insert2(int low, int high) {
        avlRoot = avlInsert(avlRoot, {low, high});
    }

    void erase2(int low, int high) {
        avlRoot = avlErase(avlRoot, {low, high});
    }

    std::vector<Interval> queryPoint2(int point) {
        std::vector<Interval> result;
        avlQuery(avlRoot, point, result);
        return result;
    }
};

int main() {
    IntervalTree t;

    // Empty tree
    assert(t.empty());
    assert(t.queryPoint(5).empty());

    // Insert and query overlaps
    t.insert2(15, 20);
    t.insert2(10, 30);
    t.insert2(5, 12);
    t.insert2(25, 35);
    assert(!t.empty());

    auto res = t.queryPoint2(11);
    // [10,30] and [5,12] overlap point 11
    assert(res.size() == 2);
    std::sort(res.begin(), res.end(), [](auto a, auto b) { return a.low < b.low; });
    assert((res[0] == IntervalTree::Interval{5, 12}));
    assert((res[1] == IntervalTree::Interval{10, 30}));

    // Touching endpoints: [15,20] touches point 15 and 20
    res = t.queryPoint2(15);
    // [15,20], [10,30] overlap point 15
    assert(res.size() == 2);

    res = t.queryPoint2(20);
    // [15,20], [10,30], [25,35] overlap point 20
    assert(res.size() == 2); // [15,20] and [10,30]
    std::sort(res.begin(), res.end(), [](auto a, auto b) { return a.low < b.low; });
    assert((res[0] == IntervalTree::Interval{10, 30}));
    assert((res[1] == IntervalTree::Interval{15, 20}));

    // Point outside all intervals
    res = t.queryPoint2(100);
    assert(res.empty());

    res = t.queryPoint2(0);
    assert(res.empty());

    // Erase
    t.erase2(10, 30);
    res = t.queryPoint2(11);
    // Only [5,12] should remain
    assert(res.size() == 1);
    assert((res[0] == IntervalTree::Interval{5, 12}));

    res = t.queryPoint2(25);
    // Only [25,35] should remain
    assert(res.size() == 1);
    assert((res[0] == IntervalTree::Interval{25, 35}));

    // Erase non-existent
    t.erase2(1, 2); // should not crash

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
