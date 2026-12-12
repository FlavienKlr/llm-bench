#include <cassert>
#include <algorithm>
#include <vector>
#include <memory>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    Interval iv;
    int maxHi;
    int leftSize = 0;
    std::unique_ptr<Node> l, r;
    Node(Interval iv) : iv(iv), maxHi(iv.hi) {}
};

class IntervalTree {
    std::unique_ptr<Node> root_;

    static int maxHiOf(const Node* n) { return n ? n->maxHi : INT32_MIN; }
    static int leftSzOf(const Node* n) { return n ? n->leftSize : 0; }

    void pullUp(Node* n) {
        n->maxHi = std::max({n->iv.hi, maxHiOf(n->l.get()), maxHiOf(n->r.get())});
        n->leftSize = leftSzOf(n->l.get());
        if (n->l) n->leftSize += 1;
    }

    void insert(Node*& node, Interval iv) {
        if (!node) { node = std::make_unique<Node>(iv); return; }
        if (iv < node->iv) {
            insert(node->l, iv);
        } else {
            insert(node->r, iv);
        }
        pullUp(node.get());
    }

    void collect(const Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxHi < pt) return;
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        int ls = leftSzOf(node->l.get());
        if (pt <= node->iv.lo + ls)
            collect(node->l.get(), pt, out);
        if (pt >= node->iv.lo)
            collect(node->r.get(), pt, out);
    }

    bool eraseNode(Node*& node, const Interval& target) {
        if (!node) return false;
        if (node->iv.lo == target.lo && node->iv.hi == target.hi) {
            if (!node->l && !node->r) { node.reset(); return true; }
            if (node->l && !node->r) { node = std::move(node->l); return true; }
            if (!node->l && node->r) { node = std::move(node->r); return true; }
            Node* s = node->r.get();
            while (s->l) s = s->l.get();
            node->iv = s->iv;
            eraseNode(node->r, s->iv);
            pullUp(node.get());
            return true;
        }
        if (target < node->iv) {
            bool res = eraseNode(node->l, target);
            if (res) pullUp(node.get());
            return res;
        }
        bool res = eraseNode(node->r, target);
        if (res) pullUp(node.get());
        return res;
    }

public:
    void insert(Interval iv) { insert(root_, iv); }
    bool erase(Interval iv) { return eraseNode(root_, iv); }
    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        collect(root_.get(), pt, out);
        return out;
    }
    bool empty() const { return !root_; }
    int size() const { return sizeOf(root_.get()); }
    static int sizeOf(const Node* n) { return n ? 1 + sizeOf(n->l.get()) + sizeOf(n->r.get()) : 0; }
};

void contains(std::vector<Interval>& v, Interval iv) {
    for (auto& x : v) if (x.lo == iv.lo && x.hi == iv.hi) return;
    assert(false && "expected interval not found");
    (void)iv;
}

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());
    assert(t.size() == 0);

    // Insert intervals
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({6, 10});
    t.insert({12, 15});
    t.insert({14, 20});
    assert(!t.empty());
    assert(t.size() == 5);

    // Query overlapping point 4 -> [1,5], [3,8]
    {
        auto r = t.query(4);
        assert(r.size() == 2);
        contains(r, {1, 5});
        contains(r, {3, 8});
    }

    // Query point 6 -> [3,8], [6,10]
    {
        auto r = t.query(6);
        assert(r.size() == 2);
        contains(r, {3, 8});
        contains(r, {6, 10});
    }

    // Touching endpoints: query at 5 (right endpoint of [1,5], inside [3,8])
    {
        auto r = t.query(5);
        assert(r.size() == 2);
        contains(r, {1, 5});
        contains(r, {3, 8});
    }

    // Point with no overlap
    {
        auto r = t.query(11);
        assert(r.empty());
    }

    // Point 12 -> [12,15]
    {
        auto r = t.query(12);
        assert(r.size() == 1);
        contains(r, {12, 15});
    }

    // Erase [3,8]
    assert(t.erase({3, 8}));
    assert(t.size() == 4);
    {
        auto r = t.query(4);
        assert(r.size() == 1);
        contains(r, {1, 5});
    }

    // Erase non-existent
    assert(!t.erase({100, 200}));

    // Erase [6,10], query 6 now should not find it
    assert(t.erase({6, 10}));
    assert(t.size() == 3);
    {
        auto r = t.query(6);
        // [1,5] does not cover 6; [12,15] no; [14,20] no
        assert(r.empty());
    }

    // Erase all remaining
    assert(t.erase({1, 5}));
    assert(t.erase({12, 15}));
    assert(t.erase({14, 20}));
    assert(t.empty());
    assert(t.query(0).empty());

    return 0;
}
