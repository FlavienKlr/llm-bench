#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    Interval iv;
    int maxEnd;
    Node* l;
    Node* r;
    Node(const Interval& i) : iv(i), maxEnd(i.hi), l(nullptr), r(nullptr) {}
};

class IntervalTree {
    Node* root;
    static int maxEnd(Node* n) { return n ? n->maxEnd : -2147483648; }
    static void pull(Node* n) {
        n->maxEnd = std::max({n->iv.hi, maxEnd(n->l), maxEnd(n->r)});
    }
    static Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->l = insert(n->l, iv);
        else n->r = insert(n->r, iv);
        pull(n);
        return n;
    }
    static Node* minNode(Node* n) {
        while (n->l) n = n->l;
        return n;
    }
    static Node* erase(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (!(iv < n->iv) && !(n->iv < iv)) {
            if (!n->l) { delete n; return n->r; }
            if (!n->r) { delete n; return n->l; }
            Node* succ = minNode(n->r);
            n->iv = succ->iv;
            n->r = erase(n->r, succ->iv);
        } else if (iv < n->iv) {
            n->l = erase(n->l, iv);
        } else {
            n->r = erase(n->r, iv);
        }
        if (n) pull(n);
        return n;
    }
    void query(const Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (maxEnd(n) < pt) return;
        if (n->iv.lo <= pt && pt <= n->iv.hi) out.push_back(n->iv);
        if (n->l && n->l->iv.lo <= pt) query(n->l, pt, out);
        query(n->r, pt, out);
    }
    static void del(Node* n) {
        if (!n) return;
        del(n->l); del(n->r); delete n;
    }
public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { del(root); }
    void insert(const Interval& iv) { root = Node::insert(root, iv); }
    void erase(const Interval& iv) { root = Node::erase(root, iv); }
    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root, pt, out);
        return out;
    }
    bool empty() const { return root == nullptr; }
};

int main() {
    // empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
    }

    // basic overlaps and touching endpoints
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({6, 7});

        // point 4 overlaps [1,5] and [3,8]
        auto r = t.query(4);
        assert(r.size() == 2);

        // point 6 overlaps [3,8] and [6,7]
        r = t.query(6);
        assert(r.size() == 2);

        // point 5 (touching endpoint of [1,5]) overlaps [1,5] and [3,8]
        r = t.query(5);
        assert(r.size() == 2);

        // point 8 (endpoint of [3,8]) overlaps [3,8] only
        r = t.query(8);
        assert(r.size() == 1);

        // point 9: no overlap
        r = t.query(9);
        assert(r.empty());

        // point 10: overlaps [10,15]
        r = t.query(10);
        assert(r.size() == 1);
    }

    // erase
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({5, 15});
        t.insert({12, 20});

        auto r = t.query(13);
        assert(r.size() == 2); // [5,15] and [12,20]

        t.erase({12, 20});
        r = t.query(13);
        assert(r.size() == 1); // only [5,15]

        t.erase({5, 15});
        r = t.query(13);
        assert(r.empty());

        t.erase({1, 10});
        assert(t.empty());
    }

    // duplicate intervals
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({1, 3});
        t.insert({1, 3});
        auto r = t.query(2);
        assert(r.size() == 3);
        t.erase({1, 3});
        r = t.query(2);
        assert(r.size() == 2);
    }

    // larger set
    {
        IntervalTree t;
        for (int i = 0; i < 50; i++) t.insert({i, i + 9});
        auto r = t.query(25);
        // intervals with lo<=25<=hi: lo in [16,25], that's 10 intervals
        assert(r.size() == 10);
        r = t.query(60);
        // lo in [51,59] => 9 intervals (lo up to 49 => hi up to 58, so only lo=49 gives hi=58 <60)
        // actually lo ranges 0..49, hi=lo+9. lo<=60 and lo+9>=60 => lo>=51, but max lo=49 => none
        assert(r.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
