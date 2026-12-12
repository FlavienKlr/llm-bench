#include <cassert>
#include <iostream>
#include <memory>
#include <vector>
#include <algorithm>

struct Interval {
    int lo, hi;
    Interval(int l, int h) : lo(l), hi(h) {}
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        int size;
        std::unique_ptr<Node> left, right;
        Node(const Interval& i) : iv(i), maxHi(i.hi), size(1) {}
    };
    std::unique_ptr<Node> root;

    static int sz(const std::unique_ptr<Node>& n) { return n ? n->size : 0; }
    static int mx(const std::unique_ptr<Node>& n) { return n ? n->maxHi : INT32_MIN; }

    void pull(Node* n) {
        n->size = 1 + sz(n->left) + sz(n->right);
        n->maxHi = std::max({n->iv.hi, mx(n->left), mx(n->right)});
    }

    void insert(std::unique_ptr<Node>& n, const Interval& iv) {
        if (!n) { n = std::make_unique<Node>(iv); return; }
        if (iv.lo < n->iv.lo) insert(n->left, iv);
        else if (iv.lo > n->iv.lo) insert(n->right, iv);
        else { n->iv = iv; return; } // replace duplicate
        pull(n.get());
    }

    bool erase(std::unique_ptr<Node>& n, const Interval& iv) {
        if (!n) return false;
        if (iv.lo < n->iv.lo) {
            if (erase(n->left, iv)) { pull(n.get()); return true; }
            return false;
        }
        if (iv.lo > n->iv.lo) {
            if (erase(n->right, iv)) { pull(n.get()); return true; }
            return false;
        }
        // found node to remove
        if (!n->left) { n = std::move(n->right); return true; }
        if (!n->right) { n = std::move(n->left); return true; }
        // two children: replace with in-order successor (min of right subtree)
        Node* succ = n->right.get();
        while (succ->left) succ = succ->left.get();
        n->iv = succ->iv;
        erase(n->right, n->iv);
        pull(n.get());
        return true;
    }

    void query(const Node* n, int p, std::vector<Interval>& out) const {
        if (!n) return;
        if (mx(n->left) >= p) query(n->left.get(), p, out);
        if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
        if (n->iv.lo <= p) query(n->right.get(), p, out);
    }

public:
    void insert(int lo, int hi) {
        assert(lo <= hi);
        insert(root, Interval(lo, hi));
    }
    bool erase(int lo, int hi) { return erase(root, Interval(lo, hi)); }

    // All intervals [l,r] with l <= p <= r (touching endpoints count).
    std::vector<Interval> queryPoint(int p) const {
        std::vector<Interval> out;
        query(root.get(), p, out);
        std::sort(out.begin(), out.end(),
                  [](const Interval& a, const Interval& b) { return a.lo < b.lo; });
        return out;
    }
    int size() const { return sz(root); }
    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.queryPoint(0).empty());
    assert(!t.erase(1, 5));

    // Insert some intervals
    t.insert(1, 4);
    t.insert(5, 7);
    t.insert(8, 10);
    t.insert(3, 3);
    t.insert(4, 6);
    t.insert(0, 1);
    assert(t.size() == 6);

    // Overlaps: [1,4] and [3,3] and [0,1] contain 1
    {
        auto r = t.queryPoint(1);
        assert(r.size() == 3);
        assert(r[0].lo == 0 && r[0].hi == 1);
        assert(r[1].lo == 1 && r[1].hi == 4);
        assert(r[2].lo == 3 && r[2].hi == 3);
    }
    // Point 5: [5,7] and [4,6]
    {
        auto r = t.queryPoint(5);
        assert(r.size() == 2);
        assert(r[0].lo == 4 && r[0].hi == 6);
        assert(r[1].lo == 5 && r[1].hi == 7);
    }
    // Point 10: [8,10]
    {
        auto r = t.queryPoint(10);
        assert(r.size() == 1);
        assert(r[0].lo == 8 && r[0].hi == 10);
    }
    // Touching endpoints: point 7 touches [5,7]; point 4 touches [1,4]
    {
        auto r = t.queryPoint(7);
        assert(r.size() == 1);
        assert(r[0].lo == 5 && r[0].hi == 7);
        auto r2 = t.queryPoint(4);
        assert(r2.size() == 2);
        assert(r2[0].lo == 1 && r2[0].hi == 4);
        assert(r2[1].lo == 4 && r2[1].hi == 6);
    }
    // Point outside all intervals
    {
        assert(t.queryPoint(100).empty());
        assert(t.queryPoint(-5).empty());
        assert(t.queryPoint(20).empty());
    }

    // Erase
    assert(t.erase(5, 7));
    assert(t.size() == 5);
    assert(!t.erase(99, 100));           // nonexistent
    {
        auto r = t.queryPoint(5);        // only [4,6] remains covering 5
        assert(r.size() == 1);
        assert(r[0].lo == 4 && r[0].hi == 6);
    }
    assert(t.erase(1, 4));
    assert(t.erase(0, 1));
    assert(t.erase(8, 10));
    assert(t.erase(3, 3));
    assert(t.size() == 1);               // only [4,6] left
    assert(t.queryPoint(6).size() == 1);
    assert(t.queryPoint(1).empty());

    // Erase down to empty tree
    assert(t.erase(4, 6));
    assert(t.empty());
    assert(t.queryPoint(0).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
