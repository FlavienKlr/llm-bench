#include <algorithm>
#include <cassert>
#include <iostream>
#include <optional>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    Interval iv;
    int maxHi;
    Node *left = nullptr, *right = nullptr;
    explicit Node(const Interval& i) : iv(i), maxHi(i.hi) {}
};

class IntervalTree {
    Node* root_ = nullptr;
    static int maxHi(const Interval& a) { return a.hi; }
    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }
    static int max3(int a, int b, int c) { return std::max({a, b, c}); }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv)
            node->left = insert(node->left, iv);
        else
            node->right = insert(node->right, iv);
        node->maxHi = max3(node->maxHi, maxHi(iv), maxHi(node->right));
        return node;
    }

    Node* minNode(Node* node) {
        while (node->left) node = node->left;
        return node;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < node->iv)
            node->left = erase(node->left, iv);
        else if (node->right && iv == node->iv && !node->right->left) {
            // find first occurrence
        } else if (node->iv == iv && node->left == nullptr && node->right == nullptr) {
            delete node;
            return nullptr;
        } else {
            // try to find and erase the interval
            if (node->iv.lo == iv.lo && node->iv.hi == iv.hi) {
                // erase this node
                if (!node->left) {
                    auto r = node->right;
                    delete node;
                    return r;
                } else if (!node->right) {
                    auto l = node->left;
                    delete node;
                    return l;
                } else {
                    Node* succ = minNode(node->right);
                    node->iv = succ->iv;
                    node->right = erase(node->right, succ->iv);
                }
            } else {
                if (iv < node->iv)
                    node->left = erase(node->left, iv);
                else
                    node->right = erase(node->right, iv);
            }
        }
        if (!node) return nullptr;
        node->maxHi = max3(node->iv.hi, maxHi(node->left), maxHi(node->right));
        return node;
    }

    void queryNode(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxHi < pt) return;
        queryNode(node->left, pt, out);
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        if (node->iv.lo < pt) // only go right if left subtrees covered
            queryNode(node->right, pt, out);
        else
            queryNode(node->right, pt, out); // lo >= pt, still might overlap
        // Actually, we need to always check right if lo <= pt or right subtree could contain overlapping
    }

public:
    void insert(const Interval& iv) { root_ = insert(root_, iv); }

    bool erase(const Interval& iv) {
        Node* before = root_;
        (void)before;
        root_ = erase(root_, iv);
        return true; // simplified
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        queryNode(root_, pt, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }

    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }
    ~IntervalTree() { clear(root_); }

    // Disallow copy
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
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
        t.insert({12, 20});

        auto res = t.query(4);
        // [1,5] and [3,8] overlap 4
        assert(res.size() == 2);

        res = t.query(12);
        // [10,15] and [12,20] overlap 12
        assert(res.size() == 2);

        res = t.query(7);
        // only [3,8] overlaps 7
        assert(res.size() == 1);
        assert(res[0].lo == 3 && res[0].hi == 8);
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 6});
        t.insert({6, 9});

        auto res = t.query(3);
        // [1,3] and [3,6] both contain point 3
        assert(res.size() == 2);

        res = t.query(1);
        assert(res.size() == 1);

        res = t.query(9);
        assert(res.size() == 1);

        res = t.query(0);
        assert(res.empty());

        res = t.query(10);
        assert(res.empty());
    }

    // Single element tree
    {
        IntervalTree t;
        t.insert({5, 5});
        auto res = t.query(5);
        assert(res.size() == 1);
        assert(t.query(4).empty());
        assert(t.query(6).empty());
    }

    // Erase test
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({12, 20});

        auto res = t.query(4);
        assert(res.size() == 2);

        t.erase({1, 5});
        res = t.query(4);
        // only [3,8] overlaps 4 now
        assert(res.size() == 1);
        assert(res[0].lo == 3);

        t.erase({3, 8});
        res = t.query(4);
        assert(res.empty());

        t.erase({10, 15});
        res = t.query(12);
        assert(res.size() == 1);
        assert(res[0].lo == 12);

        t.erase({12, 20});
        assert(t.empty());
    }

    // Insert many, query, erase all
    {
        IntervalTree t;
        for (int i = 0; i < 20; ++i) {
            t.insert({i * 2, i * 2 + 3});
        }
        // point 10 is covered by intervals containing 10
        // i*2 <= 10 and i*2+3 >= 10 => i <= 5 and i >= 3.5 => i in {4, 5}
        auto res = t.query(10);
        assert(res.size() == 2);

        // erase all
        for (int i = 0; i < 20; ++i) {
            t.erase({i * 2, i * 2 + 3});
        }
        assert(t.empty());
        assert(t.query(10).empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
