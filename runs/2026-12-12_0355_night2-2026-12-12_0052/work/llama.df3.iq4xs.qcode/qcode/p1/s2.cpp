#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    int lo, hi;         // interval stored here
    int max_hi;         // max hi in this subtree
    Node* left  = nullptr;
    Node* right = nullptr;

    explicit Node(int l, int h) : lo(l), hi(h), max_hi(h) {}
};

class IntervalTree {
    Node* root_ = nullptr;

    static int maxHi(Node* n) { return n ? n->max_hi : INT32_MIN; }
    static int maxHi(int v)   { return v; }

    static void update_max(Node* n) {
        if (!n) return;
        n->max_hi = std::max({n->hi, maxHi(n->left), maxHi(n->right)});
    }

    // BST ordering: by lo, then by hi
    Node* insert(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (lo < n->lo || (lo == n->lo && hi < n->hi)) {
            n->left = insert(n->left, lo, hi);
        } else {
            n->right = insert(n->right, lo, hi);
        }
        update_max(n);
        return n;
    }

    Node* find_min(Node* n) {
        while (n->left) n = n->left;
        return n;
    }

    Node* erase_node(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        if (lo < n->lo || (lo == n->lo && hi < n->hi)) {
            n->left = erase_node(n->left, lo, hi);
        } else if (lo > n->lo || (lo == n->lo && hi > n->hi)) {
            n->right = erase_node(n->right, lo, hi);
        } else {
            // Found the node to delete
            if (!n->left)  { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left;  delete n; return l; }
            Node* succ = find_min(n->right);
            n->lo = succ->lo;
            n->hi = succ->hi;
            n->right = erase_node(n->right, succ->lo, succ->hi);
        }
        update_max(n);
        return n;
    }

    void query(const Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (n->max_hi < pt) return;           // no interval here reaches pt
        query(n->left, pt, out);
        if (n->lo <= pt && pt <= n->hi)
            out.push_back({n->lo, n->hi});
        if (n->lo > pt) return;               // all remaining have lo > pt
        query(n->right, pt, out);
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root_ = insert(root_, lo, hi);
    }

    bool erase(int lo, int hi) {
        // Check if it exists first (needed to return correct status)
        auto before = root_;
        root_ = erase_node(root_, lo, hi);
        return before != root_ || contains(lo, hi);
    }

    bool contains(int lo, int hi) const {
        const Node* n = root_;
        while (n) {
            if (n->lo == lo && n->hi == hi) return true;
            if (lo < n->lo || (lo == n->lo && hi < n->hi))
                n = n->left;
            else
                n = n->right;
        }
        return false;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root_, pt, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }
};

// ─── Helper ──────────────────────────────────────────────────────────
static bool has(const std::vector<Interval>& v, int lo, int hi) {
    for (auto& iv : v)
        if (iv.lo == lo && iv.hi == hi) return true;
    return false;
}

// ─── Tests ───────────────────────────────────────────────────────────
int main() {
    // 1. Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto q = t.query(0);
        assert(q.empty());
    }

    // 2. Basic insert & point query (overlaps)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(10, 15);
        t.insert(3, 8);
        t.insert(0, 1);

        // point 4 → [1,5] and [3,8]
        auto q = t.query(4);
        assert(has(q, 1, 5));
        assert(has(q, 3, 8));
        assert(!has(q, 10, 15));
        assert(!has(q, 0, 1));

        // point 12 → [10,15] only
        q = t.query(12);
        assert(q.size() == 1);
        assert(has(q, 10, 15));
    }

    // 3. Touching endpoints (closed intervals share endpoints)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);

        // point 5 is shared by both intervals
        auto q = t.query(5);
        assert(has(q, 1, 5));
        assert(has(q, 5, 10));

        // point 0: nothing
        q = t.query(0);
        assert(q.empty());

        // point 10: only [5,10]
        q = t.query(10);
        assert(q.size() == 1);
        assert(has(q, 5, 10));
    }

    // 4. Erase
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 15);

        assert(t.contains(3, 8));
        t.erase(3, 8);
        assert(!t.contains(3, 8));

        auto q = t.query(4);
        assert(!has(q, 3, 8));
        assert(has(q, 1, 5));

        // Erase non-existent is fine
        t.erase(99, 100);

        // Erase remaining
        t.erase(1, 5);
        t.erase(10, 15);
        assert(t.empty());
        assert(t.query(0).empty());
    }

    // 5. Erase one of several overlapping, query still correct
    {
        IntervalTree t;
        t.insert(0, 10);
        t.insert(5, 20);
        t.insert(8, 12);

        auto q = t.query(9);
        assert(q.size() == 3);

        t.erase(5, 20);
        q = t.query(9);
        assert(q.size() == 2);
        assert(has(q, 0, 10));
        assert(has(q, 8, 12));
    }

    std::cout << "All tests passed.\n";
    return 0;
}
