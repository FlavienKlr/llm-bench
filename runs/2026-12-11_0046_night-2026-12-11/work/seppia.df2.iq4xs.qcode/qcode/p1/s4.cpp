#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        if (lo != o.lo) return lo < o.lo;
        return hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv;
    int maxHi; // max hi in subtree
    Node* left;
    Node* right;
    int sz;
    Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr), sz(1) {}
};

static int nodeMaxHi(Node* n) { return n ? n->maxHi : -2147483647; }
static int nodeSz(Node* n) { return n ? n->sz : 0; }

static void update(Node* n) {
    if (!n) return;
    n->maxHi = std::max({n->iv.hi, nodeMaxHi(n->left), nodeMaxHi(n->right)});
    n->sz = 1 + nodeSz(n->left) + nodeSz(n->right);
}

static int getBalance(Node* n) {
    if (!n) return 0;
    return nodeSz(n->left) - nodeSz(n->right);
}

static Node* rotateRight(Node* y) {
    Node* x = y->left;
    Node* t = x->right;
    x->right = y;
    y->left = t;
    update(y);
    update(x);
    return x;
}

static Node* rotateLeft(Node* x) {
    Node* y = x->right;
    Node* t = y->left;
    y->left = x;
    x->right = t;
    update(x);
    update(y);
    return y;
}

static Node* balance(Node* n) {
    update(n);
    int b = getBalance(n);
    if (b > 1) {
        if (getBalance(n->left) < 0) n->left = rotateLeft(n->left);
        return rotateRight(n);
    }
    if (b < -1) {
        if (getBalance(n->right) > 0) n->right = rotateRight(n->right);
        return rotateLeft(n);
    }
    return n;
}

static Node* insert(Node* root, Interval iv) {
    if (!root) return new Node(iv);
    if (iv < root->iv) root->left = insert(root->left, iv);
    else root->right = insert(root->right, iv);
    return balance(root);
}

static Node* minNode(Node* n) {
    while (n && n->left) n = n->left;
    return n;
}

static Node* erase(Node* root, const Interval& iv) {
    if (!root) return nullptr;
    if (iv < root->iv) root->left = erase(root->left, iv);
    else if (root->iv < iv) root->right = erase(root->right, iv);
    else {
        if (!root->left) { Node* r = root->right; delete root; return r; }
        if (!root->right) { Node* r = root->left; delete root; return r; }
        Node* succ = minNode(root->right);
        root->iv = succ->iv;
        root->right = erase(root->right, succ->iv);
    }
    return balance(root);
}

static void query(const Node* root, int point, std::vector<Interval>& out) {
    if (!root) return;
    if (root->maxHi >= point) {
        query(root->left, point, out);
        if (root->iv.lo <= point && point <= root->iv.hi)
            out.push_back(root->iv);
        if (nodeMaxHi(root->left) >= point ||
            root->iv.lo <= point ||
            nodeSz(root->right) == 0)
            query(root->right, point, out);
    }
}

static void destroy(Node* root) {
    if (!root) return;
    destroy(root->left);
    destroy(root->right);
    delete root;
}

class IntervalTree {
    Node* root;
public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root = insert(root, iv); }
    void erase(const Interval& iv) { root = erase(root, iv); }
    std::vector<Interval> query(int point) const {
        std::vector<Interval> res;
        query(root, point, res);
        return res;
    }
    int size() const { return nodeSz(root); }
    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        auto r = t.query(5);
        assert(r.empty());
    }

    // Basic insert and overlap query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({10, 15});
        t.insert({3, 8});
        t.insert({6, 9});
        t.insert({12, 20});

        assert(t.size() == 5);

        // Query point=4: [1,5] and [3,8] overlap
        auto r = t.query(4);
        bool found1 = false, found3 = false;
        for (auto& iv : r) {
            if (iv == Interval{1, 5}) found1 = true;
            if (iv == Interval{3, 8}) found3 = true;
        }
        assert(found1 && found3);
        assert(r.size() == 2);

        // Query point=7: [1,5]no, [3,8]yes, [6,9]yes
        r = t.query(7);
        found1 = false; found3 = false;
        assert(r.size() == 2);
        for (auto& iv : r) {
            if (iv == Interval{3, 8}) found3 = true;
            if (iv == Interval{6, 9}) found1 = true;
        }
        assert(found1 && found3);

        // Query point=12: [10,15] and [12,20]
        r = t.query(12);
        assert(r.size() == 2);

        // Query point=100: nothing
        r = t.query(100);
        assert(r.empty());

        // Query point=0: nothing
        r = t.query(0);
        assert(r.empty());
    }

    // Touching endpoints (closed intervals: [a,b] and [b,c] share point b)
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({10, 20});
        t.insert({20, 30});

        // Point 10 is in both [1,10] and [10,20]
        auto r = t.query(10);
        assert(r.size() == 2);

        // Point 20 is in both [10,20] and [20,30]
        r = t.query(20);
        assert(r.size() == 2);

        // Point 5 is only in [1,10]
        r = t.query(5);
        assert(r.size() == 1);
        assert(r[0] == Interval{1, 10});

        // Point 15 is only in [10,20]
        r = t.query(15);
        assert(r.size() == 1);
        assert(r[0] == Interval{10, 20});
    }

    // Single-point intervals
    {
        IntervalTree t;
        t.insert({5, 5});
        t.insert({10, 10});

        auto r = t.query(5);
        assert(r.size() == 1);
        assert(r[0] == Interval{5, 5});

        r = t.query(10);
        assert(r.size() == 1);
        assert(r[0] == Interval{10, 10});

        r = t.query(7);
        assert(r.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({5, 15});
        t.insert({12, 20});
        t.insert({3, 7});

        assert(t.size() == 4);

        // Query point 6: [1,10], [5,15], [3,7] all overlap
        auto r = t.query(6);
        assert(r.size() == 3);

        // Erase [5,15]
        t.erase({5, 15});
        assert(t.size() == 3);

        // Query point 6: [1,10] and [3,7]
        r = t.query(6);
        assert(r.size() == 2);

        // Query point 13: [12,20]
        r = t.query(13);
        assert(r.size() == 1);
        assert(r[0] == Interval{12, 20});

        // Erase [1,10]
        t.erase({1, 10});
        assert(t.size() == 2);

        // Query point 1: [3,7] no, [12,20] no
        r = t.query(1);
        assert(r.empty());

        // Erase remaining
        t.erase({3, 7});
        t.erase({12, 20});
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Erase non-existent interval (should not crash)
    {
        IntervalTree t;
        t.insert({1, 5});
        t.erase({10, 20}); // not present, should be safe
        assert(t.size() == 1);
    }

    // Many intervals to stress AVL balancing
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i) {
            t.insert({i, i + 5});
        }
        assert(t.size() == 50);

        // Point 25 should be in [20,25], [21,26], ..., [25,30] => 6 intervals
        auto r = t.query(25);
        assert(r.size() == 6);

        // Point 48 should be in [43,48], [44,49], [45,50], [46,51], [47,52], [48,53] => 6 intervals
        r = t.query(48);
        assert(r.size() == 6);
    }

    std::cout << "All tests passed!\n";
    return 0;
}
