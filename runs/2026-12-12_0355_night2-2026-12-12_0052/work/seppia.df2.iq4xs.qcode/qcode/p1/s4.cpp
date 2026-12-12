#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct Interval {
    long lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

class IntervalTree {
    struct Node {
        Interval iv;
        long maxHi;
        Node* left;
        Node* right;
        Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };

    long maxHi(Node* n) { return n ? n->maxHi : LONG_MIN; }
    void pull(Node* n) {
        n->maxHi = std::max({n->iv.hi, maxHi(n->left), maxHi(n->right)});
    }

    Node* rotateRight(Node* y) {
        Node* x = y->left;
        Node* t = x->right;
        x->right = y;
        y->left = t;
        pull(y);
        pull(x);
        return x;
    }

    Node* rotateLeft(Node* x) {
        Node* y = x->right;
        Node* t = y->left;
        y->left = x;
        x->right = t;
        pull(x);
        pull(y);
        return y;
    }

    int getBalance(Node* n) {
        if (!n) return 0;
        int h = [](Node* x) -> int { return x ? 1 + std::max(getBalance(x->left), getBalance(x->right)) : 0; };
        return h(n->left) - h(n->right);
    }

    Node* balance(Node* n) {
        pull(n);
        int b = getBalance(n);
        if (b > 1) {
            if (getBalance(n->left) < 0) n->left = rotateLeft(n->left);
            return rotateRight(n);
        }
        if (b < -1) {
            if (getBalance(n->right) > 0) n->right = rotateRight(n->right);
            return rotateLeft(n);
        }
        return n;
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (node->iv < iv) node->right = insert(node->right, iv);
        else node->left = insert(node->left, iv);
        return balance(node);
    }

    void collectOverlapping(Node* node, long pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        if (node->left && maxHi(node->left) >= pt)
            collectOverlapping(node->left, pt, out);
        if (node->right && node->iv.lo <= pt)
            collectOverlapping(node->right, pt, out);
    }

    bool erase(Node*& node, const Interval& iv) {
        if (!node) return false;
        if (!(iv < Interval{node->iv.lo, node->iv.hi}) && !(Interval{node->iv.lo, node->iv.hi} < iv)) {
            if (!node->left && !node->right) { delete node; node = nullptr; return true; }
            if (!node->left) { Node* tmp = node->right; delete node; node = tmp; return true; }
            if (!node->right) { Node* tmp = node->left; delete node; node = tmp; return true; }
            Node* succ = node->left;
            while (succ->right) succ = succ->right;
            node->iv = succ->iv;
            return erase(node->left, node->iv);
        }
        if (!(iv < node->iv)) return erase(node->right, iv);
        else return erase(node->left, iv);
    }

    Node* root;
    void destroy(Node* n) { if (n) { destroy(n->left); destroy(n->right); delete n; } }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root = insert(root, iv); }

    bool erase(const Interval& iv) {
        if (erase(root, iv)) { if (root) pull(root); return true; }
        return false;
    }

    std::vector<Interval> query(long pt) const {
        std::vector<Interval> out;
        collectOverlapping(root, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
    }

    // Basic overlap tests
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 8});
        t.insert({6, 10});
        t.insert({12, 15});

        // Point 3 overlaps [1,5] and [2,8]
        auto r = t.query(3);
        assert(r.size() == 2);
        assert((r[0] == Interval{1,5} && r[1] == Interval{2,8}));

        // Point 6 overlaps [2,8] and [6,10]
        r = t.query(6);
        assert(r.size() == 2);
        assert((r[0] == Interval{2,8} && r[1] == Interval{6,10}));

        // Point 12 overlaps only [12,15]
        r = t.query(12);
        assert(r.size() == 1);
        assert(r[0] == Interval{12,15});

        // Point 0 overlaps nothing
        r = t.query(0);
        assert(r.empty());

        // Point 11 overlaps nothing
        r = t.query(11);
        assert(r.empty());
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});
        t.insert({10, 20});

        // Point 5 touches both [1,5] and [5,10]
        auto r = t.query(5);
        assert(r.size() == 2);

        // Point 10 touches [5,10] and [10,20]
        r = t.query(10);
        assert(r.size() == 2);

        // Point 1 is endpoint of [1,5]
        r = t.query(1);
        assert(r.size() == 1);
        assert(r[0] == Interval{1,5});
    }

    // Insert and erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 7});
        t.insert({8, 12});
        t.insert({10, 14});

        assert(t.query(4).size() == 2); // [1,5],[3,7]
        assert(t.query(11).size() == 2); // [8,12],[10,14]

        // Erase [3,7]
        assert(t.erase({3, 7}));
        assert(t.query(4).size() == 1); // only [1,5]

        // Erase [10,14]
        assert(t.erase({10, 14}));
        assert(t.query(11).size() == 1); // only [8,12]

        // Erase non-existent
        assert(!t.erase({100, 200}));

        // Erase remaining
        assert(t.erase({1, 5}));
        assert(t.erase({8, 12}));

        // Now empty
        assert(t.query(0).empty());
        assert(t.query(5).empty());
        assert(t.query(11).empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
