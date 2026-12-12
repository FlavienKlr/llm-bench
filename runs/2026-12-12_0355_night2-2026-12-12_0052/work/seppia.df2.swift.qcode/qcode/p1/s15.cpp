#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
};

class IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node *left, *right;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };
    std::vector<Node*> pool;
    Node* root;

    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    Node* newNode(int lo, int hi) {
        pool.push_back(new Node(lo, hi));
        return pool.back();
    }

    Node* insert(Node* node, int lo, int hi) {
        if (!node) return newNode(lo, hi);
        if (lo <= node->lo) {
            node->right = insert(node->right, lo, hi);
        } else {
            node->left = insert(node->left, lo, hi);
        }
        node->maxHi = std::max({node->hi, maxHi(node->left), maxHi(node->right)});
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        if (node->lo == lo && node->hi == hi) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            Node* succ = minValueNode(node->right);
            node->lo = succ->lo; node->hi = succ->hi;
            node->right = erase(node->right, succ->lo, succ->hi);
        } else if (lo <= node->lo) {
            node->left = erase(node->left, lo, hi);
        } else {
            node->right = erase(node->right, lo, hi);
        }
        node->maxHi = std::max({node->hi, maxHi(node->left), maxHi(node->right)});
        return node;
    }

    void query(const Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxHi < pt) return;
        if (node->left) query(node->left, pt, out);
        if (node->lo <= pt && pt <= node->hi) out.push_back({node->lo, node->hi});
        else if (node->lo > pt) return;
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { for (auto p : pool) delete p; }

    void insert(int lo, int hi) { root = insert(root, lo, hi); }

    bool erase(int lo, int hi) {
        Node* prev = root;
        bool found = search(root, lo, hi);
        if (!found) return false;
        root = erase(root, lo, hi);
        return true;
    }

    bool search(const Node* n, int lo, int hi) const {
        if (!n) return false;
        if (n->lo == lo && n->hi == hi) return true;
        if (lo <= n->lo) return search(n->left, lo, hi);
        return search(n->right, lo, hi);
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return !root; }
};

int main() {
    // Test empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(!t.erase(1, 5));
    }

    // Basic insert and overlap query
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 15);
        assert(!t.empty());

        auto res = t.query(4);
        // [1,5] overlaps point 4, [3,8] overlaps point 4
        assert(res.size() == 2);
        assert(res[0] == Interval{1, 5});
        assert(res[1] == Interval{3, 8});
    }

    // Touching endpoints (point is at boundary)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);

        auto res = t.query(5);
        // Both intervals include point 5
        assert(res.size() == 2);
    }

    // Point outside all intervals
    {
        IntervalTree t;
        t.insert(2, 4);
        t.insert(6, 9);

        auto res = t.query(5);
        assert(res.empty());

        res = t.query(1);
        assert(res.empty());

        res = t.query(10);
        assert(res.empty());
    }

    // Erase test
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 15);

        assert(t.erase(3, 8));
        auto res = t.query(4);
        // Only [1,5] overlaps point 4 now
        assert(res.size() == 1);
        assert(res[0] == Interval{1, 5});

        assert(!t.erase(100, 200)); // not found
        t.insert(4, 4); // zero-length interval
        auto res2 = t.query(4);
        assert(res2.size() == 2); // [1,5] and [4,4]
    }

    // Erase all, verify empty
    {
        IntervalTree t;
        t.insert(1, 3);
        t.insert(2, 4);
        t.erase(1, 3);
        t.erase(2, 4);
        assert(t.query(2).empty());
        assert(t.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
