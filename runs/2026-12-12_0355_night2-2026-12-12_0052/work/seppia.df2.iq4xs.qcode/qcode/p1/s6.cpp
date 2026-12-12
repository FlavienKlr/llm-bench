#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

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
    int sz;
    Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr), sz(1) {}
};

class IntervalTree {
    Node* root;

    static int sz(Node* n) { return n ? n->sz : 0; }
    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    void pull(Node* n) {
        n->sz = 1 + sz(n->left) + sz(n->right);
        n->maxHi = std::max({n->iv.hi, maxHi(n->left), maxHi(n->right)});
    }

    Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->left = insert(n->left, iv);
        else n->right = insert(n->right, iv);
        pull(n);
        return n;
    }

    Node* minValue(Node* n) const {
        Node* cur = n;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* eraseNode(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (!(iv < n->iv) && !(n->iv < iv)) {
            // found
            if (!n->left) { auto r = n->right; delete n; return r; }
            if (!n->right) { auto l = n->left; delete n; return l; }
            Node* succ = minValue(n->right);
            n->iv = succ->iv;
            n->right = eraseNode(n->right, succ->iv);
        } else if (iv < n->iv) {
            n->left = eraseNode(n->left, iv);
        } else {
            n->right = eraseNode(n->right, iv);
        }
        if (n) pull(n);
        return n;
    }

    void query(Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (maxHi(n) < pt) return;
        if (n->iv.lo <= pt && pt <= n->iv.hi)
            out.push_back(n->iv);
        // always search left (subtree may have overlapping intervals)
        query(n->left, pt, out);
        // search right only if its min lo could still contain pt
        if (n->right && n->right->iv.lo <= pt)
            query(n->right, pt, out);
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

    void insert(const Interval& iv) { root = insert(root, iv); }

    void erase(const Interval& iv) { root = eraseNode(root, iv); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root == nullptr; }
    int size() const { return sz(root); }
};

int main() {
    // --- empty tree ---
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        assert(t.query(5).empty());
    }

    // --- basic inserts and queries ---
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});
        assert(!t.empty());
        assert(t.size() == 4);

        // point 4 overlaps [1,5] and [3,8]
        auto r = t.query(4);
        assert(r.size() == 2);
        assert(r[0] == Interval{1, 5});
        assert(r[1] == Interval{3, 8});

        // point 7 overlaps [3,8] and [6,10]
        r = t.query(7);
        assert(r.size() == 2);
        assert(r[0] == Interval{3, 8});
        assert(r[1] == Interval{6, 10});

        // point 13 overlaps [12,15]
        r = t.query(13);
        assert(r.size() == 1);
        assert(r[0] == Interval{12, 15});

        // point 20 overlaps nothing
        r = t.query(20);
        assert(r.empty());
    }

    // --- touching endpoints (closed intervals) ---
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 9});
        t.insert({9, 12});

        // point 5 overlaps both [1,5] and [5,9]
        auto r = t.query(5);
        assert(r.size() == 2);

        // point 9 overlaps [5,9] and [9,12]
        r = t.query(9);
        assert(r.size() == 2);
    }

    // --- erase ---
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});
        assert(t.size() == 4);

        t.erase({3, 8});
        assert(t.size() == 3);

        // point 4 now only overlaps [1,5]
        auto r = t.query(4);
        assert(r.size() == 1);
        assert(r[0] == Interval{1, 5});

        // point 7 overlaps [6,10] only
        r = t.query(7);
        assert(r.size() == 1);
        assert(r[0] == Interval{6, 10});

        // erase remaining
        t.erase({1, 5});
        t.erase({6, 10});
        t.erase({12, 15});
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // --- erase from empty tree (no-op) ---
    {
        IntervalTree t;
        t.erase({1, 2}); // should not crash
        assert(t.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
