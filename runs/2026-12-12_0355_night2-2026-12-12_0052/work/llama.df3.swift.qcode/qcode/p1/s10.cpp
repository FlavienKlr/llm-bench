#include <cassert>
#include <vector>
#include <algorithm>
#include <iostream>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        return lo != o.lo ? lo < o.lo : hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        Node* left;
        Node* right;
        Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };
    Node* root;

    static int maxHiOf(Node* n) { return n ? n->maxHi : INT32_MIN; }

    void pull(Node* n) {
        n->maxHi = n->iv.hi;
        if (n->left)  n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }

    Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) {
            n->left = insert(n->left, iv);
        } else {
            n->right = insert(n->right, iv);
        }
        n->maxHi = std::max(n->maxHi, iv.hi);
        return n;
    }

    Node* minimum(Node* n) {
        while (n && n->left) n = n->left;
        return n;
    }

    Node* eraseNode(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (!(n->iv < iv) && !(iv < n->iv)) {
            // Found node to erase
            if (!n->left) { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left; delete n; return l; }
            Node* succ = minimum(n->right);
            n->iv = succ->iv;
            n->right = eraseNode(n->right, succ->iv);
        } else if (iv < n->iv) {
            n->left = eraseNode(n->left, iv);
        } else {
            n->right = eraseNode(n->right, iv);
        }
        pull(n);
        return n;
    }

    void query(Node* n, int point, std::vector<Interval>& out) const {
        if (!n) return;
        if (n->maxHi < point) return;
        query(n->left, point, out);
        if (n->iv.lo <= point && point <= n->iv.hi)
            out.push_back(n->iv);
        if (n->right && n->right->iv.lo <= point)
            query(n->right, point, out);
    }

    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { clear(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root = insert(root, iv); }

    void erase(const Interval& iv) { root = eraseNode(root, iv); }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> out;
        query(root, point, out);
        return out;
    }

    bool empty() const { return root == nullptr; }
};

static bool hasOverlap(const std::vector<Interval>& v, const Interval& iv) {
    return std::find(v.begin(), v.end(), iv) != v.end();
}

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 6});
        t.insert({8, 10});
        t.insert({3, 4});
        assert(!t.empty());

        auto r = t.query(4);
        assert(hasOverlap(r, {1, 5}));
        assert(hasOverlap(r, {2, 6}));
        assert(hasOverlap(r, {3, 4}));
        assert(!hasOverlap(r, {8, 10}));
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 9});
        t.insert({9, 12});

        auto r = t.query(5);
        assert(hasOverlap(r, {1, 5}));
        assert(hasOverlap(r, {5, 9}));
        assert(!hasOverlap(r, {9, 12}));

        auto r2 = t.query(9);
        assert(hasOverlap(r2, {5, 9}));
        assert(hasOverlap(r2, {9, 12}));
        assert(!hasOverlap(r2, {1, 5}));
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 6});
        t.insert({8, 10});
        t.erase({2, 6});

        auto r = t.query(4);
        assert(hasOverlap(r, {1, 5}));
        assert(!hasOverlap(r, {2, 6}));
        assert(!hasOverlap(r, {8, 10}));

        t.erase({1, 5});
        t.erase({8, 10});
        assert(t.empty());
    }

    // Point outside all intervals
    {
        IntervalTree t;
        t.insert({3, 7});
        t.insert({10, 15});
        assert(t.query(0).empty());
        assert(t.query(8).empty());
        assert(t.query(20).empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
