#include <algorithm>
#include <cassert>
#include <iostream>
#include <optional>
#include <vector>

struct IntervalTree {
    struct Interval {
        int lo, hi;
        bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    };

    struct Node {
        Interval iv;
        int maxEnd;
        Node* left = nullptr;
        Node* right = nullptr;
        Node(Interval iv) : iv(iv), maxEnd(iv.hi) {}
    };

    Node* root = nullptr;
    size_t sz = 0;

    static void pull(Node* n) {
        n->maxEnd = n->iv.hi;
        if (n->left) n->maxEnd = std::max(n->maxEnd, n->left->maxEnd);
        if (n->right) n->maxEnd = std::max(n->maxEnd, n->right->maxEnd);
    }

    Node* insert(Node* node, Interval iv) {
        if (!node) { sz++; return new Node(iv); }
        if (iv.lo <= node->iv.lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxEnd = std::max(node->maxEnd, iv.hi);
        return node;
    }

    Node* minValueNode(Node* node) {
        while (node->left) node = node->left;
        return node;
    }

    Node* erase(Node* node, Interval iv) {
        if (!node) return nullptr;
        if (iv.lo < node->iv.lo) {
            node->left = erase(node->left, iv);
        } else if (iv.lo > node->iv.lo) {
            node->right = erase(node->right, iv);
        } else {
            // Found node with matching lo; check hi
            if (iv.hi != node->iv.hi) {
                // Multiple intervals with same lo but different hi
                // Search both subtrees
                Node* lres = erase(node->left, iv);
                Node* rres = erase(node->right, iv);
                if (!lres) node->left = nullptr;
                if (!rres) node->right = nullptr;
                pull(node);
                return node;
            }
            sz--;
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto l = node->left; delete node; return l; }
            Node* succ = minValueNode(node->right);
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        }
        pull(node);
        return node;
    }

    void query(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        if (node->left && node->left->maxEnd >= pt)
            query(node->left, pt, out);
        if (node->right && node->iv.lo <= pt)
            query(node->right, pt, out);
    }

    void insert(Interval iv) { root = insert(root, iv); }
    void erase(Interval iv) { root = erase(root, iv); }
    std::vector<Interval> query(int pt) { std::vector<Interval> r; query(root, pt, r); return r; }
    size_t size() const { return sz; }
    bool empty() const { return sz == 0; }

    void clear(Node* n) { if (n) { clear(n->left); clear(n->right); delete n; } }
    ~IntervalTree() { clear(root); }
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
};

int main() {
    IntervalTree t;

    // Empty tree
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(5).empty());

    // Basic insert and query
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({6, 10});
    t.insert({12, 15});
    t.insert({0, 1});

    // Point 0 overlaps [1,5] (endpoint touch) and [0,1]
    {
        auto res = t.query(0);
        bool found_0_1 = false, found_1_5 = false;
        for (auto& iv : res) {
            if (iv == IntervalTree::Interval{0, 1}) found_0_1 = true;
            if (iv == IntervalTree::Interval{1, 5}) found_1_5 = true;
        }
        assert(found_0_1);
        assert(found_1_5);
    }

    // Point 3 overlaps [1,5] and [3,8]
    {
        auto res = t.query(3);
        bool found_1_5 = false, found_3_8 = false;
        for (auto& iv : res) {
            if (iv == IntervalTree::Interval{1, 5}) found_1_5 = true;
            if (iv == IntervalTree::Interval{3, 8}) found_3_8 = true;
        }
        assert(found_1_5);
        assert(found_3_8);
    }

    // Point 6 overlaps [3,8] and [6,10]
    {
        auto res = t.query(6);
        bool found_3_8 = false, found_6_10 = false;
        for (auto& iv : res) {
            if (iv == IntervalTree::Interval{3, 8}) found_3_8 = true;
            if (iv == IntervalTree::Interval{6, 10}) found_6_10 = true;
        }
        assert(found_3_8);
        assert(found_6_10);
    }

    // Point 11 overlaps nothing
    assert(t.query(11).empty());

    // Point 15 overlaps [12,15] (endpoint touch)
    {
        auto res = t.query(15);
        bool found = false;
        for (auto& iv : res)
            if (iv == IntervalTree::Interval{12, 15}) found = true;
        assert(found);
    }

    // Erase
    t.erase({3, 8});
    assert(t.size() == 4);
    {
        auto res = t.query(3);
        bool found_3_8 = false;
        for (auto& iv : res)
            if (iv == IntervalTree::Interval{3, 8}) found_3_8 = true;
        assert(!found_3_8);
    }

    // Erase another
    t.erase({6, 10});
    assert(t.size() == 3);

    // Point 7 now overlaps only [1,5]? No. [1,5] hi=5 < 7. Should be empty near 7.
    // Actually [1,5] doesn't cover 7, [0,1] doesn't cover 7, [12,15] doesn't cover 7.
    assert(t.query(7).empty());

    // Insert into empty tree
    IntervalTree t2;
    t2.insert({42, 99});
    assert(t2.size() == 1);
    auto r2 = t2.query(50);
    assert(r2.size() == 1);
    assert(r2[0] == IntervalTree::Interval{42, 99});

    // Erase the only element
    t2.erase({42, 99});
    assert(t2.empty());
    assert(t2.query(50).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
