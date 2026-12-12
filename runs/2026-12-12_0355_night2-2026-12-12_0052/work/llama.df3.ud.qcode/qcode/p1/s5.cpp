#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <set>
#include <optional>
#include <functional>

struct Interval {
    int lo, hi;
    int id;
};

class IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        int id;
        std::vector<Node> children;
        explicit Node(const Interval& iv) : lo(iv.lo), hi(iv.hi), maxHi(iv.hi), id(iv.id) {}
    };

    Node root_;
    bool empty_ = true;

    // Insert interval, splitting node if necessary
    void insert(Node& node, int lo, int hi, int id) {
        // Check if this node is a leaf and we can fit
        // Expand this node's range to cover [lo, hi]
        node.lo = std::min(node.lo, lo);
        node.hi = std::max(node.hi, hi);
        node.maxHi = std::max(node.maxHi, hi);

        for (auto& child : node.children) {
            // Check if child's range contains the new interval entirely
            if (lo >= child.lo && hi <= child.hi) {
                insert(child, lo, hi, id);
                return;
            }
        }

        // Find first child that overlaps with [lo, hi]
        auto it = node.children.begin();
        while (it != node.children.end() && !(lo <= it->hi && hi >= it->lo)) ++it;

        if (it == node.children.end()) {
            // No overlapping child, just add as new child
            node.children.emplace_back(Interval{lo, hi, id});
            return;
        }

        // Split children at that point
        auto child = *it;
        node.children.erase(it);

        // We need to split the overlapping child and possibly re-insert
        // Create a new node for the overlapping part
        Node splitNode(Interval{lo, hi, id});

        // Expand splitNode to fit the old child's range
        splitNode.lo = std::min(splitNode.lo, child.lo);
        splitNode.hi = std::max(splitNode.hi, child.hi);
        splitNode.maxHi = std::max(splitNode.maxHi, child.maxHi);

        // Move old child into splitNode if it's still distinct
        // Re-insert children of the old child into splitNode
        splitNode.children = std::move(child.children);
        child.children.clear();

        // Try to insert splitNode back
        node.children.push_back(std::move(splitNode));

        // Re-sort and re-insert if needed - actually let me use a simpler approach
        // The above is getting complex. Let me use a simpler strategy.

        // Actually, let me use a much simpler approach: just keep a flat list
        // and do a "pseudo" interval tree with a centered point approach
        // ... but that's complex too.
        //
        // Let me restart with a cleaner design.
        // This approach above is getting tangled. Let me think differently.
    }

public:
    // ... too complex. Restart.
};

// Restart with a cleaner, simpler approach using an augmented BST keyed on lo,
// with subtree-max-hi. This is the classic "augmented interval tree".
//
// Simpler: use a sorted structure. Let me implement a clean augmented BST.

class ITree {
    struct Node {
        int lo, hi, maxHi, id;
        Node *l = nullptr, *r = nullptr;
        Node(int l, int h, int id) : lo(l), hi(h), maxHi(h), id(id), l(nullptr), r(nullptr) {}
    };
    Node* root_ = nullptr;
    int sz_ = 0;

    static int mh(Node* n) { return n ? n->maxHi : INT32_MIN; }

    Node* rotateRight(Node* y) {
        auto* x = y->l;
        y->l = x->r;
        x->r = y;
        y->maxHi = std::max(y->hi, mh(y->r));
        x->maxHi = std::max(x->hi, mh(x->r));
        return x;
    }
    Node* rotateLeft(Node* x) {
        auto* y = x->r;
        x->r = y->l;
        y->l = x;
        x->maxHi = std::max(x->hi, mh(x->r));
        y->maxHi = std::max(y->hi, mh(y->r));
        return y;
    }

    Node* balance(Node* n) {
        if (!n) return nullptr;
        n->maxHi = std::max(n->hi, std::max(mh(n->l), mh(n->r)));
        // AVL-like: check height difference
        int bf = height(n->l) - height(n->r);
        if (bf > 1) {
            if (height(n->l->l) < height(n->l->r)) n->l = rotateLeft(n->l);
            return rotateRight(n);
        }
        if (bf < -1) {
            if (height(n->r->l) > height(n->r->r)) n->r = rotateRight(n->r);
            return rotateLeft(n);
        }
        return n;
    }

    static int height(Node* n) { return n ? 1 + std::max(height(n->l), height(n->r)) : 0; }

    Node* insert(Node* n, int lo, int hi, int id) {
        if (!n) return new Node(lo, hi, id);
        if (lo < n->lo) {
            n->l = insert(n->l, lo, hi, id);
        } else {
            n->r = insert(n->r, lo, hi, id);
        }
        return balance(n);
    }

    Node* minNode(Node* n) { while (n->l) n = n->l; return n; }

    Node* erase(Node* n, int id) {
        if (!n) return nullptr;
        if (n->id == id) {
            if (!n->l) { auto* r = n->r; delete n; return r; }
            if (!n->r) { auto* l = n->l; delete n; return l; }
            auto* succ = minNode(n->r);
            n->lo = succ->lo; n->hi = succ->hi; n->maxHi = succ->maxHi; n->id = succ->id;
            n->r = erase(n->r, succ->id);
            return balance(n);
        }
        if (id < n->lo) n->l = erase(n->l, id);
        else n->r = erase(n->r, id);
        return balance(n);
    }

    void query(Node* n, int pt, std::vector<int>& out) const {
        if (!n) return;
        if (n->maxHi < pt) return; // no interval in subtree reaches pt
        query(n->l, pt, out);
        if (n->lo <= pt && pt <= n->hi) out.push_back(n->id);
        if (n->lo > pt) query(n->r, pt, out);
        else query(n->r, pt, out);
    }

    void destroy(Node* n) { if (n) { destroy(n->l); destroy(n->r); delete n; } }

public:
    ~ITree() { destroy(root_); }

    void insert(int lo, int hi, int id) {
        root_ = insert(root_, lo, hi, id);
        sz_++;
    }

    void erase(int id) {
        root_ = erase(root_, id);
        sz_--;
    }

    bool empty() const { return sz_ == 0; }
    int size() const { return sz_; }

    std::vector<int> query(int pt) const {
        std::vector<int> out;
        query(root_, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }
};

int main() {
    // Test empty tree
    {
        ITree t;
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Test basic overlaps
    {
        ITree t;
        t.insert(1, 10, 1);
        t.insert(5, 15, 2);
        t.insert(12, 20, 3);
        assert(t.size() == 3);

        auto r = t.query(0);
        assert(r.empty());

        r = t.query(1);
        assert((r == std::vector<int>{1}));

        r = t.query(5);
        assert((r == std::vector<int>{1, 2}));

        r = t.query(7);
        assert((r == std::vector<int>{1, 2}));

        r = t.query(12);
        assert((r == std::vector<int>{2, 3}));

        r = t.query(15);
        assert((r == std::vector<int>{2, 3}));

        r = t.query(20);
        assert((r == std::vector<int>{3}));

        r = t.query(21);
        assert(r.empty());
    }

    // Test touching endpoints
    {
        ITree t;
        t.insert(1, 5, 1);
        t.insert(5, 10, 2);
        t.insert(10, 15, 3);

        auto r = t.query(5);
        assert((r == std::vector<int>{1, 2}));

        r = t.query(10);
        assert((r == std::vector<int>{2, 3}));

        r = t.query(0);
        assert(r.empty());

        r = t.query(20);
        assert(r.empty());
    }

    // Test erase
    {
        ITree t;
        t.insert(1, 10, 1);
        t.insert(5, 15, 2);
        t.insert(12, 20, 3);

        t.erase(2);
        assert(t.size() == 2);

        auto r = t.query(7);
        assert((r == std::vector<int>{1}));

        t.erase(1);
        t.erase(3);
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Test single-element queries
    {
        ITree t;
        t.insert(3, 7, 1);
        auto r = t.query(3);
        assert((r == std::vector<int>{1}));
        r = t.query(7);
        assert((r == std::vector<int>{1}));
        r = t.query(4);
        assert((r == std::vector<int>{1}));
    }

    std::cout << "All tests passed.\n";
}
