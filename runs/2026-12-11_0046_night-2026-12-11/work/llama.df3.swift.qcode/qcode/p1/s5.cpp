#include <vector>
#include <algorithm>
#include <cassert>
#include <iostream>

class IntervalTree {
    struct Node {
        int lo, hi;
        int maxHi;
        Node* left;
        Node* right;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };

    Node* root;

    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    Node* insert(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (lo <= n->lo) {
            n->left = insert(n->left, lo, hi);
        } else {
            n->right = insert(n->right, lo, hi);
        }
        if (hi > n->maxHi) n->maxHi = hi;
        return n;
    }

    Node* minNode(Node* n) {
        while (n->left) n = n->left;
        return n;
    }

    Node* removeNode(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        if (lo < n->lo || (lo == n->lo && hi < n->hi)) {
            n->left = removeNode(n->left, lo, hi);
        } else if (lo > n->lo || (lo == n->lo && hi > n->hi)) {
            n->right = removeNode(n->right, lo, hi);
        } else {
            // Found exact match (lo, hi)
            if (!n->left) {
                Node* r = n->right;
                delete n;
                return r;
            }
            if (!n->right) {
                Node* l = n->left;
                delete n;
                return l;
            }
            // Two children: replace with in-order successor
            Node* succ = minNode(n->right);
            n->lo = succ->lo;
            n->hi = succ->hi;
            n->right = removeNode(n->right, succ->lo, succ->hi);
        }
        // Recompute maxHi
        n->maxHi = n->hi;
        int ml = maxHi(n->left), mr = maxHi(n->right);
        if (ml > n->maxHi) n->maxHi = ml;
        if (mr > n->maxHi) n->maxHi = mr;
        return n;
    }

    void query(Node* n, int pt, std::vector<std::pair<int,int>>& res) const {
        if (!n) return;
        if (maxHi(n) < pt) return; // no interval in subtree overlaps pt
        if (n->lo <= pt && pt <= n->hi)
            res.push_back({n->lo, n->hi});
        // Left subtree may contain overlaps (center may be < pt)
        if (n->left && n->left->maxHi >= pt)
            query(n->left, pt, res);
        // Right subtree: only intervals with lo > center could overlap
        if (n->right)
            query(n->right, pt, res);
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void insert(int lo, int hi) { assert(lo <= hi); root = insert(root, lo, hi); }
    void erase(int lo, int hi) { root = removeNode(root, lo, hi); }

    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> res;
        query(root, pt, res);
        return res;
    }
    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());

    // Basic insert and query
    t.insert(1, 5);
    t.insert(2, 8);
    t.insert(10, 15);
    t.insert(12, 20);
    assert(!t.empty());

    // Point overlapping multiple intervals
    auto r = t.query(3);
    assert(r.size() == 2); // [1,5] and [2,8]

    // Touching endpoint (inclusive)
    r = t.query(5);
    assert(r.size() == 2); // [1,5] and [2,8]

    r = t.query(10);
    assert(r.size() == 2); // [10,15] and [12,20]

    // Point not overlapping any
    assert(t.query(6).size() == 0);

    // Erase one interval
    t.erase(1, 5);
    r = t.query(3);
    assert(r.size() == 1); // only [2,8]

    r = t.query(5);
    assert(r.size() == 1); // only [2,8]

    // Erase remaining from subtree
    t.erase(2, 8);
    t.erase(10, 15);
    t.erase(12, 20);
    assert(t.empty());
    assert(t.query(3).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
