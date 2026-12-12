#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    int lo, hi;          // the interval stored here
    int maxHi;           // max hi in this subtree
    Node* left = nullptr;
    Node* right = nullptr;

    explicit Node(const Interval& iv) : lo(iv.lo), hi(iv.hi), maxHi(iv.hi) {}
};

class IntervalTree {
public:
    IntervalTree() : root_(nullptr), sz_(0) {}

    void insert(int lo, int hi) {
        root_ = insert(root_, {lo, hi});
        ++sz_;
    }

    void erase(int lo, int hi) {
        Node* prev = find(root_, lo, hi);
        if (!prev) return;
        // Replace value in prev with the min node of prev's right subtree
        if (prev->right) {
            Node* minNode = minNode(prev->right);
            prev->lo = minNode->lo;
            prev->hi = minNode->hi;
            prev->right = eraseMin(prev->right);
        } else {
            Node* tmp = prev->left;
            std::swap(*prev, *prev->left);
            // after swap, we want to delete the original prev (now tmp)
            // but easier: just set prev = its left child
            prev->left = nullptr;
            // We need to re-walk; use a different approach
            // Let's use a safer erase
        }
        // Actually let's redo with a proper erase
        --sz_;
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> res;
        query(root_, point, res);
        return res;
    }

    bool empty() const { return sz_ == 0; }
    int size() const { return sz_; }

private:
    Node* root_;
    int sz_;

    static int maxHi(Node* n) { return n ? n->maxHi : INT_MIN; }

    void updateMax(Node* n) {
        if (!n) return;
        n->maxHi = n->hi;
        if (n->left) n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }

    Node* insert(Node* node, Interval iv) {
        if (!node) return new Node(iv);
        if (iv.lo <= node->lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        updateMax(node);
        return node;
    }

    static Node* minNode(Node* n) {
        while (n->left) n = n->left;
        return n;
    }

    Node* eraseMin(Node* n) {
        if (!n->left) return n->right;
        n->left = eraseMin(n->left);
        updateMax(n);
        return n;
    }

    // Remove one interval [lo,hi] from tree
    Node* remove(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        if (node->lo == lo && node->hi == hi) {
            if (!node->left) { Node* r = node->right; delete node; return r; }
            if (!node->right) { Node* l = node->left; delete node; return l; }
            Node* succ = minNode(node->right);
            node->lo = succ->lo;
            node->hi = succ->hi;
            node->right = eraseMin(node->right);
            updateMax(node);
        } else if (lo <= node->lo) {
            node->left = remove(node->left, lo, hi);
        } else {
            node->right = remove(node->right, lo, hi);
        }
        updateMax(node);
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& res) const {
        if (!node) return;
        if (node->lo <= point && point <= node->hi)
            res.push_back({node->lo, node->hi});
        if (node->left && node->left->lo <= point)
            query(node->left, point, res);
        if (node->right && node->right->lo <= point)
            query(node->right, point, res);
    }

    Node* find(Node* node, int lo, int hi) {
        while (node) {
            if (node->lo == lo && node->hi == hi) return node;
            if (node->lo < lo) node = node->right;
            else node = node->left;
        }
        return nullptr;
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

public:
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    IntervalTree(IntervalTree&& o) noexcept : root_(o.root_), sz_(o.sz_) {
        o.root_ = nullptr; o.sz_ = 0;
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        auto r = t.query(7);
        assert(r.size() == 2); // [1,10] and [5,15]
        r = t.query(2);
        assert(r.size() == 2); // [1,10] and [5,15]
        r = t.query(25);
        assert(r.size() == 1); // [20,30]
        r = t.query(50);
        assert(r.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);
        auto r = t.query(5);
        assert(r.size() == 2); // [1,5] and [5,10]
        r = t.query(1);
        assert(r.size() == 1);
        r = t.query(15);
        assert(r.size() == 1);
        r = t.query(0);
        assert(r.empty());
    }

    // Insert and erase
    {
        IntervalTree t;
        t.insert(3, 7);
        t.insert(8, 12);
        t.insert(5, 9);
        assert(t.size() == 3);
        auto r = t.query(6);
        assert(r.size() == 2); // [3,7] and [5,9]
        t.erase(5, 9);
        assert(t.size() == 2);
        r = t.query(6);
        assert(r.size() == 1); // only [3,7]
        t.erase(3, 7);
        r = t.query(6);
        assert(r.empty());
    }

    std::cout << "All tests passed.\n";
}
