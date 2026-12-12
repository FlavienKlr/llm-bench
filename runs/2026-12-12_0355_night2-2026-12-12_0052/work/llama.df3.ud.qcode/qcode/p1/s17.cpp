#include <algorithm>
#include <cassert>
#include <string>
#include <vector>

struct Interval {
    int low, high;
    bool operator<(const Interval& o) const { return low < o.low; }
};

struct Node {
    Interval iv;
    int maxHigh;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxHigh(i.high), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root_;
    static int maxH(Node* n) { return n ? n->maxHigh : INT32_MIN; }
    static void update(Node* n) {
        n->maxHigh = n->iv.high;
        if (n->left) n->maxHigh = std::max(n->maxHigh, n->left->maxHigh);
        if (n->right) n->maxHigh = std::max(n->maxHigh, n->right->maxHigh);
    }
    static Node* rotateRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        update(y);
        update(x);
        return x;
    }
    static Node* rotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        update(x);
        update(y);
        return y;
    }
    static int getBalance(Node* n) {
        if (!n) return 0;
        int hL = n->left ? 1 + (n->left->left ? 1 : 0) + (n->left->right ? 1 : 0) : 0;
        int hR = n->right ? 1 + (n->right->left ? 1 : 0) + (n->right->right ? 1 : 0) : 0;
        return hL - hR;
    }
    static int height(Node* n) { return n ? 1 + std::max(height(n->left), height(n->right)) : 0; }

    void queryAll(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxHigh < pt) return;
        queryAll(node->left, pt, out);
        if (node->iv.low <= pt && pt <= node->iv.high)
            out.push_back(node->iv);
        if (node->iv.low <= pt) // subtree right may contain intervals with low <= pt
            queryAll(node->right, pt, out);
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv)
            node->left = insert(node->left, iv);
        else
            node->right = insert(node->right, iv);
        update(node);

        int bf = getBalance(node);
        if (bf > 1 && getBalance(node->left) >= 0)
            return rotateRight(node);
        if (bf > 1 && getBalance(node->left) < 0) {
            node->left = rotateLeft(node->left);
            return rotateRight(node);
        }
        if (bf < -1 && getBalance(node->right) <= 0)
            return rotateLeft(node);
        if (bf < -1 && getBalance(node->right) > 0) {
            node->right = rotateRight(node->right);
            return rotateLeft(node);
        }
        return node;
    }

    static Node* minNode(Node* n) {
        while (n->left) n = n->left;
        return n;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < node->iv)
            node->left = erase(node->left, iv);
        else if (node->iv < iv)
            node->right = erase(node->right, iv);
        else {
            // Found node to erase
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
            Node* succ = minNode(node->right);
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        }
        if (!node) return nullptr;
        update(node);

        int bf = getBalance(node);
        if (bf > 1 && getBalance(node->left) >= 0)
            return rotateRight(node);
        if (bf > 1 && getBalance(node->left) < 0) {
            node->left = rotateLeft(node->left);
            return rotateRight(node);
        }
        if (bf < -1 && getBalance(node->right) <= 0)
            return rotateLeft(node);
        if (bf < -1 && getBalance(node->right) > 0) {
            node->right = rotateRight(node->right);
            return rotateLeft(node);
        }
        return node;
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

    void insert(const Interval& iv) { root_ = insert(root_, iv); }

    bool erase(const Interval& iv) {
        Node* orig = root_;
        // Check if interval exists first
        Node* cur = root_;
        bool found = false;
        while (cur) {
            if (cur->iv == iv) { found = true; break; }
            if (iv < cur->iv) cur = cur->left;
            else cur = cur->right;
        }
        if (!found) return false;
        root_ = erase(root_, iv);
        return true;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        queryAll(root_, pt, out);
        std::sort(out.begin(), out.end(), [](const Interval& a, const Interval& b) {
            return a.low < b.low || (a.low == b.low && a.high < b.high);
        });
        return out;
    }

    bool empty() const { return root_ == nullptr; }
};

static bool contains(const std::vector<Interval>& v, int lo, int hi) {
    for (auto& iv : v)
        if (iv.low == lo && iv.high == hi) return true;
    return false;
}

int main() {
    // --- Empty tree ---
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase({5, 10})); // erase from empty fails

    // --- Insert and query ---
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({6, 10});
    t.insert({12, 15});
    t.insert({0, 1});

    // Query point 4: overlaps [1,5], [3,8]
    {
        auto res = t.query(4);
        assert(res.size() == 2);
        assert(contains(res, 1, 5));
        assert(contains(res, 3, 8));
    }

    // Query point 0: overlaps [0,1], [1,5]
    {
        auto res = t.query(0);
        assert(res.size() == 2);
        assert(contains(res, 0, 1));
        assert(contains(res, 1, 5));
    }

    // Query point 6: overlaps [3,8], [6,10]
    {
        auto res = t.query(6);
        assert(res.size() == 2);
        assert(contains(res, 3, 8));
        assert(contains(res, 6, 10));
    }

    // Query point 10: overlaps [6,10]
    {
        auto res = t.query(10);
        assert(res.size() == 1);
        assert(contains(res, 6, 10));
    }

    // Query point 11: no overlaps (touching endpoint 10 does not count)
    {
        auto res = t.query(11);
        assert(res.empty());
    }

    // Query point 12: overlaps [12,15]
    {
        auto res = t.query(12);
        assert(res.size() == 1);
        assert(contains(res, 12, 15));
    }

    // --- Touching endpoints ---
    IntervalTree t2;
    t2.insert({1, 3});
    t2.insert({3, 6});
    t2.insert({6, 9});

    // Point 3 overlaps [1,3] and [3,6]
    {
        auto res = t2.query(3);
        assert(res.size() == 2);
        assert(contains(res, 1, 3));
        assert(contains(res, 3, 6));
    }
    // Point 0 overlaps nothing
    {
        auto res = t2.query(0);
        assert(res.empty());
    }
    // Point 9 overlaps [6,9]
    {
        auto res = t2.query(9);
        assert(res.size() == 1);
        assert(contains(res, 6, 9));
    }

    // --- Erase ---
    IntervalTree t3;
    t3.insert({1, 10});
    t3.insert({2, 5});
    t3.insert({7, 12});
    t3.insert({4, 8});

    // Point 8 overlaps [1,10], [4,8], [7,12]
    {
        auto res = t3.query(8);
        assert(res.size() == 3);
        assert(contains(res, 1, 10));
        assert(contains(res, 4, 8));
        assert(contains(res, 7, 12));
    }

    // Erase [1,10]
    assert(t3.erase({1, 10}));
    // Point 8 now overlaps [4,8], [7,12] only
    {
        auto res = t3.query(8);
        assert(res.size() == 2);
        assert(contains(res, 4, 8));
        assert(contains(res, 7, 12));
    }

    // Erase non-existent
    assert(!t3.erase({1, 10}));

    // Erase [4,8]
    assert(t3.erase({4, 8}));
    // Point 8 now overlaps [7,12] only
    {
        auto res = t3.query(8);
        assert(res.size() == 1);
        assert(contains(res, 7, 12));
    }

    // Point 3 overlaps nothing now
    {
        auto res = t3.query(3);
        assert(res.empty());
    }

    // Erase remaining
    assert(t3.erase({7, 12}));
    assert(t3.query(8).empty());
    assert(t3.erase({2, 5}));
    assert(t3.query(3).empty());

    // --- Bulk insert/erase to stress balancing ---
    IntervalTree t4;
    for (int i = 0; i < 50; ++i)
        t4.insert({i, i + 5});

    // Point 25 should overlap [20,25], [21,26], [22,27], [23,28], [24,29], [25,30]
    {
        auto res = t4.query(25);
        assert(res.size() == 6);
    }

    // Erase middle intervals
    for (int i = 20; i < 30; ++i)
        t4.erase({i, i + 5});

    // Point 25 should now only overlap intervals where low <= 25 <= high
    // Remaining: [0,5]..[19,24], [30,35]..[49,54]
    // [19,24] doesn't cover 25, [30,35] doesn't cover 25 => no overlap at 25
    {
        auto res = t4.query(25);
        assert(res.empty());
    }

    // Point 19 overlaps [14,19], [15,20], [16,21], [17,22], [18,23], [19,24]
    {
        auto res = t4.query(19);
        assert(res.size() == 6);
    }

    return 0;
}
