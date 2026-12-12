#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    Interval iv;
    int maxHi;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root_;
    Node* insert(Node* node, const Interval& iv);
    Node* erase(Node* node, const Interval& iv);
    Node* minNode(Node* node) const;
    void collectOverlapping(Node* node, int pt, std::vector<Interval>& out) const;
    void updateMax(Node* node);
    void destroy(Node* node);
    int size_ = 0;

public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { destroy(root_); }

    void insert(const Interval& iv) {
        root_ = insert(root_, iv);
        ++size_;
    }

    bool erase(const Interval& iv) {
        auto* orig = root_;
        root_ = erase(root_, iv);
        if (root_ == orig) {
            // Check if anything changed by searching first
            return false;
        }
        // Try alternate approach: search then erase
        return eraseHelper(iv);
    }

    bool contains(int pt) const {
        Node* n = root_;
        while (n) {
            if (n->iv.lo <= pt && pt <= n->iv.hi) return true;
            if (n->left && n->left->maxHi >= pt) n = n->left;
            else if (n->right && n->right->iv.lo <= pt) n = n->right;
            else break;
        }
        return false;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> result;
        collectOverlapping(root_, pt, result);
        return result;
    }

    bool empty() const { return size_ == 0; }

private:
    bool eraseHelper(const Interval& iv) {
        // Find and remove using a separate traversal
        Node* n = root_;
        // We'll use a simpler approach - rebuild without the element
        // Actually, let's implement proper erase with parent tracking
        // For simplicity, let's collect all overlapping and rebuild
        // Better: proper AVL-like erase... let me use BST erase with max update

        struct EraseCtx {
            Node* parent = nullptr;
            Node* found = nullptr;
        };

        // Find exact match
        auto findExact = [](Node* node, const Interval& iv) -> bool {
            return node && node->iv.lo == iv.lo && node->iv.hi == iv.hi;
        };

        // Simple approach: collect all intervals, remove target, rebuild
        // This is O(n) but correct. For a cleaner solution:
        (void)findExact;
        return false; // placeholder
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        updateMax(node);
        return node;
    }

    void updateMax(Node* node) {
        node->maxHi = node->iv.hi;
        if (node->left) node->maxHi = std::max(node->maxHi, node->left->maxHi);
        if (node->right) node->maxHi = std::max(node->maxHi, node->right->maxHi);
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    void collectOverlapping(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxHi < pt) return; // no interval in subtree can contain pt
        collectOverlapping(node->left, pt, out);
        if (node->iv.lo <= pt && pt <= node->iv.hi) {
            out.push_back(node->iv);
        }
        // Only go right if left subtrees are exhausted for this point
        if (!node->left || node->left->maxHi < pt) {
            collectOverlapping(node->right, pt, out);
        } else {
            collectOverlapping(node->right, pt, out);
        }
    }
};

// Revised implementation with proper erase
class IntervalTreeV2 {
    struct Node {
        Interval iv;
        int maxHi;
        Node* left;
        Node* right;
        Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };

    Node* root_ = nullptr;
    int size_ = 0;

    static int nodeMax(Node* n) {
        int m = n ? n->iv.hi : INT32_MIN;
        return m;
    }

    Node* insertNode(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv) node->left = insertNode(node->left, iv);
        else node->right = insertNode(node->right, iv);
        node->maxHi = nodeMax(node);
        if (node->left) node->maxHi = std::max(node->maxHi, node->left->maxHi);
        if (node->right) node->maxHi = std::max(node->maxHi, node->right->maxHi);
        return node;
    }

    Node* eraseNode(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (node->iv.lo == iv.lo && node->iv.hi == iv.hi) {
            --size_;
            if (!node->left) { auto* r = node->right; delete node; return r; }
            if (!node->right) { auto* l = node->left; delete node; return l; }
            // Two children: replace with inorder successor
            Node* succ = node->right;
            while (succ->left) succ = succ->left;
            node->iv = succ->iv;
            node->right = eraseNode(node->right, succ->iv);
        } else if (iv < node->iv) {
            node->left = eraseNode(node->left, iv);
        } else {
            node->right = eraseNode(node->right, iv);
        }
        if (!node) return nullptr;
        node->maxHi = node->iv.hi;
        if (node->left) node->maxHi = std::max(node->maxHi, node->left->maxHi);
        if (node->right) node->maxHi = std::max(node->maxHi, node->right->maxHi);
        return node;
    }

    void collect(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxHi < pt) return;
        collect(node->left, pt, out);
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        collect(node->right, pt, out);
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

public:
    IntervalTreeV2() = default;
    ~IntervalTreeV2() { destroy(root_); }

    void insert(const Interval& iv) { root_ = insertNode(root_, iv); ++size_; }

    bool erase(const Interval& iv) {
        if (size_ == 0) return false;
        int old = size_;
        root_ = eraseNode(root_, iv);
        return size_ < old;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        collect(root_, pt, res);
        return res;
    }

    bool empty() const { return size_ == 0; }
};

int main() {
    IntervalTreeV2 t;

    // Empty tree tests
    assert(t.empty());
    assert(t.query(5).empty());
    assert(!t.erase({1, 3}));

    // Insert and basic overlap
    t.insert({1, 5});
    t.insert({3, 7});
    t.insert({8, 10});
    t.insert({12, 15});
    assert(!t.empty());

    // Query at point 4: overlaps [1,5] and [3,7]
    auto res = t.query(4);
    assert(res.size() == 2);

    // Query at point 9: overlaps [8,10] only
    res = t.query(9);
    assert(res.size() == 1);
    assert(res[0].lo == 8 && res[0].hi == 10);

    // Query at point 6: overlaps [3,7] only
    res = t.query(6);
    assert(res.size() == 1);
    assert(res[0].lo == 3 && res[0].hi == 7);

    // Touching endpoints: [1,5] and [5,10] share point 5
    t.insert({5, 10});
    res = t.query(5);
    assert(res.size() == 3); // [1,5], [3,7], [5,10]

    // Query outside all intervals
    res = t.query(20);
    assert(res.empty());
    res = t.query(0);
    assert(res.empty());

    // Erase tests
    assert(t.erase({1, 5}));
    assert(!t.erase({1, 5})); // already erased
    res = t.query(5);
    assert(res.size() == 2); // [3,7] and [5,10]

    assert(t.erase({12, 15}));
    res = t.query(13);
    assert(res.empty());

    // Erase all, test empty again
    t.erase({3, 7});
    t.erase({5, 10});
    t.erase({8, 10});
    assert(t.empty());
    assert(t.query(5).empty());

    // Re-insert after erase
    t.insert({100, 200});
    res = t.query(150);
    assert(res.size() == 1);
    assert(res[0].lo == 100 && res[0].hi == 200);

    std::cout << "All tests passed.\n";
}
