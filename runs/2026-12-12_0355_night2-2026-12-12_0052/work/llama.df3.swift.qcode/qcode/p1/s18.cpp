#include <algorithm>
#include <cassert>
#include <iostream>
#include <set>
#include <utility>
#include <vector>

class IntervalTree {
    struct Node {
        int lo, hi;
        int maxHi;
        Node* left;
        Node* right;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };

    Node* root;
    int size_;

    static int h(Node* n) { return n ? n->hi : INT32_MIN; }
    static int m(Node* n) { return n ? n->maxHi : INT32_MIN; }

    static Node* merge(Node* a, Node* b) {
        if (!a) return b;
        if (!b) return a;
        if (a->lo <= b->lo) std::swap(a, b);
        return a;
    }

    static Node* split(Node* n, int lo, int hi, Node*& left, Node*& right) {
        if (!n) return nullptr;
        if (n->hi <= hi) { left = merge(left, n); return nullptr; }
        if (n->lo >= lo) { right = merge(right, n); return nullptr; }
        split(n->left, lo, hi, left, n->left);
        split(n->right, lo, hi, n->right, right);
        n->left = merge(n->left, n->left);
        n->right = merge(n->right, n->right);
        n->maxHi = std::max({n->hi, m(n->left), m(n->right)});
        return n;
    }

    static Node* insert(Node* node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->lo) {
            auto result = split(node->right, node->lo, hi, node->right, node->left);
            node->right = result ? merge(result, node->right) : node->right;
            node = new Node(lo, hi);
            node->left = merge(node->left, node);
        } else {
            auto result = split(node, lo, hi, node->right, node->left);
            node->left = merge(node->left, result);
        }
        node->maxHi = std::max({node->hi, m(node->left), m(node->right)});
        return node;
    }

    static void erase(Node*& node, int lo, int hi) {
        if (!node) return;
        Node* left; Node* right;
        Node* rest = split(node, lo, hi, left, right);
        if (!rest) { node = nullptr; return; }
        if (rest->lo == lo && rest->hi == hi) {
            node = merge(left, right);
        } else {
            node = rest;
            node->left = merge(node->left, left);
            node->right = merge(node->right, right);
            node->maxHi = std::max({node->hi, m(node->left), m(node->right)});
        }
    }

    void query(const Node* node, int pt, std::vector<std::pair<int,int>>& out) const {
        if (!node) return;
        if (node->maxHi <= pt) return;
        query(node->left, pt, out);
        if (node->lo <= pt && pt <= node->hi) out.push_back({node->lo, node->hi});
        query(node->right, pt, out);
    }

    void clear(Node* node) {
        if (!node) return;
        clear(node->left); clear(node->right);
        delete node;
    }

    int count(Node* node) const {
        if (!node) return 0;
        return 1 + count(node->left) + count(node->right);
    }

    // Verify heap-ordered maxHi invariant
    bool valid(Node* node) const {
        if (!node) return true;
        int expected = node->hi;
        if (node->left)  expected = std::max(expected, node->left->maxHi);
        if (node->right) expected = std::max(expected, node->right->maxHi);
        if (node->maxHi != expected) return false;
        return valid(node->left) && valid(node->right);
    }

public:
    IntervalTree() : root(nullptr), size_(0) {}
    ~IntervalTree() { clear(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root = insert(root, lo, hi);
        ++size_;
    }

    void erase(int lo, int hi) {
        erase(root, lo, hi);
        --size_;
    }

    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> out;
        query(root, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return size_ == 0; }
    int size() const { return size_; }
    bool checkValid() const { return valid(root); }
};

int main() {
    // ---- 1. empty tree ----
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        assert(t.query(0).empty());
        assert(t.query(-100).empty());
    }

    // ---- 2. basic overlap ----
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 12);
        assert(!t.empty());
        assert(t.size() == 3);
        assert(t.checkValid());

        auto q = t.query(4);
        assert(q.size() == 2);
        assert(q[0] == std::make_pair(1, 5));
        assert(q[1] == std::make_pair(3, 8));

        q = t.query(0);
        assert(q.empty());

        q = t.query(11);
        assert(q.size() == 1);
        assert(q[0] == std::make_pair(10, 12));
    }

    // ---- 3. touching endpoints ----
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        assert(t.checkValid());

        auto q = t.query(5);
        assert(q.size() == 2);

        q = t.query(0);
        assert(q.empty());

        q = t.query(10);
        assert(q.size() == 1);
        assert(q[0] == std::make_pair(5, 10));
    }

    // ---- 4. point intervals ----
    {
        IntervalTree t;
        t.insert(5, 5);
        t.insert(3, 7);
        assert(t.checkValid());

        auto q = t.query(5);
        assert(q.size() == 2);

        q = t.query(4);
        assert(q.size() == 1);
        assert(q[0] == std::make_pair(3, 7));
    }

    // ---- 5. erase ----
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 12);
        assert(t.checkValid());

        t.erase(3, 8);
        assert(t.size() == 2);
        assert(t.checkValid());

        auto q = t.query(4);
        assert(q.size() == 1);
        assert(q[0] == std::make_pair(1, 5));

        t.erase(10, 12);
        assert(t.size() == 1);
        assert(t.checkValid());

        t.erase(1, 5);
        assert(t.empty());
        assert(t.checkValid());
        assert(t.query(3).empty());
    }

    // ---- 6. overlapping identical intervals ----
    {
        IntervalTree t;
        t.insert(2, 6);
        t.insert(2, 6);
        t.insert(2, 6);
        assert(t.size() == 3);
        assert(t.checkValid());

        auto q = t.query(4);
        assert(q.size() == 3);

        t.erase(2, 6);
        assert(t.size() == 2);
        assert(t.checkValid());

        q = t.query(4);
        assert(q.size() == 2);
    }

    // ---- 7. nested intervals ----
    {
        IntervalTree t;
        t.insert(1, 100);
        t.insert(10, 20);
        t.insert(15, 16);
        assert(t.checkValid());

        auto q = t.query(15);
        assert(q.size() == 3);

        q = t.query(5);
        assert(q.size() == 1);
        assert(q[0] == std::make_pair(1, 100));
    }

    // ---- 8. many intervals, stress test ----
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i) t.insert(i, i + 10);
        assert(t.size() == 50);
        assert(t.checkValid());

        auto q = t.query(5);
        // [i, i+10] overlaps 5 when i<=5 && i+10>=5 => i in [0,5] => 6 intervals
        assert(static_cast<int>(q.size()) == 6);

        for (int i = 0; i < 50; i += 2) t.erase(i, i + 10);
        assert(t.size() == 25);
        assert(t.checkValid());

        // remaining intervals: [1,11],[3,13],...  [49,59]
        q = t.query(5);
        // [1,11] yes, [3,13] yes — only these two overlap point 5
        assert(static_cast<int>(q.size()) == 2);

        while (!t.empty()) {
            t.erase(1, 11); // always present? erase arbitrary remaining
            // Just erase first remaining
            assert(t.size() > 0);
            assert(t.checkValid());
            break;
        }
    }

    std::cout << "All tests passed.\n";
    return 0;
}
