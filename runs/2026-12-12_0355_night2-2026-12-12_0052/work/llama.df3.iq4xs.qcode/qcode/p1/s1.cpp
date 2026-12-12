#include <algorithm>
#include <cassert>
#include <vector>

struct IntervalTree {
    struct Node {
        int low, high;
        int maxHigh;
        Node *left, *right;
        int sz;
        Node(int l, int h)
            : low(l), high(h), maxHigh(h), left(nullptr), right(nullptr), sz(1) {}
    };

    Node *root = nullptr;

    static int getSz(Node *n) { return n ? n->sz : 0; }
    static int getMaxHigh(Node *n) { return n ? n->maxHigh : -2147483648; }

    void pull(Node *n) {
        n->sz = 1 + getSz(n->left) + getSz(n->right);
        n->maxHigh = std::max({n->high, getMaxHigh(n->left), getMaxHigh(n->right)});
    }

    void rotateRight(Node *&y) {
        Node *x = y->left;
        Node *t = x->right;
        x->right = y;
        y->left = t;
        pull(y);
        pull(x);
    }

    void rotateLeft(Node *&x) {
        Node *y = x->right;
        Node *t = y->left;
        y->left = x;
        x->right = t;
        pull(x);
        pull(y);
    }

    int getBalance(Node *n) {
        return n ? getSz(n->right) - getSz(n->left) : 0;
    }

    Node *balance(Node *n) {
        pull(n);
        int b = getBalance(n);
        if (b > 1) {
            if (getBalance(n->right) < 0) rotateRight(n->right);
            rotateLeft(n);
        } else if (b < -1) {
            if (getBalance(n->left) > 0) rotateLeft(n->left);
            rotateRight(n);
        }
        return n;
    }

    Node *insert(Node *node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->low) {
            node->left = insert(node->left, lo, hi);
        } else {
            node->right = insert(node->right, lo, hi);
        }
        return balance(node);
    }

    void insert(int lo, int hi) { root = insert(root, lo, hi); }

    Node *minNode(Node *n) {
        while (n && n->left) n = n->left;
        return n;
    }

    Node *erase(Node *node, int lo, int hi) {
        if (!node) return nullptr;
        if (lo < node->low) {
            node->left = erase(node->left, lo, hi);
        } else if (lo > node->low) {
            node->right = erase(node->right, lo, hi);
        } else {
            if (!node->left) {
                Node *r = node->right;
                delete node;
                return r;
            }
            Node *succ = minNode(node->left);
            node->low = succ->low;
            node->high = succ->high;
            node->left = erase(node->left, succ->low, succ->high);
        }
        return balance(node);
    }

    void erase(int lo, int hi) { root = erase(root, lo, hi); }

    void query(Node *node, int point, std::vector<std::pair<int,int>> &out) {
        if (!node) return;
        if (node->maxHigh < point) return;
        if (node->left) query(node->left, point, out);
        if (node->low <= point && point <= node->high) {
            out.push_back({node->low, node->high});
        }
        if (node->right && node->low <= point) {
            query(node->right, point, out);
        }
    }

    std::vector<std::pair<int,int>> query(int point) {
        std::vector<std::pair<int,int>> res;
        query(root, point, res);
        return res;
    }

    void clear(Node *n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }
    ~IntervalTree() { clear(root); }
};

int main() {
    // Empty tree
    IntervalTree t0;
    assert(t0.query(5).empty());

    // Basic insert and query
    IntervalTree t;
    t.insert(1, 5);
    t.insert(10, 15);
    t.insert(3, 8);
    t.insert(12, 20);
    t.insert(7, 9);

    // Point 4 should overlap [1,5], [3,8], [7,9]? no 4<7. overlap [1,5],[3,8]
    auto r = t.query(4);
    assert(r.size() == 2);

    // Point 7 overlaps [1,5]? no. [3,8] yes, [10,15]? no, [12,20]? no, [7,9] yes
    r = t.query(7);
    assert(r.size() == 2);

    // Point 12 overlaps [10,15], [12,20]
    r = t.query(12);
    assert(r.size() == 2);

    // Point 0 overlaps nothing
    r = t.query(0);
    assert(r.empty());

    // Touching endpoint: insert [5,6] and query 5 (should match both [1,5] and [5,6])
    IntervalTree t2;
    t2.insert(1, 5);
    t2.insert(5, 10);
    r = t2.query(5);
    assert(r.size() == 2);

    // Erase test
    IntervalTree t3;
    t3.insert(1, 10);
    t3.insert(3, 7);
    t3.insert(5, 15);
    r = t3.query(6);
    assert(r.size() == 3);
    t3.erase(3, 7);
    r = t3.query(6);
    assert(r.size() == 2);

    // Erase non-existent (should not crash)
    IntervalTree t4;
    t4.insert(1, 2);
    t4.erase(10, 20);
    r = t4.query(1);
    assert(r.size() == 1);

    return 0;
}
