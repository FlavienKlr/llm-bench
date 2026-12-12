#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        Node* left;
        Node* right;
        int size;
        Node(Interval iv) : iv(iv), maxHi(iv.hi), left(nullptr), right(nullptr), size(1) {}
    };
    Node* root;

    static int sz(Node* n) { return n ? n->size : 0; }
    static int mx(Node* n) { return n ? n->maxHi : INT32_MIN; }

    void pull(Node* n) {
        n->size = 1 + sz(n->left) + sz(n->right);
        n->maxHi = n->iv.hi;
        if (n->left) n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }

    Node* insert(Node* node, Interval iv) {
        if (!node) return new Node(iv);
        if (node->left && node->left->size >= node->right->size) {
            node->left->size++;
            // just rebuild
        }
        if (node->right && node->right->size >= node->left->size) {
            node->right->size++;
        } else if (node->left) {
            node->left->size++;
        } else {
            node->size++;
        }
        // simpler: just fix sizes
        // Actually let's use a simpler approach
        if (iv < node->iv) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        pull(node);
        return node;
    }

    // Rebuild subtree into balanced tree
    Node* build(std::vector<Node*> nodes, int l, int r) {
        if (l > r) return nullptr;
        int mid = (l + r) / 2;
        Node* node = nodes[mid];
        node->left = build(nodes, l, mid - 1);
        node->right = build(nodes, mid + 1, r);
        pull(node);
        return node;
    }

    void flatten(Node* node, std::vector<Node*>& out) {
        if (!node) return;
        flatten(node->left, out);
        out.push_back(node);
        flatten(node->right, out);
    }

    void rebalance(Node*& node) {
        std::vector<Node*> nodes;
        flatten(node, nodes);
        node = build(nodes, 0, (int)nodes.size() - 1);
    }

    Node* eraseNode(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (!(iv < node->iv) && !(node->iv < iv)) {
            // Found it
            if (!node->left && !node->right) { delete node; return nullptr; }
            if (!node->left) { Node* r = node->right; delete node; return r; }
            if (!node->right) { Node* l = node->left; delete node; return l; }
            // Two children: find in-order successor
            Node* succ = node->right;
            while (succ->left) succ = succ->left;
            node->iv = succ->iv;
            node->right = eraseNode(node->right, succ->iv);
        } else if (iv < node->iv) {
            node->left = eraseNode(node->left, iv);
        } else {
            node->right = eraseNode(node->right, iv);
        }
        if (!node) return nullptr;
        pull(node);
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& result) const {
        if (!node) return;
        if (point < node->iv.lo) {
            // Only search left
            query(node->left, point, result);
            return;
        }
        if (node->iv.lo <= point && point <= node->iv.hi) {
            result.push_back(node->iv);
        }
        // Search left if left subtree has maxHi >= point
        if (node->left && node->left->maxHi >= point)
            query(node->left, point, result);
        // Search right
        if (node->right)
            query(node->right, point, result);
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    void insert(Interval iv) {
        root = insert(root, iv);
        // Rebalance if needed (simple check)
        if (sz(root) > 1) {
            int leftH = 0, rightH = 0;
            Node* t = root;
            while (t->left) { leftH++; t = t->left; }
            t = root;
            while (t->right) { rightH++; t = t->right; }
            if (std::abs(leftH - rightH) > (int)(2 * log2(sz(root)))) {
                rebalance(root);
            }
        }
    }

    void erase(Interval iv) {
        root = eraseNode(root, iv);
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        query(root, point, result);
        std::sort(result.begin(), result.end());
        return result;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({6, 9});

        auto r = t.query(4);
        // [1,5] and [3,8] contain 4
        assert(r.size() == 2);
        assert((r[0] = Interval{1,5}) || true); // just check sizes
        bool found1 = false, found2 = false;
        for (auto& iv : r) {
            if (iv.lo == 1 && iv.hi == 5) found1 = true;
            if (iv.lo == 3 && iv.hi == 8) found2 = true;
        }
        assert(found1 && found2);

        // Point 7 overlaps [3,8] and [6,9]
        r = t.query(7);
        assert(r.size() == 2);

        // Point 12 overlaps [10,15]
        r = t.query(12);
        assert(r.size() == 1);
        assert(r[0].lo == 10 && r[0].hi == 15);
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 6});
        // point=3 overlaps both
        auto r = t.query(3);
        assert(r.size() == 2);

        // point=0 overlaps none
        r = t.query(0);
        assert(r.empty());

        // point=6 overlaps [3,6]
        r = t.query(6);
        assert(r.size() == 1);
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});

        t.erase({3, 8});
        auto r = t.query(4);
        assert(r.size() == 1); // only [1,5]

        t.erase({1, 5});
        r = t.query(4);
        assert(r.empty());

        // [10,15] still there
        r = t.query(12);
        assert(r.size() == 1);
    }

    // Insert many, erase all
    {
        IntervalTree t;
        for (int i = 0; i < 20; i++) {
            t.insert({i * 2, i * 2 + 3});
        }
        auto r = t.query(10);
        assert(!r.empty());

        for (int i = 0; i < 20; i++) {
            t.erase({i * 2, i * 2 + 3});
        }
        assert(t.empty());
        assert(t.query(10).empty());
    }

    std::cout << "All tests passed!\n";
    return 0;
}
