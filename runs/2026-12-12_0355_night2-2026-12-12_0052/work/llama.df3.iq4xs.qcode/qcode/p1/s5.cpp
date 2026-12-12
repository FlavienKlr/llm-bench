#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
    Interval() : lo(0), hi(0) {}
    Interval(int l, int h) : lo(l), hi(h) {}
    bool operator<(const Interval& o) const {
        return lo != o.lo ? lo < o.lo : hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    int maxEnd;
    Interval iv;
    Node* left;
    Node* right;
    Node(const Interval& i)
        : maxEnd(i.hi), iv(i), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;

    static int maxEndOf(Node* n) { return n ? n->maxEnd : INT32_MIN; }

    static void pullUp(Node* n) {
        n->maxEnd = std::max({n->iv.hi, maxEndOf(n->left), maxEndOf(n->right)});
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        pullUp(node);
        return node;
    }

    Node* minValue(Node* node) {
        while (node->left) node = node->left;
        return node;
    }

    Node* removeMin(Node* node) {
        if (!node->left) {
            auto* ret = node->right;
            delete node;
            return ret;
        }
        node->left = removeMin(node->left);
        pullUp(node);
        return node;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (!(iv == node->iv)) {
            if (iv < node->iv)
                node->left = erase(node->left, iv);
            else
                node->right = erase(node->right, iv);
        } else {
            if (!node->left) {
                auto* r = node->right;
                delete node;
                return r;
            }
            if (!node->right) {
                auto* l = node->left;
                delete node;
                return l;
            }
            auto* succ = minValue(node->right);
            node->iv = succ->iv;
            node->right = removeMin(node->right);
        }
        if (node) pullUp(node);
        return node;
    }

    void query(const Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxEnd < pt) return;
        query(node->left, pt, out);
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        if (node->iv.lo < pt || node->right)
            query(node->right, pt, out);
    }

    void clear(Node* node) {
        if (!node) return;
        clear(node->left);
        clear(node->right);
        delete node;
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { clear(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root = insert(root, iv); }
    void erase(const Interval& iv) { root = erase(root, iv); }
    bool empty() const { return root == nullptr; }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root, pt, out);
        return out;
    }

    int size() const {
        int cnt = 0;
        return countNodes(root, cnt) ? cnt : 0;
    }
    static int countNodes(Node* n, int& c) {
        if (!n) return 0;
        ++c;
        countNodes(n->left, c);
        countNodes(n->right, c);
        return c;
    }
};

int main() {
    // Test: empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
    }

    // Test: basic overlap
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        t.insert(Interval(3, 8));
        t.insert(Interval(10, 15));
        assert(!t.empty());

        auto res = t.query(4);
        // 4 is in [1,5] and [3,8]
        assert(res.size() == 2);

        res = t.query(12);
        assert(res.size() == 1);

        res = t.query(0);
        assert(res.empty());
    }

    // Test: touching endpoints (closed intervals)
    {
        IntervalTree t;
        t.insert(Interval(1, 3));
        t.insert(Interval(3, 6));
        t.insert(Interval(6, 10));

        auto res = t.query(3);
        // 3 is in [1,3] and [3,6]
        assert(res.size() == 2);

        res = t.query(6);
        // 6 is in [3,6] and [6,10]
        assert(res.size() == 2);

        res = t.query(1);
        assert(res.size() == 1);

        res = t.query(10);
        assert(res.size() == 1);
    }

    // Test: erase
    {
        IntervalTree t;
        t.insert(Interval(2, 4));
        t.insert(Interval(5, 7));
        t.insert(Interval(8, 10));

        auto res = t.query(6);
        assert(res.size() == 1);

        t.erase(Interval(5, 7));
        res = t.query(6);
        assert(res.empty());

        res = t.query(9);
        assert(res.size() == 1);

        t.erase(Interval(2, 4));
        t.erase(Interval(8, 10));
        assert(t.empty());
    }

    // Test: many intervals, duplicate insert
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i)
            t.insert(Interval(i, i + 10));

        auto res = t.query(25);
        // intervals [lo, hi] with lo<=25<=hi: i in [15..25] => 11 intervals
        assert(res.size() == 11);

        // Insert duplicate
        t.insert(Interval(20, 30));
        res = t.query(25);
        assert(res.size() == 12);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
