#include <algorithm>
#include <cassert>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
    std::string toString() const {
        return "(" + std::to_string(lo) + "," + std::to_string(hi) + ")";
    }
};

struct ITreeNode {
    Interval iv;
    int maxHi;
    ITreeNode* left;
    ITreeNode* right;
    ITreeNode(const Interval& i)
        : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    ITreeNode* root;

    static int maxHi(ITreeNode* n) { return n ? n->maxHi : INT32_MIN; }

    static void pull(ITreeNode* n) {
        n->maxHi = std::max({n->iv.hi, maxHi(n->left), maxHi(n->right)});
    }

    ITreeNode* insert(ITreeNode* node, const Interval& iv) {
        if (!node) return new ITreeNode(iv);
        if (iv < node->iv) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxHi = std::max(node->maxHi, iv.hi);
        return node;
    }

    ITreeNode* minNode(ITreeNode* node) const {
        while (node && node->left) node = node->left;
        return node;
    }

    ITreeNode* erase(ITreeNode* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < node->iv) {
            node->left = erase(node->left, iv);
        } else if (node->iv.hi < iv.lo && iv.lo <= node->iv.lo) {
            // iv.lo is beyond node->iv but we're going left — shouldn't match
            // Actually just compare by (lo, hi)
            if (!(node->iv.lo == iv.lo && node->iv.hi == iv.hi))
                node->left = erase(node->left, iv);
            else
                node->left = erase(node->left, iv);
        } else if (node->iv.lo == iv.lo && node->iv.hi == iv.hi) {
            if (!node->left && !node->right) { delete node; return nullptr; }
            if (!node->left) { auto* r = node->right; delete node; return r; }
            if (!node->right) { auto* l = node->left; delete node; return l; }
            auto* succ = minNode(node->right);
            node->iv = succ->iv;
            node->iv.lo = succ->iv.lo;
            node->iv.hi = succ->iv.hi;
            node->right = erase(node->right, succ->iv);
        } else {
            node->right = erase(node->right, iv);
        }
        if (!node) return nullptr;
        pull(node);
        return node;
    }

    void query(ITreeNode* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxHi < pt) return;
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        query(node->left, pt, out);
        query(node->right, pt, out);
    }

    void clear(ITreeNode* node) {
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

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root, pt, out);
        std::sort(out.begin(), out.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        return out;
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.query(5).empty());
        assert(t.query(0).empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});
        t.insert({2, 3});

        // Point 4 overlaps: (1,5), (3,8), (2,3)
        auto r = t.query(4);
        assert(r.size() == 3);
        assert(r[0] == Interval({1, 5}));
        assert(r[1] == Interval({2, 3}));
        assert(r[2] == Interval({3, 8}));

        // Point 7 overlaps: (6,10), (3,8)
        r = t.query(7);
        assert(r.size() == 2);

        // Point 13 overlaps: (12,15)
        r = t.query(13);
        assert(r.size() == 1);
        assert(r[0] == Interval({12, 15}));

        // Point 0: no overlap
        assert(t.query(0).empty());

        // Point 16: no overlap
        assert(t.query(16).empty());
    }

    // Touching endpoints (inclusive intervals)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 7});

        // Point 3 overlaps both (1,3) and (3,5) — touching counts
        auto r = t.query(3);
        assert(r.size() == 2);

        // Point 5 overlaps (3,5) and (5,7)
        r = t.query(5);
        assert(r.size() == 2);

        // Point 2 overlaps only (1,3)
        r = t.query(2);
        assert(r.size() == 1);
        assert(r[0] == Interval({1, 3}));
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({2, 3});

        auto r = t.query(4);
        assert(r.size() == 3);

        t.erase({3, 8});
        r = t.query(4);
        assert(r.size() == 2);

        t.erase({1, 5});
        r = t.query(4);
        assert(r.size() == 1);
        assert(r[0] == Interval({2, 3}));

        // Query after erasing everything relevant
        r = t.query(4);
        assert(r.size() == 1); // (2,3) still contains 3? No, 4 > 3
        // Actually 2..3 does not contain 4, let's re-check
        // (2,3) at point 4 should NOT overlap
        assert(r.empty());

        // Point 2 still overlaps (2,3)
        r = t.query(2);
        assert(r.size() == 1);
    }

    // Erase then re-insert
    {
        IntervalTree t;
        t.insert({1, 10});
        t.erase({1, 10});
        assert(t.query(5).empty());
        t.insert({1, 10});
        auto r = t.query(5);
        assert(r.size() == 1);
        assert(r[0] == Interval({1, 10}));
    }

    // Single-point intervals
    {
        IntervalTree t;
        t.insert({5, 5});
        t.insert({5, 5}); // duplicate
        auto r = t.query(5);
        assert(r.size() == 2);
        t.erase({5, 5});
        r = t.query(5);
        assert(r.size() == 1);
    }

    std::puts("All tests passed.");
}
