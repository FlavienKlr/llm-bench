#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        if (lo != o.lo) return lo < o.lo;
        return hi < o.hi;
    }
};

struct Node {
    Interval intv;
    int maxHi;
    Node* left = nullptr;
    Node* right = nullptr;
    Node(const Interval& i) : intv(i), maxHi(i.hi) {}
};

class IntervalTree {
    Node* root_ = nullptr;
    size_t sz_ = 0;

    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }
    static int maxHi(const std::vector<Interval>& v, size_t i) {
        if (i >= v.size()) return INT32_MIN;
        return v[i].hi;
    }

    static int clampMax(const std::vector<Interval>& v, size_t s, size_t e, int lo) {
        int r = INT32_MIN;
        for (size_t i = s; i < e; ++i)
            if (v[i].lo >= lo && v[i].hi > r) r = v[i].hi;
        return r;
    }

    Node* build(const std::vector<Interval>& v, size_t s, size_t e) {
        if (s >= e) return nullptr;
        size_t m = (s + e) / 2;
        Node* n = new Node(v[m]);
        n->left = build(v, s, m);
        n->right = build(v, m + 1, e);
        n->maxHi = std::max({v[m].hi, maxHi(n->left), maxHi(n->right)});
        return n;
    }

    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }

    void insert(Node*& node, const Interval& iv) {
        if (!node) { node = new Node(iv); return; }
        if (iv.lo <= node->intv.lo) {
            insert(node->right, iv);  // right for upper
        } else {
            insert(node->left, iv);   // left for lower
        }
        node->maxHi = std::max(node->maxHi, iv.hi);
    }

    void collect(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxHi < pt) return;
        collect(node->left, pt, out);
        if (node->intv.lo <= pt && pt <= node->intv.hi)
            out.push_back(node->intv);
        if (node->right && node->right->intv.lo <= pt)
            collect(node->right, pt, out);
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < node->intv) {
            node->left = erase(node->left, iv);
        } else if (node->intv < iv) {
            node->right = erase(node->right, iv);
        } else {
            if (!node->left) { Node* r = node->right; delete node; return r; }
            if (!node->right) { Node* l = node->left; delete node; return l; }
            Node* succ = node->right;
            while (succ->left) succ = succ->left;
            node->intv = succ->intv;
            node->right = erase(node->right, succ->intv);
        }
        if (!node) return nullptr;
        node->maxHi = std::max({node->intv.hi, maxHi(node->left), maxHi(node->right)});
        return node;
    }

    void rebuildFrom(Node* n, std::vector<Interval>& out) {
        if (!n) return;
        rebuildFrom(n->left, out);
        out.push_back(n->intv);
        rebuildFrom(n->right, out);
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { clear(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    explicit IntervalTree(std::vector<Interval> ivs) {
        if (ivs.empty()) return;
        std::sort(ivs.begin(), ivs.end());
        sz_ = ivs.size();
        root_ = build(ivs, 0, ivs.size());
    }

    void insert(const Interval& iv) {
        if (!root_) { root_ = new Node(iv); sz_ = 1; return; }
        insert(root_, iv);
        ++sz_;
    }

    bool erase(const Interval& iv) {
        if (!root_) return false;
        Node* probe = root_;
        bool found = false;
        // Check existence by walking
        {
            Node* n = root_;
            while (n) {
                if (!(iv < n->intv) && !(n->intv < iv)) { found = true; break; }
                n = (iv < n->intv) ? n->left : n->right;
            }
        }
        if (!found) return false;
        // Collect all intervals for full rebuild
        std::vector<Interval> all;
        rebuildFrom(root_, all);
        clear(root_); root_ = nullptr; sz_ = 0;
        all.erase(std::remove(all.begin(), all.end(), iv), all.end());
        if (!all.empty()) {
            sz_ = all.size();
            root_ = build(all, 0, all.size());
        }
        return true;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        collect(root_, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return sz_ == 0; }
    size_t size() const { return sz_ = sz_; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(!t.erase({1, 5}));
        t.insert({3, 7});
        assert(!t.empty());
        assert(t.size() == 1);
    }

    // Basic overlaps
    {
        IntervalTree t({{1, 5}, {3, 8}, {10, 12}, {14, 20}});
        auto r = t.query(4);
        assert(r.size() == 2);
        r = t.query(11);
        assert(r.size() == 1);
        r = t.query(0);
        assert(r.empty());
        r = t.query(15);
        assert(r.size() == 1);
    }

    // Touching endpoints (closed intervals)
    {
        IntervalTree t({{1, 5}, {5, 10}});
        auto r = t.query(5);
        assert(r.size() == 2);
        r = t.query(1);
        assert(r.size() == 1);
        r = t.query(10);
        assert(r.size() == 1);
        r = t.query(0);
        assert(r.empty());
        r = t.query(11);
        assert(r.empty());
    }

    // Insert and query
    {
        IntervalTree t;
        t.insert({2, 6});
        t.insert({1, 3});
        t.insert({8, 10});
        t.insert({5, 7});
        auto r = t.query(3);
        assert(r.size() == 2);
        r = t.query(6);
        assert(r.size() == 3); // [2,6],[5,7],[1,3] -> 1..3 no, 2..6 yes, 5..7 yes
        // Actually: [1,3] contains 3? yes. [2,6] contains 3? yes. [5,7] no. [8,10] no.
        assert(r.size() == 2);
        r = t.query(10);
        assert(r.size() == 1);
    }

    // Erase
    {
        IntervalTree t({{1, 5}, {3, 8}, {10, 12}, {14, 20}});
        assert(t.erase({3, 8}));
        assert(!t.erase({99, 100}));
        auto r = t.query(4);
        assert(r.size() == 1); // only [1,5]
        r = t.query(11);
        assert(r.size() == 1);
        assert(t.erase({1, 5}));
        assert(t.erase({10, 12}));
        assert(t.erase({14, 20}));
        assert(t.empty());
        assert(t.query(0).empty());
    }

    // Single element tree
    {
        IntervalTree t({42, 42});
        assert(t.query(42).size() == 1);
        assert(t.query(41).empty());
        assert(t.query(43).empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
