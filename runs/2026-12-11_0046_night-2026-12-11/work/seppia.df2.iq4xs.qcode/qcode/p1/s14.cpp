#include <algorithm>
#include <cassert>
#include <vector>
#include <string>
#include <iostream>

struct Interval {
    int lo, hi;
};

struct Node {
    int lo, hi;
    int max_hi;
    Node *left = nullptr, *right = nullptr;
    explicit Node(const Interval &iv) : lo(iv.lo), hi(iv.hi), max_hi(iv.hi) {}
};

class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root); }
    IntervalTree(const IntervalTree &) = delete;
    IntervalTree &operator=(const IntervalTree &) = delete;

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root = insert(root, lo, hi);
    }

    bool erase(int lo, int hi) {
        assert(lo <= hi);
        bool found = false;
        root = erase(root, lo, hi, found);
        return found;
    }

    // Returns all intervals [a,b] such that the closed interval [a,b] contains point p.
    std::vector<Interval> query(int p) const {
        std::vector<Interval> result;
        query(root, p, result);
        std::sort(result.begin(), result.end(),
                  [](const Interval &a, const Interval &b) {
                      return std::tie(a.lo, a.hi) < std::tie(b.lo, b.hi);
                  });
        return result;
    }

    bool empty() const { return root == nullptr; }

private:
    Node *root = nullptr;

    static void destroy(Node *n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    static int maxHi(Node *n) { return n ? n->max_hi : INT32_MIN; }

    static void updateMax(Node *n) {
        n->max_hi = std::max({n->hi, maxHi(n->left), maxHi(n->right)});
    }

    static int height(Node *n) {
        if (!n) return 0;
        return 1 + std::max(height(n->left), height(n->right));
    }

    static int balanceFactor(Node *n) {
        return height(n->left) - height(n->right);
    }

    static Node *rotateRight(Node *y) {
        Node *x = y->left;
        y->left = x->right;
        x->right = y;
        updateMax(y);
        updateMax(x);
        return x;
    }

    static Node *rotateLeft(Node *x) {
        Node *y = x->right;
        x->right = y->left;
        y->left = x;
        updateMax(x);
        updateMax(y);
        return y;
    }

    static Node *balance(Node *n) {
        updateMax(n);
        int bf = balanceFactor(n);
        if (bf > 1) {
            if (balanceFactor(n->left) < 0) n->left = rotateLeft(n->left);
            return rotateRight(n);
        }
        if (bf < -1) {
            if (balanceFactor(n->right) > 0) n->right = rotateRight(n->right);
            return rotateLeft(n);
        }
        return n;
    }

    static Node *insert(Node *node, int lo, int hi) {
        if (!node) return new Node(Interval{lo, hi});
        if (std::tie(lo, hi) < std::tie(node->lo, node->hi))
            node->left = insert(node->left, lo, hi);
        else
            node->right = insert(node->right, lo, hi);
        return balance(node);
    }

    static Node *erase(Node *node, int lo, int hi, bool &found) {
        if (!node) return nullptr;

        if (lo == node->lo && hi == node->hi) {
            found = true;
            if (!node->left) {
                Node *r = node->right;
                delete node;
                return r;
            }
            // Find in-order successor (smallest in right subtree)
            Node *successor = node->right;
            while (successor->left) successor = successor->left;
            node->lo = successor->lo;
            node->hi = successor->hi;
            node->right = erase(node->right, successor->lo, successor->hi, found);
            return balance(node);
        }

        if (std::tie(lo, hi) < std::tie(node->lo, node->hi))
            node->left = erase(node->left, lo, hi, found);
        else
            node->right = erase(node->right, lo, hi, found);

        return balance(node);
    }

    static void query(Node *node, int p, std::vector<Interval> &result) {
        if (!node) return;
        // Prune: if the max hi in this subtree is less than p, no overlap possible
        if (node->max_hi < p) return;
        // Check left subtree first (ordered results)
        query(node->left, p, result);
        // Check current node: interval [node->lo, node->hi] contains p iff lo<=p<=hi
        if (node->lo <= p && p <= node->hi)
            result.push_back(Interval{node->lo, node->hi});
        // Only go right if node->lo <= p (all intervals in right subtree have lo >= node->lo,
        // but we still need to check; we can prune if node->lo > p? No, that's not valid for
        // overlap detection since right subtree intervals have lo >= node->lo > p means they
        // cannot contain p... wait, that IS valid.)
        if (node->lo <= p)
            query(node->right, p, result);
    }
};

int main() {
    // --- Empty tree ---
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(!t.erase(1, 5)); // erase from empty
        std::cout << "empty tree: OK\n";
    }

    // --- Basic insert and query ---
    {
        IntervalTree t;
        t.insert(16, 21);
        t.insert(5, 9);
        t.insert(10, 15);
        t.insert(17, 19);

        assert(!t.empty());

        // Point 10: overlaps [5,9]? No. [10,15]? Yes. [16,21]? No. [17,19]? No.
        auto r = t.query(10);
        assert(r.size() == 1);
        assert(r[0].lo == 10 && r[0].hi == 15);

        // Point 18: overlaps [16,21] and [17,19]
        r = t.query(18);
        assert(r.size() == 2);
        assert((Interval{16, 21}) == r[0]);
        assert((Interval{17, 19}) == r[1]);

        std::cout << "basic query: OK\n";
    }

    // --- Touching endpoints (closed intervals) ---
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);

        // Point 5 is on the boundary of [1,5] and [5,10]
        auto r = t.query(5);
        assert(r.size() == 2);

        // Point 10 is on boundary of [5,10] and [10,15]
        r = t.query(10);
        assert(r.size() == 2);

        // Point 0 — nothing
        r = t.query(0);
        assert(r.empty());

        // Point 15 — boundary
        r = t.query(15);
        assert(r.size() == 1);

        std::cout << "touching endpoints: OK\n";
    }

    // --- Erase ---
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 12);
        t.insert(8, 20);
        t.insert(15, 25);

        auto r = t.query(9);
        // [1,10], [5,12], [8,20] all contain 9
        assert(r.size() == 3);

        assert(t.erase(5, 12));

        r = t.query(9);
        // [1,10], [8,20] remain
        assert(r.size() == 2);

        assert(t.erase(1, 10));
        r = t.query(9);
        assert(r.size() == 1);
        assert(r[0].lo == 8);

        // Erase non-existent
        assert(!t.erase(1, 10));

        assert(t.erase(8, 20));
        assert(t.erase(15, 25));
        assert(t.empty());

        std::cout << "erase: OK\n";
    }

    // --- Duplicate intervals ---
    {
        IntervalTree t;
        t.insert(3, 7);
        t.insert(3, 7);
        // Only one unique node with (3,7) due to BST keyed by (lo,hi)
        // Actually, the second insert goes right and creates another node
        // Both have same (lo,hi). Let's check query:
        auto r = t.query(5);
        assert(r.size() == 2);
        assert(t.erase(3, 7)); // erases one
        r = t.query(5);
        assert(r.size() == 1);
        std::cout << "duplicates: OK\n";
    }

    // --- Larger stress with many intervals ---
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i)
            t.insert(i, i + 10);

        for (int p = 0; p <= 49; ++p) {
            auto r = t.query(p);
            // Intervals containing p: i <= p <= i+10 => p-10 <= i <= p, with 0<=i<50
            int expected = std::min(p, 49) - std::max(p - 10, 0) + 1;
            assert((int)r.size() == expected);
        }
        std::cout << "stress: OK\n";
    }

    std::cout << "All tests passed!\n";
    return 0;
}
