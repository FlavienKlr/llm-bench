#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        if (lo != o.lo) return lo < o.lo;
        return hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv;
    int max_hi;
    int size;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), max_hi(i.hi), size(1), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root_;
    static int sz(Node* n) { return n ? n->size : 0; }
    static int mx(Node* n) { return n ? n->max_hi : INT32_MIN; }

    static int update(Node* n) {
        if (!n) return INT32_MIN;
        n->size = 1 + sz(n->left) + sz(n->right);
        n->max_hi = std::max({n->iv.hi, mx(n->left), mx(n->right)});
        return n->max_hi;
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (node->iv.lo > iv.lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        update(node);
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur && cur->left) cur = cur->left;
        return cur;
    }

    Node* removeMin(Node* node) {
        if (!node->left) return node->right;
        node->left = removeMin(node->left);
        update(node);
        return node;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (node->iv == iv) {
            if (!node->left && !node->right) { delete node; return nullptr; }
            if (!node->left) { Node* r = node->right; delete node; return r; }
            if (!node->right) { Node* l = node->left; delete node; return l; }
            Node* succ = minValueNode(node->right);
            node->iv = succ->iv;
            node->right = removeMin(node->right);
            update(node);
            return node;
        }
        if (node->iv.lo <= iv.lo) {
            node->right = erase(node->right, iv);
        } else {
            node->left = erase(node->left, iv);
        }
        update(node);
        return node;
    }

    void queryHelper(Node* node, int pt, std::vector<Interval>& result) const {
        if (!node) return;
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            result.push_back(node->iv);
        if (node->left && node->left->iv.lo <= pt)
            queryHelper(node->left, pt, result);
        if (mx(node->right) >= pt)
            queryHelper(node->right, pt, result);
    }

    void free(Node* node) {
        if (!node) return;
        free(node->left);
        free(node->right);
        delete node;
    }

public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { free(root_); }

    void insert(const Interval& iv) { root_ = insert(root_, iv); }

    void erase(const Interval& iv) { root_ = erase(root_, iv); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> result;
        queryHelper(root_, pt, result);
        std::sort(result.begin(), result.end());
        return result;
    }

    bool empty() const { return root_ == nullptr; }
    int size() const { return sz(root_); }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(5).empty());

    // Basic insert and overlaps
    t.insert({1, 10});
    t.insert({2, 5});
    t.insert({6, 8});
    t.insert({10, 15});
    t.insert({20, 30});
    assert(!t.empty());
    assert(t.size() == 5);

    // Query at 3: [1,10] and [2,5] overlap
    auto res = t.query(3);
    assert(res.size() == 2);
    assert(res[0] == Interval({1, 10}));
    assert(res[1] == Interval({2, 5}));

    // Query at 7: [1,10] and [6,8] overlap
    res = t.query(7);
    assert(res.size() == 2);
    assert(res[0] == Interval({1, 10}));
    assert(res[1] == Interval({6, 8}));

    // Query at 12: only [10,15] overlaps
    res = t.query(12);
    assert(res.size() == 1);
    assert(res[0] == Interval({10, 15}));

    // Query at 10 (touching endpoints): [1,10] and [10,15]
    res = t.query(10);
    assert(res.size() == 2);
    assert(res[0] == Interval({1, 10}));
    assert(res[1] == Interval({10, 15}));

    // Query at 20 (endpoint touching): only [20,30]
    res = t.query(20);
    assert(res.size() == 1);
    assert(res[0] == Interval({20, 30}));

    // Query outside all intervals
    res = t.query(50);
    assert(res.empty());
    res = t.query(0);
    assert(res.empty());
    res = t.query(-1);
    assert(res.empty());

    // Query at 5 (touching endpoint of [2,5] and inside [1,10])
    res = t.query(5);
    assert(res.size() == 2);

    // Erase tests
    t.erase({2, 5});
    assert(t.size() == 4);
    res = t.query(3);
    assert(res.size() == 1);
    assert(res[0] == Interval({1, 10}));

    res = t.query(5);
    assert(res.size() == 1);
    assert(res[0] == Interval({1, 10}));

    t.erase({1, 10});
    assert(t.size() == 3);
    res = t.query(7);
    assert(res.size() == 1);
    assert(res[0] == Interval({6, 8}));

    t.erase({6, 8});
    assert(t.size() == 2);
    res = t.query(7);
    assert(res.empty());

    t.erase({10, 15});
    assert(t.size() == 1);
    t.erase({20, 30});
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(5).empty());
    assert(t.query(25).empty());

    // Test inserting and erasing all then reinserting
    t.insert({5, 5});
    t.insert({5, 5});
    assert(t.size() == 2);
    res = t.query(5);
    assert(res.size() == 2);
    t.erase({5, 5});
    assert(t.size() == 1);
    res = t.query(5);
    assert(res.size() == 1);
    t.erase({5, 5});
    assert(t.empty());

    // Erase nonexistent interval (should not crash)
    t.insert({1, 2});
    t.erase({3, 4});
    assert(t.size() == 1);

    std::cout << "All tests passed.\n";
    return 0;
}
