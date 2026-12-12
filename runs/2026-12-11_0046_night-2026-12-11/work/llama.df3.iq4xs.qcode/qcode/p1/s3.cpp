#include <algorithm>
#include <cassert>
#include <iostream>
#include <optional>
#include <vector>

struct Interval {
    long lo, hi;
    bool operator<(Interval const& o) const {
        if (lo != o.lo) return lo < o.lo;
        return hi < o.hi;
    }
};

class IntervalTree {
    struct Node {
        Interval iv;
        long maxHi;
        Node* left;
        Node* right;
        int sz;
        Node(Interval iv)
            : iv(iv), maxHi(iv.hi), left(nullptr), right(nullptr), sz(1) {}
    };
    Node* root_ = nullptr;

    static int sz(Node* n) { return n ? n->sz : 0; }
    static long mx(Node* n) { return n ? n->maxHi : -1e18; }

    static void pull(Node* n) {
        n->sz = 1 + sz(n->left) + sz(n->right);
        n->maxHi = n->iv.hi;
        if (n->left) n->maxHi = std::max(n->maxHi, mx(n->left));
        if (n->right) n->maxHi = std::max(n->maxHi, mx(n->right));
    }

    Node* rotateRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        pull(y);
        pull(x);
        return x;
    }

    Node* rotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        pull(x);
        pull(y);
        return y;
    }

    int balanceFactor(Node* n) {
        return n ? sz(n->left) - sz(n->right) : 0;
    }

    Node* balance(Node* n) {
        pull(n);
        int bf = balanceFactor(n);
        if (bf > 1 && balanceFactor(n->left) >= 0)
            return rotateRight(n);
        if (bf > 1 && balanceFactor(n->left) < 0) {
            n->left = rotateLeft(n->left);
            return rotateRight(n);
        }
        if (bf < -1 && balanceFactor(n->right) <= 0)
            return rotateLeft(n);
        if (bf < -1 && balanceFactor(n->right) > 0) {
            n->right = rotateRight(n->right);
            return rotateLeft(n);
        }
        return n;
    }

    Node* insert(Node* node, Interval iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv)
            node->left = insert(node->left, iv);
        else
            node->right = insert(node->right, iv);
        return balance(node);
    }

    Node* minValueNode(Node* n) {
        while (n->left) n = n->left;
        return n;
    }

    Node* erase(Node* node, Interval iv) {
        if (!node) return nullptr;
        if (!(iv < node->iv) && !(node->iv < iv)) {
            if (!node->left) {
                auto* r = node->right;
                delete node;
                return r;
            }
            Node* succ = minValueNode(node->right);
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        } else if (iv < node->iv) {
            node->left = erase(node->left, iv);
        } else {
            node->right = erase(node->right, iv);
        }
        return balance(node);
    }

    void query(Node* node, long pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        if (node->left && mx(node->left) >= pt)
            query(node->left, pt, out);
        if (!node->right || node->right->iv.lo <= pt)
            query(node->right, pt, out);
    }

    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }

public:
    ~IntervalTree() { clear(root_); }

    void insert(Interval iv) { root_ = insert(root_, iv); }

    void erase(Interval iv) { root_ = erase(root_, iv); }

    std::vector<Interval> query(long pt) const {
        std::vector<Interval> out;
        query(root_, pt, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }

    int size() const { return sz(root_); }

    static bool overlaps(Interval a, long pt) {
        return a.lo <= pt && pt <= a.hi;
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({3, 7});
        t.insert({15, 20});
        t.insert({5, 25});
        assert(!t.empty());
        assert(t.size() == 4);

        // point 6 overlaps [1,10],[3,7],[5,25]
        auto res = t.query(6);
        assert(res.size() == 3);

        // point 20 overlaps [15,20],[5,25]
        res = t.query(20);
        assert(res.size() == 2);
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});
        // point 5 touches both intervals (inclusive endpoints)
        auto res = t.query(5);
        assert(res.size() == 2);

        // point 0: no overlap
        res = t.query(0);
        assert(res.size() == 0);

        // point 10: overlaps [5,10]
        res = t.query(10);
        assert(res.size() == 1);

        // point 1: overlaps [1,5]
        res = t.query(1);
        assert(res.size() == 1);
    }

    // Erase
    {
        IntervalTree t;
        t.insert({2, 8});
        t.insert({4, 12});
        t.insert({10, 15});
        t.insert({6, 9});

        auto res = t.query(7);
        assert(res.size() == 3); // [2,8],[4,12],[6,9]

        t.erase({4, 12});
        assert(t.size() == 3);

        res = t.query(7);
        assert(res.size() == 2); // [2,8],[6,9]

        t.erase({2, 8});
        res = t.query(7);
        assert(res.size() == 1); // [6,9]

        t.erase({10, 15});
        res = t.query(7);
        assert(res.size() == 1);

        t.erase({6, 9});
        assert(t.empty());
        res = t.query(7);
        assert(res.empty());
    }

    // Non-overlapping intervals, point beyond all
    {
        IntervalTree t;
        t.insert({100, 200});
        t.insert({300, 400});
        auto res = t.query(250);
        assert(res.empty());
        res = t.query(150);
        assert(res.size() == 1);
        res = t.query(350);
        assert(res.size() == 1);
    }

    std::cout << "All tests passed.\n";
}
