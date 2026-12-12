#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

struct Interval {
    int lo, hi;
    int maxHi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv;
    int leftHeight;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), leftHeight(1), left(nullptr), right(nullptr) {}
};

int getHeight(Node* n) { return n ? n->leftHeight : 0; }
int maxHeight(Node* n) { return n ? n->iv.maxHi : INT32_MIN; }

void update(Node* n) {
    if (!n) return;
    n->leftHeight = 1 + std::max(getHeight(n->left), getHeight(n->right));
    n->iv.maxHi = std::max({n->iv.hi, maxHeight(n->left), maxHeight(n->right)});
}

Node* rotateRight(Node* y) {
    Node* x = y->left;
    Node* t = x->right;
    x->right = y;
    y->left = t;
    update(y);
    update(x);
    return x;
}

Node* rotateLeft(Node* x) {
    Node* y = x->right;
    Node* t = y->left;
    y->left = x;
    x->right = t;
    update(x);
    update(y);
    return y;
}

int getBalance(Node* n) {
    return n ? getHeight(n->left) - getHeight(n->right) : 0;
}

Node* rebalance(Node* n) {
    update(n);
    int b = getBalance(n);
    if (b > 1 && getBalance(n->left) >= 0) return rotateRight(n);
    if (b > 1 && getBalance(n->left) < 0) { n->left = rotateLeft(n->left); return rotateRight(n); }
    if (b < -1 && getBalance(n->right) <= 0) return rotateLeft(n);
    if (b < -1 && getBalance(n->right) > 0) { n->right = rotateRight(n->right); return rotateLeft(n); }
    return n;
}

Node* insert(Node* node, const Interval& iv) {
    if (!node) return new Node(iv);
    if (iv < node->iv) node->left = insert(node->left, iv);
    else node->right = insert(node->right, iv);
    return rebalance(node);
}

Node* minValueNode(Node* n) {
    Node* cur = n;
    while (cur->left) cur = cur->left;
    return cur;
}

Node* erase(Node* node, const Interval& iv) {
    if (!node) return nullptr;
    if (iv < node->iv) node->left = erase(node->left, iv);
    else if (node->iv < iv) node->right = erase(node->right, iv);
    else {
        if (!node->left || !node->right) {
            Node* child = node->left ? node->left : node->right;
            if (!child) { delete node; return nullptr; }
            Node* tmp = node;
            node = child;
            delete tmp;
        } else {
            Node* succ = minValueNode(node->right);
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        }
    }
    return rebalance(node);
}

void queryOverlapping(Node* node, int point, std::vector<Interval>& result) {
    if (!node) return;
    if (node->iv.maxHi < point) return;
    queryOverlapping(node->left, point, result);
    if (node->iv.lo <= point && point <= node->iv.hi) result.push_back(node->iv);
    if (node->iv.lo < point) queryOverlapping(node->right, point, result);
}

void freeTree(Node* n) {
    if (!n) return;
    freeTree(n->left);
    freeTree(n->right);
    delete n;
}

class IntervalTree {
    Node* root;
public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { freeTree(root); }
    void insert(const Interval& iv) { root = insert(root, iv); }
    void erase(const Interval& iv) { root = erase(root, iv); }
    std::vector<Interval> query(int point) {
        std::vector<Interval> res;
        queryOverlapping(root, point, res);
        std::sort(res.begin(), res.end());
        return res;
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

    // Basic insert and query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({6, 9});
        assert(!t.empty());

        auto r = t.query(4);
        assert(r.size() == 2); // [1,5] and [3,8]

        r = t.query(7);
        assert(r.size() == 2); // [6,9] and [3,8]

        r = t.query(0);
        assert(r.empty()); // no overlap

        r = t.query(20);
        assert(r.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 7});

        auto r = t.query(3);
        assert(r.size() == 2); // [1,3] and [3,5]

        r = t.query(1);
        assert(r.size() == 1); // [1,3]

        r = t.query(5);
        assert(r.size() == 2); // [3,5] and [5,7]

        r = t.query(7);
        assert(r.size() == 1); // [5,7]

        r = t.query(8);
        assert(r.empty());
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

        r = t.query(12);
        assert(r.size() == 1); // [10,15]

        t.erase({1, 5});
        r = t.query(4);
        assert(r.empty());

        t.erase({10, 15});
        r = t.query(12);
        assert(r.empty());
        assert(t.empty());
    }

    // Single element tree
    {
        IntervalTree t;
        t.insert({5, 10});
        auto r = t.query(7);
        assert(r.size() == 1);
        t.erase({5, 10});
        assert(t.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
