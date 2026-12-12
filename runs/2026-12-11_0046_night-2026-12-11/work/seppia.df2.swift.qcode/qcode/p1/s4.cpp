#include <cassert>
#include <vector>
#include <algorithm>

struct Interval {
    int lo, hi;
    Interval(int l = 0, int h = 0) : lo(l), hi(h) {}
    bool overlaps(int pt) const { return lo <= pt && pt <= hi; }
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

    static void pushUp(Node* n) {
        int m = n->iv.hi;
        if (n->left) m = std::max(m, n->left->maxEnd);
        if (n->right) m = std::max(m, n->right->maxEnd);
        n->maxEnd = m;
    }

    static Node* build(std::vector<Interval>& ivs, int lo, int hi) {
        if (lo > hi) return nullptr;
        int mid = lo + (hi - lo) / 2;
        Node* node = new Node(ivs[mid]);
        node->left = build(ivs, lo, mid - 1);
        node->right = build(ivs, mid + 1, hi);
        pushUp(node);
        return node;
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv.lo <= node->iv.lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        pushUp(node);
        return node;
    }

    Node* removeMin(Node* node) {
        if (!node->left) return node->right;
        node->left = removeMin(node->left);
        pushUp(node);
        return node;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (node->iv.lo == iv.lo && node->iv.hi == iv.hi) {
            if (!node->left) { delete node; return node->right; }
            if (!node->right) { delete node; return node->left; }
            // find successor
            Node* succ = node->right;
            while (succ->left) succ = succ->left;
            node->iv = succ->iv;
            node->right = removeMin(node->right);
        } else if (iv.lo <= node->iv.lo) {
            node->left = erase(node->left, iv);
        } else {
            node->right = erase(node->right, iv);
        }
        if (node) pushUp(node);
        return node;
    }

    void query(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxEnd < pt) return;
        if (node->left) query(node->left, pt, out);
        if (node->iv.overlaps(pt)) out.push_back(node->iv);
        // only go right if right subtree could contain overlapping intervals
        if (node->right) query(node->right, pt, out);
    }

    void clear(Node* node) {
        if (!node) return;
        clear(node->left);
        clear(node->right);
        delete node;
    }

public:
    IntervalTree() : root(nullptr) {}

    IntervalTree(std::vector<Interval> ivs) {
        std::sort(ivs.begin(), ivs.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        root = build(ivs, 0, (int)ivs.size() - 1);
    }

    void insert(const Interval& iv) { root = insert(root, iv); }

    void erase(const Interval& iv) { root = erase(root, iv); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root == nullptr; }

    ~IntervalTree() { clear(root); }

    // Prevent copying
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
};

int main() {
    // Test empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(t.query(100).empty());
    }

    // Basic construction and overlap
    {
        std::vector<Interval> ivs = {{1,5},{3,7},{8,10},{12,15}};
        IntervalTree t(ivs);
        assert(!t.empty());

        auto r1 = t.query(2);
        assert(r1.size() == 1);
        assert(r1[0] == Interval(1,5));

        auto r2 = t.query(4);
        assert(r2.size() == 2);

        auto r3 = t.query(9);
        assert(r3.size() == 1);
        assert(r3[0] == Interval(8,10));

        auto r4 = t.query(11);
        assert(r4.empty());

        auto r5 = t.query(14);
        assert(r5.size() == 1);
        assert(r5[0] == Interval(12,15));
    }

    // Touching endpoints (inclusive overlap)
    {
        IntervalTree t({{1,3},{3,5},{5,8}});
        auto r1 = t.query(3);
        assert(r1.size() == 2); // [1,3] and [3,5]

        auto r2 = t.query(5);
        assert(r2.size() == 2); // [3,5] and [5,8]

        auto r3 = t.query(0);
        assert(r3.empty());

        auto r4 = t.query(10);
        assert(r4.empty());
    }

    // Insert after construction
    {
        IntervalTree t({{1,5},{10,15}});
        t.insert(Interval(4, 12));
        auto r = t.query(7);
        assert(r.size() == 1);
        assert(r[0] == Interval(4,12));
    }

    // Erase
    {
        IntervalTree t({{1,5},{3,7},{8,10}});
        t.erase(Interval(3,7));
        auto r = t.query(4);
        assert(r.size() == 1);
        assert(r[0] == Interval(1,5));
        auto r2 = t.query(9);
        assert(r2.size() == 1);
        assert(r2[0] == Interval(8,10));
    }

    // Erase all items
    {
        IntervalTree t({{1,5},{3,7}});
        t.erase(Interval(1,5));
        t.erase(Interval(3,7));
        assert(t.empty());
        assert(t.query(3).empty());
    }

    // Single element tree
    {
        IntervalTree t({{5,5}});
        auto r = t.query(5);
        assert(r.size() == 1);
        assert(r[0] == Interval(5,5));
        assert(t.query(4).empty());
        assert(t.query(6).empty());
    }

    // Query many overlaps
    {
        std::vector<Interval> ivs;
        for (int i = 0; i < 10; ++i) ivs.push_back({i*2, i*2+5});
        IntervalTree t(ivs);
        auto r = t.query(5); // should match [0,5],[2,7],[4,9]
        assert(r.size() == 3);
    }

    return 0;
}
