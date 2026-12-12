#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        return lo < o.lo || (lo == o.lo && hi < o.hi);
    }
};

struct Node {
    Interval iv;
    int maxHi;
    Node* left;
    Node* right;
    Node(const Interval& i)
        : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;

    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    void pull(Node* n) {
        n->maxHi = std::max({n->iv.hi, maxHi(n->left), maxHi(n->right)});
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv)
            node->left = insert(node->left, iv);
        else
            node->right = insert(node->right, iv);
        pull(node);
        return node;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (!(iv < node->iv) && !(node->iv < iv)) {
            if (!node->left) {
                auto r = node->right;
                delete node;
                return r;
            }
            if (!node->right) {
                auto l = node->left;
                delete node;
                return l;
            }
            // find in-order successor (min of right subtree)
            Node* succ = node->right;
            while (succ->left) succ = succ->left;
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        } else if (iv < node->iv) {
            node->left = erase(node->left, iv);
        } else {
            node->right = erase(node->right, iv);
        }
        if (node) pull(node);
        return node;
    }

    void queryNode(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxHi < pt) return;
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        // always go left if left subtree could have answers
        if (node->left)
            queryNode(node->left, pt, out);
        // go right: iv.lo of right subtree could still be <= pt
        if (node->right && node->right->iv.lo <= pt)
            queryNode(node->right, pt, out);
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
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root = insert(root, iv); }

    bool erase(const Interval& iv) {
        // check existence
        Node* cur = root;
        while (cur) {
            if (!(iv < cur->iv) && !(cur->iv < iv)) break;
            cur = (iv < cur->iv) ? cur->left : cur->right;
        }
        if (!cur) return false;
        root = erase(root, iv);
        return true;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        queryNode(root, pt, out);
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
        auto res = t.query(0);
        assert(res.empty());
        assert(!t.erase({1, 5}));
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({2, 5});
        t.insert({6, 8});
        t.insert({12, 20});

        auto r = t.query(3);
        // [1,10] and [2,5] overlap point 3
        assert(r.size() == 2);
        assert((r[0] = Interval{1, 10}));
        assert((r[1] = Interval{2, 5}));

        // point 8: [1,10] and [6,8]
        r = t.query(8);
        assert(r.size() == 2);

        // point 11: nothing
        r = t.query(11);
        assert(r.size() == 0);

        // point 15: [12,20]
        r = t.query(15);
        assert(r.size() == 1);
        assert(r[0].lo == 12 && r[0].hi == 20);
    }

    // Touching endpoints (inclusive: [a,b] contains pt if a <= pt <= b)
    {
        IntervalTree t;
        t.insert({5, 10});
        t.insert({10, 15});
        t.insert({15, 20});

        // pt=5: only [5,10]
        auto r = t.query(5);
        assert(r.size() == 1);
        assert(r[0].lo == 5 && r[0].hi == 10);

        // pt=10: [5,10] and [10,15]
        r = t.query(10);
        assert(r.size() == 2);

        // pt=15: [10,15] and [15,20]
        r = t.query(15);
        assert(r.size() == 2);

        // pt=20: [15,20]
        r = t.query(20);
        assert(r.size() == 1);
        assert(r[0].lo == 15 && r[0].hi == 20);

        // pt=4: none
        r = t.query(4);
        assert(r.size() == 0);

        // pt=21: none
        r = t.query(21);
        assert(r.size() == 0);
    }

    // Single-point intervals
    {
        IntervalTree t;
        t.insert({7, 7});
        t.insert({3, 3});
        t.insert({7, 7});  // duplicate

        auto r = t.query(7);
        assert(r.size() == 2);
        r = t.query(3);
        assert(r.size() == 1);
        r = t.query(5);
        assert(r.size() == 0);
    }

    // Erase tests
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({2, 5});
        t.insert({6, 8});
        t.insert({12, 20});

        // Erase existing
        assert(t.erase({6, 8}));
        auto r = t.query(7);
        assert(r.size() == 1);
        assert(r[0].lo == 1 && r[0].hi == 10);

        // Erase non-existing
        assert(!t.erase({6, 8}));

        // Erase from middle
        assert(t.erase({1, 10}));
        r = t.query(1);
        assert(r.size() == 1);
        assert(r[0].lo == 2 && r[0].hi == 5);

        // Erase remaining
        assert(t.erase({2, 5}));
        assert(t.erase({12, 20}));
        assert(t.empty());

        // Query on now-empty tree
        r = t.query(5);
        assert(r.size() == 0);
    }

    // Erase root and re-query
    {
        IntervalTree t;
        for (int i = 0; i < 5; ++i) t.insert({i * 10, i * 10 + 5});
        // erase middle element
        assert(t.erase({20, 25}));
        auto r = t.query(22);
        assert(r.empty());
        r = t.query(21);
        assert(r.empty());
        r = t.query(19);
        assert(r.size() == 1);
        r = t.query(30);
        assert(r.size() == 1);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
