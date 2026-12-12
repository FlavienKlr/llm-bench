#include <cassert>
#include <algorithm>
#include <vector>
#include <optional>
#include <string>
#include <iostream>

class IntervalTree {
    struct Node {
        int lo, hi;
        int maxHi;
        Node* left;
        Node* right;
        int sz;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr), sz(1) {}
    };

    Node* root_;

    static int nodeSize(Node* n) { return n ? n->sz : 0; }
    static int nodeMaxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    void pull(Node* n) {
        n->sz = 1 + nodeSize(n->left) + nodeSize(n->right);
        n->maxHi = n->hi;
        if (n->left) n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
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

    int height(Node* n) { return n ? 1 + std::max(height(n->left), height(n->right)) : 0; }
    int balance(Node* n) { return n ? height(n->left) - height(n->right) : 0; }

    Node* rebalance(Node* n) {
        pull(n);
        int b = balance(n);
        if (b > 1) {
            if (balance(n->left) < 0) n->left = rotateLeft(n->left);
            return rotateRight(n);
        }
        if (b < -1) {
            if (balance(n->right) > 0) n->right = rotateRight(n->right);
            return rotateLeft(n);
        }
        return n;
    }

    Node* insert(Node* node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->lo) node->right = insert(node->right, lo, hi);
        else node->left = insert(node->left, lo, hi);
        return rebalance(node);
    }

    Node* minValueNode(Node* n) {
        while (n->left) n = n->left;
        return n;
    }

    Node* erase(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        if (lo < node->lo) {
            node->left = erase(node->left, lo, hi);
        } else if (lo > node->lo || hi < node->hi) {
            node->right = erase(node->right, lo, hi);
        } else {
            // Found the node to erase
            if (!node->left) {
                Node* r = node->right;
                delete node;
                return r;
            }
            if (!node->right) {
                Node* l = node->left;
                delete node;
                return l;
            }
            Node* succ = minValueNode(node->right);
            node->lo = succ->lo;
            node->hi = succ->hi;
            node->right = erase(node->right, succ->lo, succ->hi);
        }
        return rebalance(node);
    }

    void query(Node* node, int pt, std::vector<std::pair<int,int>>& out) const {
        if (!node) return;
        if (node->lo <= pt && pt <= node->hi)
            out.push_back({node->lo, node->hi});
        if (node->left && node->left->maxHi >= pt)
            query(node->left, pt, out);
        if (node->right && node->lo <= pt)
            query(node->right, pt, out);
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root_ = insert(root_, lo, hi);
    }

    void erase(int lo, int hi) {
        root_ = erase(root_, lo, hi);
    }

    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> out;
        query(root_, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root_ == nullptr; }
    int size() const { return nodeSize(root_); }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(t.size() == 0);

    // Insert overlapping intervals
    t.insert(1, 10);
    t.insert(5, 15);
    t.insert(12, 20);
    assert(!t.empty());
    assert(t.size() == 3);

    // Query point 7: overlaps [1,10] and [5,15]
    {
        auto r = t.query(7);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(1, 10));
        assert(r[1] == std::make_pair(5, 15));
    }

    // Query point 15: overlaps [5,15] and [12,20]
    {
        auto r = t.query(15);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(5, 15));
        assert(r[1] == std::make_pair(12, 20));
    }

    // Touching endpoints: query at 10 (endpoint of [1,10])
    {
        auto r = t.query(10);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(1, 10));
        assert(r[1] == std::make_pair(5, 15));
    }

    // Touching endpoints: query at 20 (endpoint of [12,20])
    {
        auto r = t.query(20);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(12, 20));
    }

    // Query point outside all intervals
    {
        auto r = t.query(0);
        assert(r.empty());
        r = t.query(21);
        assert(r.empty());
    }

    // Erase [5,15]
    t.erase(5, 15);
    assert(t.size() == 2);
    {
        auto r = t.query(7);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(1, 10));
    }
    {
        auto r = t.query(15);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(12, 20));
    }

    // Erase [1,10]
    t.erase(1, 10);
    assert(t.size() == 1);
    {
        auto r = t.query(7);
        assert(r.empty());
    }
    {
        auto r = t.query(13);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(12, 20));
    }

    // Erase last element -> empty
    t.erase(12, 20);
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(15).empty());

    // Duplicate intervals
    t.insert(3, 7);
    t.insert(3, 7);
    assert(t.size() == 2);
    {
        auto r = t.query(5);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(3, 7));
        assert(r[1] == std::make_pair(3, 7));
    }
    // Erase one duplicate
    t.erase(3, 7);
    assert(t.size() == 1);
    {
        auto r = t.query(5);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(3, 7));
    }

    // Single-point intervals
    t.erase(3, 7);
    t.insert(5, 5);
    t.insert(5, 5);
    {
        auto r = t.query(5);
        assert(r.size() == 2);
    }
    {
        auto r = t.query(4);
        assert(r.empty());
    }
    {
        auto r = t.query(6);
        assert(r.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
