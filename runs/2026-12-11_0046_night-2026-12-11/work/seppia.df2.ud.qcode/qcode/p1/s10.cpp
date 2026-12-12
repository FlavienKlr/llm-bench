#include <cassert>
#include <algorithm>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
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
    static int maxHi(const Node* n) { return n ? n->maxHi : -1; }

    static void updateMax(Node* n) {
        n->maxHi = n->iv.hi;
        if (n->left)  n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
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

    Node* removeMin(Node* node) {
        if (!node->left) { auto* r = node->right; delete node; return r; }
        node->left = removeMin(node->left);
        updateMax(node);
        return node;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (node->iv.lo == iv.lo && node->iv.hi == iv.hi) {
            if (!node->left) { auto* r = node->right; delete node; return r; }
            Node* succ = minNode(node->right);
            node->iv = succ->iv;
            node->right = removeMin(node->right);
            updateMax(node);
            return node;
        }
        if (iv < node->iv) {
            node->left = erase(node->left, iv);
        } else {
            node->right = erase(node->right, iv);
        }
        if (node) updateMax(node);
        return node;
    }

    void query(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (maxHi(node) < pt) return;
        if (node->iv.lo <= pt && pt <= node->iv.hi) out.push_back(node->iv);
        if (node->left && node->left->iv.lo <= pt) query(node->left, pt, out);
        query(node->right, pt, out);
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
    void erase(const Interval& iv)  { root = erase(root, iv); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root, pt, out);
        std::sort(out.begin(), out.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
        });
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

    // Basic overlap
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 8});
        t.insert({6, 10});
        t.insert({12, 15});
        assert(!t.empty());

        auto r0 = t.query(0);
        assert(r0.empty());

        auto r1 = t.query(1);
        assert(r1.size() == 1 && r1[0].lo == 1 && r1[0].hi == 5);

        auto r3 = t.query(3);
        assert(r3.size() == 2);

        auto r5 = t.query(5);
        assert(r5.size() == 2); // [1,5] and [2,8]

        auto r6 = t.query(6);
        assert(r6.size() == 2); // [2,8] and [6,10]

        auto r11 = t.query(11);
        assert(r11.empty());

        auto r15 = t.query(15);
        assert(r15.size() == 1 && r15[0].lo == 12);
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 7});

        auto r3 = t.query(3);
        assert(r3.size() == 2); // [1,3] and [3,5] touch at 3

        auto r5 = t.query(5);
        assert(r5.size() == 2); // [3,5] and [5,7] touch at 5

        auto r4 = t.query(4);
        assert(r4.size() == 1 && r4[0].lo == 3 && r4[0].hi == 5);
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 8});
        t.insert({6, 10});
        t.insert({12, 15});

        t.erase({2, 8});
        auto r3 = t.query(3);
        assert(r3.size() == 1 && r3[0].lo == 1 && r3[0].hi == 5);

        t.erase({1, 5});
        auto r3b = t.query(3);
        assert(r3b.empty());

        auto r6 = t.query(6);
        assert(r6.size() == 1 && r6[0].lo == 6 && r6[0].hi == 10);

        t.erase({6, 10});
        t.erase({12, 15});
        assert(t.empty());
        assert(t.query(0).empty());
    }

    // Single element tree
    {
        IntervalTree t;
        t.insert({4, 4});
        auto r4 = t.query(4);
        assert(r4.size() == 1 && r4[0].lo == 4 && r4[0].hi == 4);
        assert(t.query(3).empty());
        assert(t.query(5).empty());
        t.erase({4, 4});
        assert(t.empty());
    }

    // Duplicate intervals
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({1, 5});
        auto r = t.query(2);
        assert(r.size() == 2);
        t.erase({1, 5});
        assert(t.query(2).size() == 1);
    }

    return 0;
}
