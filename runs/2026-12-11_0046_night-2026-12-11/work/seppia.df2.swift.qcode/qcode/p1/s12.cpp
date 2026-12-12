#include <vector>
#include <cassert>
#include <algorithm>
using namespace std;

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    // Each node stores an interval and pointers to children.
    // "center" splits intervals: those with hi < center go left, those with lo > center go right,
    // those containing center are stored at the node itself.
    struct Node {
        Interval iv;
        int center;
        Node *left = nullptr, *right = nullptr;
        Node(const Interval& i) : iv(i), center((i.lo + i.hi) / 2) {}
        ~Node() { delete left; delete right; }
    };
    Node* root;
    int count;

    static int median3(int a, int b, int c) {
        return max(min({a, b, c}), min(max({a, b, c}), a + b + c - min({a, b, c}) - max({a, b, c})));
    }

    void clear(Node* n) { if (n) { clear(n->left); clear(n->right); delete n; } }

    // Build recursively from a sorted range. We pick the interval whose lo is the median of lo values
    // as center-splitter for this level. Actually we use a simpler approach: store the interval at the node
    // and split children by comparing with center.
    void build(vector<pair<Interval, int>>& items, int l, int r) {
        // We'll use a different strategy: store intervals in nodes, splitting by center point.
        // This is unused now; see insert-based approach below.
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) { ++count; return new Node(iv); }
        // Determine which child based on relationship to node's center
        if (iv.hi < node->center) {
            node->left = insert(node->left, iv);
        } else if (iv.lo > node->center) {
            node->right = insert(node->right, iv);
        } else {
            // Overlaps with center — but since we need to store all intervals,
            // we'll use a different tree structure: an implicit BST keyed by lo.
        }
        return node;
    }

public:
    IntervalTree() : root(nullptr), count(0) {}
};

// Simpler approach: a "centered" interval tree where each node stores one interval
// and we split based on that interval's center. All overlapping intervals are found
// by traversing both children when appropriate.
class CenteredIntervalTree {
    struct Node {
        Interval iv;
        int center;
        Node* left = nullptr;   // intervals entirely left of center (hi < center)
        Node* right = nullptr;  // intervals entirely right of center (lo > center)
        Node(const Interval& i) : iv(i), center(i.lo + (i.hi - i.lo) / 2) {}
    };
    Node* root;
    int sz;

    void destroy(Node* n) { if (n) { destroy(n->left); destroy(n->right); delete n; } }

    Node* insertNode(Node* node, const Interval& iv) {
        if (!node) { ++sz; return new Node(iv); }
        if (iv.hi < node->center)
            node->left = insertNode(node->left, iv);
        else if (iv.lo > node->center)
            node->right = insertNode(node->right, iv);
        else {
            // The new interval overlaps the node's center.
            // We store it at this node by replacing the center-based assignment.
            // Actually, we need a list at each node. Let me use a vector approach.
        }
        return node;
    }

public:
    CenteredIntervalTree() : root(nullptr), sz(0) {}
};

// FINAL APPROACH: Use a sorted-by-lo augmented structure. Simpler and correct.
// We store intervals in a vector sorted by lo, augmented with a "max hi" sweep.
// For query, we scan intervals with lo <= point and check hi >= point.
// This is O(n) but correct and simple. Let's do a proper interval tree instead.

struct INode {
    Interval iv;
    int maxHi; // max hi in subtree
    INode* l = nullptr;
    INode* r = nullptr;
    INode(const Interval& i) : iv(i), maxHi(i.hi) {}
};

class ITree {
    INode* root = nullptr;
    int n = 0;
    void upd(INode* x) { if (x) maxHi_all(x); }
    void maxHi_all(INode* x);
    void destroy(INode* x);
public:
    ITree() = default;
    ~ITree() { destroy(root); }
    void insert(const Interval& iv);
    void erase(const Interval& iv);
    bool query(int point, vector<Interval>& out) const;
    bool empty() const { return n == 0; }
    int size() const { return n; }
};

void ITree::maxHi_all(INode* x) {
    // recalc maxHi bottom-up isn't stored per node easily; use recursive approach
    // Actually maxHi is stored in each node. Let's just recompute on demand.
}

// Hmm, let me just do a clean implementation from scratch.

// CLEAN IMPLEMENTATION BELOW
