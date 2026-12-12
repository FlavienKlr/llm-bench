#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv;
    int maxHi;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;
    static int maxHi(const Interval& a) { return a.hi; }
    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }
    static void updateMax(Node* n) {
        if (!n) return;
        n->maxHi = maxHi(n->iv);
        n->maxHi = std::max(n->maxHi, maxHi(n->left));
        n->maxHi = std::max(n->maxHi, maxHi(n->right));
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

    Node* minNode(Node* node) {
        while (node->left) node = node->left;
        return node;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < node->iv) {
            node->left = erase(node->left, iv);
        } else if (node->iv < iv) {
            node->right = erase(node->right, iv);
        } else {
            // Found node to erase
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
            Node* succ = minNode(node->right);
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        }
        updateMax(node);
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& result) const {
        if (!node) return;
        if (node->maxHi < point) return;
        // Recurse left
        query(node->left, point, result);
        // Check current
        if (node->iv.lo <= point && point <= node->iv.hi) {
            result.push_back(node->iv);
        }
        // If point > node->iv.lo, there might be more in right subtree
        // but only if the right subtree could contain overlapping intervals.
        // We always check right if maxHi allows.
        if (node->iv.lo <= point) {
            query(node->right, point, result);
        }
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void insert(const Interval& iv) { root = insert(root, iv); }
    void erase(const Interval& iv) { root = erase(root, iv); }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        query(root, point, result);
        return result;
    }

    bool empty() const { return root == nullptr; }
};

// Helper to sort intervals for easy comparison
static std::vector<Interval> sorted(std::vector<Interval> v) {
    std::sort(v.begin(), v.end());
    return v;
}

int main() {
    // --- Empty tree ---
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
    }

    // --- Basic overlap ---
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 12});
        assert(!t.empty());

        // Point 4 overlaps [1,5] and [3,8]
        auto res = t.query(4);
        assert(sorted(res) == (std::vector<Interval>{{1, 5}, {3, 8}}));

        // Point 10 overlaps [10,12]
        res = t.query(10);
        assert(sorted(res) == (std::vector<Interval>{{10, 12}}));

        // Point 20 overlaps nothing
        res = t.query(20);
        assert(res.empty());
    }

    // --- Touching endpoints ---
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 6});
        t.insert({6, 9});

        // Point 3 overlaps [1,3] and [3,6] (closed intervals)
        auto res = t.query(3);
        assert(sorted(res) == (std::vector<Interval>{{1, 3}, {3, 6}}));

        // Point 6 overlaps [3,6] and [6,9]
        res = t.query(6);
        assert(sorted(res) == (std::vector<Interval>{{3, 6}, {6, 9}}));

        // Point 0 overlaps nothing
        res = t.query(0);
        assert(res.empty());
    }

    // --- Erase ---
    {
        IntervalTree t;
        t.insert({2, 7});
        t.insert({4, 9});
        t.insert({5, 11});

        auto res = t.query(5);
        assert(res.size() == 3);

        // Erase [2,7]
        t.erase({2, 7});
        res = t.query(5);
        assert(sorted(res) == (std::vector<Interval>{{4, 9}, {5, 11}}));

        // Erase [5,11]
        t.erase({5, 11});
        res = t.query(5);
        assert(sorted(res) == (std::vector<Interval>{{4, 9}}));

        // Erase last element
        t.erase({4, 9});
        assert(t.empty());
        res = t.query(5);
        assert(res.empty());
    }

    // --- Erase nonexistent ---
    {
        IntervalTree t;
        t.insert({1, 4});
        // Erasing something not in tree should be harmless
        t.erase({2, 5});
        auto res = t.query(3);
        assert(sorted(res) == (std::vector<Interval>{{1, 4}}));
    }

    std::cout << "All tests passed.\n";
    return 0;
}
