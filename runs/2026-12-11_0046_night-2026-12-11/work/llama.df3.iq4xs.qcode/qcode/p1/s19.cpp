#include <cassert>
#include <vector>
#include <algorithm>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv;
    int maxEnd;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;

    int maxEnd(Node* n) { return n ? n->maxEnd : -2147483648; }
    int maxEnd(const std::vector<Interval>& v) {
        int m = -2147483648;
        for (auto& iv : v) m = std::max(m, iv.hi);
        return m;
    }

    Node* build(std::vector<Interval>& v, int lo, int hi) {
        if (lo > hi) return nullptr;
        int mid = (lo + hi) / 2;
        Node* n = new Node(v[mid]);
        n->left = build(v, lo, mid - 1);
        n->right = build(v, mid + 1, hi);
        n->maxEnd = std::max({n->iv.hi, maxEnd(n->left), maxEnd(n->right)});
        return n;
    }

    Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        int mid = (n->iv.lo + n->iv.hi) / 2;
        // We'll use a simpler approach: BST on left endpoint, augment with maxEnd
        if (iv.lo <= n->iv.lo) {
            if (iv.hi <= n->iv.lo) n->left = insert(n->left, iv);
            else n->right = insert(n->right, iv);
        } else {
            n->right = insert(n->right, iv);
        }
        n->maxEnd = std::max(n->maxEnd, iv.hi);
        return n;
    }

    Node* insertPoint(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv.lo <= n->iv.lo) {
            n->left = insertPoint(n->left, iv);
        } else {
            n->right = insertPoint(n->right, iv);
        }
        n->maxEnd = std::max(n->maxEnd, iv.hi);
        return n;
    }

    Node* insertAug(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv.lo <= n->iv.lo) {
            n->left = insertAug(n->left, iv);
        } else {
            n->right = insertAug(n->right, iv);
        }
        n->maxEnd = std::max(n->maxEnd, iv.hi);
        return n;
    }

    Node* eraseMin(Node* n) {
        if (!n->left) return n->right;
        n->left = eraseMin(n->left);
        if (n->left) n->maxEnd = std::max(n->maxEnd, maxEnd(n->left));
        else n->maxEnd = n->iv.hi;
        return n;
    }

    Node* eraseNode(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (iv.lo < n->iv.lo) {
            n->left = eraseNode(n->left, iv);
        } else if (n->iv.lo < iv.lo) {
            n->right = eraseNode(n->right, iv);
        } else if (iv.hi < n->iv.hi) {
            n->right = eraseNode(n->right, iv);
        } else {
            // Found node with matching iv
            if (!n->left) { Node* r = n->right; delete n; return r; }
            Node* succ = n->right;
            while (succ && succ->left) succ = succ->left;
            n->iv = succ->iv;
            n->right = eraseNode(n->right, succ->iv);
        }
        // Recompute maxEnd
        n->maxEnd = n->iv.hi;
        if (n->left) n->maxEnd = std::max(n->maxEnd, n->left->maxEnd);
        if (n->right) n->maxEnd = std::max(n->maxEnd, n->right->maxEnd);
        return n;
    }

    void queryNode(Node* n, int point, std::vector<Interval>& result) const {
        if (!n) return;
        if (n->maxEnd < point) return;
        queryNode(n->left, point, result);
        if (n->iv.lo <= point && point <= n->iv.hi) result.push_back(n->iv);
        if (!n->right || n->right->iv.lo > point) return;
        queryNode(n->right, point, result);
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

public:
    IntervalTree() : root(nullptr) {}

    void insert(const Interval& iv) {
        root = insertPoint(root, iv);
    }

    void erase(const Interval& iv) {
        root = eraseNode(root, iv);
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        queryNode(root, point, result);
        return result;
    }

    ~IntervalTree() { destroy(root); }

    // Prevent copying for safety
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
};

int main() {
    // Empty tree query
    {
        IntervalTree t;
        auto r = t.query(5);
        assert(r.empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({6, 10});
        t.insert({3, 8});
        t.insert({0, 1});

        // Point 5 overlaps [1,5] and [3,8]
        auto r = t.query(5);
        assert(r.size() == 2);

        // Point 6 overlaps [6,10] and [3,8]
        r = t.query(6);
        assert(r.size() == 2);

        // Point 0 overlaps [1,5] (endpoint touch) and [0,1]
        r = t.query(0);
        assert(r.size() == 2);

        // Point 1 overlaps [1,5], [0,1], and [3,8]
        r = t.query(1);
        assert(r.size() == 3);

        // Point 10 overlaps [6,10]
        r = t.query(10);
        assert(r.size() == 1);

        // Point 11 overlaps nothing
        r = t.query(11);
        assert(r.empty());

        // Point -1 overlaps nothing
        r = t.query(-1);
        assert(r.empty());
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({2, 4});
        t.insert({4, 6});
        t.insert({6, 8});

        // Point 4 touches both [2,4] and [4,6]
        auto r = t.query(4);
        assert(r.size() == 2);

        // Point 5 only overlaps [4,6]
        r = t.query(5);
        assert(r.size() == 1);

        // Point 6 touches [4,6] and [6,8]
        r = t.query(6);
        assert(r.size() == 2);
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({3, 5});
        t.insert({4, 8});

        auto r = t.query(5);
        assert(r.size() == 3);

        t.erase({3, 5});
        r = t.query(5);
        assert(r.size() == 2);

        t.erase({1, 10});
        r = t.query(5);
        assert(r.size() == 1);

        t.erase({4, 8});
        r = t.query(5);
        assert(r.empty());
    }

    // Duplicate intervals
    {
        IntervalTree t;
        t.insert({2, 6});
        t.insert({2, 6});
        t.insert({2, 6});

        auto r = t.query(4);
        assert(r.size() == 3);

        t.erase({2, 6});
        r = t.query(4);
        assert(r.size() == 2);
    }

    // Larger test
    {
        IntervalTree t;
        t.insert({15, 20});
        t.insert({10, 30});
        t.insert({17, 19});
        t.insert({5, 20});
        t.insert({12, 15});
        t.insert({30, 40});

        // Point 15: [15,20],[10,30],[17,19] no, [5,20],[12,15],[30,40] no
        auto r = t.query(15);
        assert(r.size() == 4); // [15,20],[10,30],[5,20],[12,15]

        // Point 25: [10,30],[5,20] no
        r = t.query(25);
        assert(r.size() == 1); // [10,30]

        // Point 40: [30,40]
        r = t.query(40);
        assert(r.size() == 1);
    }

    return 0;
}
