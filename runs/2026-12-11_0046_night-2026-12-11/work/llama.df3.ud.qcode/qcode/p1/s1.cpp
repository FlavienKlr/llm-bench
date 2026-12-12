#include <cassert>
#include <algorithm>
#include <vector>
#include <iostream>
#include <string>

using namespace std;

// Interval node
struct Interval {
    int lo, hi;
    Interval(int l, int h) : lo(l), hi(h) {}
    // Ordering: by low endpoint, then high
    bool operator<(const Interval& o) const {
        if (lo != o.lo) return lo < o.lo;
        return hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

// BST node storing max endpoint of subtree for pruning
struct Node {
    Interval iv;
    int maxEnd;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;

    static int maxEnd(Node* n) { return n ? n->maxEnd : INT32_MIN; }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv)
            node->left = insert(node->left, iv);
        else
            node->right = insert(node->right, iv);
        node->maxEnd = max({node->maxEnd, iv.hi});
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < node->iv) {
            node->left = erase(node->left, iv);
        } else if (node->iv < iv) {
            node->right = erase(node->right, iv);
        } else {
            // Found the node (lo and hi match)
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
            // Two children: get in-order successor
            Node* succ = minValueNode(node->right);
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        }
        // Recompute maxEnd
        node->maxEnd = node->iv.hi;
        if (node->left) node->maxEnd = max(node->maxEnd, node->left->maxEnd);
        if (node->right) node->maxEnd = max(node->maxEnd, node->right->maxEnd);
        return node;
    }

    void query(Node* node, int pt, vector<Interval>& out) const {
        if (!node) return;
        // Prune: if maxEnd < pt, no interval in this subtree covers pt
        if (node->maxEnd < pt) return;
        // Check left subtree (may contain overlapping intervals)
        query(node->left, pt, out);
        // Check current node: interval overlaps pt if lo <= pt <= hi
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        // Check right subtree: only if lo of subtree could be <= pt
        if (node->right && node->right->iv.lo <= pt)
            query(node->right, pt, out);
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void insert(const Interval& iv) { root = insert(root, iv); }

    void erase(const Interval& iv) { root = erase(root, iv); }

    vector<Interval> query(int pt) const {
        vector<Interval> result;
        query(root, pt, result);
        return result;
    }

    bool empty() const { return root == nullptr; }

private:
    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
};

int main() {
    // Test 1: Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
    }

    // Test 2: Basic insert and query with overlap
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        t.insert(Interval(3, 8));
        t.insert(Interval(6, 10));
        t.insert(Interval(12, 15));

        // Point 4 overlaps [1,5] and [3,8]
        auto res = t.query(4);
        assert(res.size() == 2);

        // Point 7 overlaps [3,8] and [6,10]
        res = t.query(7);
        assert(res.size() == 2);

        // Point 13 overlaps only [12,15]
        res = t.query(13);
        assert(res.size() == 1);
        assert(res[0] == Interval(12, 15));

        // Point 11 overlaps nothing
        res = t.query(11);
        assert(res.empty());
    }

    // Test 3: Touching endpoints (closed intervals)
    {
        IntervalTree t;
        t.insert(Interval(1, 3));
        t.insert(Interval(3, 6));
        t.insert(Interval(6, 9));

        // Point 3 touches [1,3] and [3,6]
        auto res = t.query(3);
        assert(res.size() == 2);

        // Point 6 touches [3,6] and [6,9]
        res = t.query(6);
        assert(res.size() == 2);

        // Point 2 overlaps only [1,3]
        res = t.query(2);
        assert(res.size() == 1);
        assert(res[0] == Interval(1, 3));
    }

    // Test 4: Erase
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        t.insert(Interval(3, 8));
        t.insert(Interval(6, 10));

        t.erase(Interval(3, 8));

        // Point 4 now only overlaps [1,5]
        auto res = t.query(4);
        assert(res.size() == 1);
        assert(res[0] == Interval(1, 5));

        // Point 7 now only overlaps [6,10]
        res = t.query(7);
        assert(res.size() == 1);
        assert(res[0] == Interval(6, 10));

        // Erase everything
        t.erase(Interval(1, 5));
        t.erase(Interval(6, 10));
        assert(t.empty());
        res = t.query(5);
        assert(res.empty());
    }

    // Test 5: Single point intervals
    {
        IntervalTree t;
        t.insert(Interval(5, 5));
        t.insert(Interval(10, 10));

        auto res = t.query(5);
        assert(res.size() == 1 && res[0] == Interval(5, 5));

        res = t.query(10);
        assert(res.size() == 1 && res[0] == Interval(10, 10));

        res = t.query(7);
        assert(res.empty());
    }

    // Test 6: Multiple overlapping intervals at same point
    {
        IntervalTree t;
        t.insert(Interval(1, 10));
        t.insert(Interval(2, 9));
        t.insert(Interval(3, 8));
        t.insert(Interval(4, 7));

        // Point 5 overlaps all four
        auto res = t.query(5);
        assert(res.size() == 4);

        // Point 1 overlaps only [1,10]
        res = t.query(1);
        assert(res.size() == 1);
    }

    cout << "All tests passed!" << endl;
    return 0;
}
