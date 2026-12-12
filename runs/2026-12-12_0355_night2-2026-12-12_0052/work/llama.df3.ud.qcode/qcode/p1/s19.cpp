#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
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
    Node* root_;
    int maxVal(Node* n) const { return n ? n->maxHi : INT32_MIN(); }
    void pull(Node* n) {
        n->maxHi = n->iv.hi;
        if (n->left) n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }
    static Node* rotateRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        pull(y); pull(x);
        return x;
    }
    static Node* rotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        pull(x); pull(y);
        return y;
    }
    int height(Node* n) const { return n ? 1 + std::max(height(n->left), height(n->right)) : 0; }
    Node* balance(Node* n) {
        pull(n);
        int bf = height(n->left) - height(n->right);
        if (bf > 1 && height(n->left->left) >= height(n->left->right))
            return rotateRight(n);
        if (bf > 1) { n->left = rotateLeft(n->left); return rotateRight(n); }
        if (bf < -1 && height(n->right->right) >= height(n->right->left))
            return rotateLeft(n);
        if (bf < -1) { n->right = rotateRight(n->right); return rotateLeft(n); }
        return n;
    }
    Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (n->maxHi < iv.lo) return n;
        if (iv.lo <= n->iv.lo) n->left = insert(n->left, iv);
        else n->right = insert(n->right, iv);
        return balance(n);
    }
    Node* insertPub(Node* n, const Interval& iv) { return insert(n, iv); }
    Node* minNode(Node* n) const { while (n->left) n = n->left; return n; }
    Node* eraseNode(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (n->iv == iv && n->left == nullptr && n->right == nullptr) { delete n; return nullptr; }
        if (iv.lo <= n->iv.lo) n->left = eraseNode(n->left, iv);
        else n->right = eraseNode(n->right, iv);
        return balance(n);
    }
    // find one interval containing point, return pointer or nullptr
    Node* findContaining(Node* n, int pt) const {
        if (!n || n->maxHi < pt) return nullptr;
        if (n->iv.lo <= pt && pt <= n->iv.hi) return n;
        Node* res = findContaining(n->left, pt);
        if (res) return res;
        return findContaining(n->right, pt);
    }
    // collect all intervals overlapping a point
    void query(Node* n, int pt, std::vector<Interval>& out) const {
        if (!n || n->maxHi < pt) return;
        if (n->iv.lo <= pt && pt <= n->iv.hi) out.push_back(n->iv);
        // explore left if it could contain overlapping intervals
        if (n->left && n->left->maxHi >= pt) query(n->left, pt, out);
        // if we came from a node where iv.lo <= pt, right subtree could also have overlaps
        // we always explore right if maxHi >= pt
        if (n->right && n->right->maxHi >= pt) query(n->right, pt, out);
    }
    void destroy(Node* n) { if (n) { destroy(n->left); destroy(n->right); delete n; } }

public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insertPub(root_, iv); }

    bool erase(const Interval& iv) {
        if (findContaining(root_, iv.lo) == nullptr && !hasExact(root_, iv)) return false;
        Node* orig = root_;
        root_ = eraseNode(root_, iv);
        return true;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root_, pt, out);
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    }

    bool empty() const { return root_ == nullptr; }
    int size() const { return countNodes(root_); }
    static int countNodes(Node* n) { return n ? 1 + countNodes(n->left) + countNodes(n->right) : 0; }

private:
    bool hasExact(Node* n, const Interval& iv) const {
        if (!n) return false;
        if (n->iv == iv) return true;
        return hasExact(n->left, iv) || hasExact(n->right, iv);
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        assert(t.query(5).empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 8});
        t.insert({6, 10});
        t.insert({12, 15});
        assert(!t.empty());
        assert(t.size() == 4);

        // point 0: no overlap
        assert(t.query(0).empty());

        // point 3: [1,5] and [2,8]
        auto q = t.query(3);
        assert(q.size() == 2);
        assert((q[0] == Interval{1,5}) && (q[1] == Interval{2,8}));

        // point 7: [2,8] and [6,10]
        q = t.query(7);
        assert(q.size() == 2);
        assert((q[0] == Interval{2,8}) && (q[1] == Interval{6,10}));

        // point 13: [12,15]
        q = t.query(13);
        assert(q.size() == 1);
        assert(q[0] == Interval{12,15});

        // point 11: no overlap
        assert(t.query(11).empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 6});
        t.insert({6, 9});

        // point 3: both [1,3] and [3,6] overlap
        auto q = t.query(3);
        assert(q.size() == 2);

        // point 6: [3,6] and [6,9]
        q = t.query(6);
        assert(q.size() == 2);

        // point 1: [1,3]
        q = t.query(1);
        assert(q.size() == 1);

        // point 0: none
        assert(t.query(0).empty());

        // point 10: none
        assert(t.query(10).empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 8});
        t.insert({6, 10});

        auto q = t.query(4);
        assert(q.size() == 2); // [1,5] and [2,8]

        t.erase({2, 8});
        assert(t.size() == 2);

        q = t.query(4);
        assert(q.size() == 1);
        assert(q[0] == Interval{1, 5});

        q = t.query(7);
        assert(q.size() == 1);
        assert(q[0] == Interval{6, 10});

        // erase nonexistent
        t.erase({100, 200});
        assert(t.size() == 2);

        t.erase({1, 5});
        t.erase({6, 10});
        assert(t.size() == 0);
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Duplicate intervals
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({1, 5});
        t.insert({1, 5});
        assert(t.size() == 3);
        auto q = t.query(3);
        // query returns unique intervals
        assert(q.size() == 1);
        assert(q[0] == Interval{1, 5});

        t.erase({1, 5});
        assert(t.size() == 2);
        q = t.query(3);
        assert(q.size() == 1);

        t.erase({1, 5});
        t.erase({1, 5});
        assert(t.size() == 0);
        assert(t.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
