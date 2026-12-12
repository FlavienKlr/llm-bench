#include <cassert>
#include <algorithm>
#include <vector>
#include <limits>

// Closed interval [lo, hi]. Overlaps point p iff lo <= p <= hi.
struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        return lo != o.lo ? lo < o.lo : hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

// BST keyed by interval, augmented with max endpoint (max hi) of each subtree.
class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        Node *l = nullptr, *r = nullptr;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi) {}
    };
    Node* root_ = nullptr;

    static int maxHi(const Node* n) {
        return n ? n->maxHi : std::numeric_limits<int>::min();
    }

    Node* insert(Node* t, const Interval& iv) {
        if (!t) return new Node(iv);
        if (iv < t->iv) t->l = insert(t->l, iv);   // duplicates go right
        else            t->r = insert(t->r, iv);
        t->maxHi = std::max(t->maxHi, iv.hi);
        return t;
    }

    bool contains(Node* t, const Interval& iv) const {
        while (t) {
            if (iv < t->iv)      t = t->l;
            else if (t->iv < iv) t = t->r;
            else return true;
        }
        return false;
    }

    Node* erase(Node* t, const Interval& iv) {
        if (!t) return nullptr;
        if (iv < t->iv)       t->l = erase(t->l, iv);
        else if (t->iv < iv)  t->r = erase(t->r, iv);
        else {
            if (!t->l)        { Node* n = t->r; delete t; return n; }
            if (!t->r)        { Node* n = t->l; delete t; return n; }
            Node* s = t->r;
            while (s->l) s = s->l;
            t->iv = s->iv;                          // copy successor
            t->r = erase(t->r, t->iv);              // remove duplicate copy
        }
        t->maxHi = std::max({t->iv.hi, maxHi(t->l), maxHi(t->r)});
        return t;
    }

    void query(Node* t, int p, std::vector<Interval>& out) const {
        if (!t) return;
        if (t->l && t->l->maxHi >= p) query(t->l, p, out);
        if (t->iv.lo <= p && t->iv.hi >= p) out.push_back(t->iv);
        if (t->iv.lo <= p && t->r && t->r->maxHi >= p) query(t->r, p, out);
    }

    void clear(Node* t) {
        if (!t) return;
        clear(t->l); clear(t->r); delete t;
    }

public:
    ~IntervalTree() { clear(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insert(root_, iv); }

    bool erase(const Interval& iv) {
        if (!contains(root_, iv)) return false;
        root_ = erase(root_, iv);
        return true;
    }

    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        query(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root_ == nullptr; }
};

static std::vector<Interval> vec(std::initializer_list<Interval> il) {
    std::vector<Interval> v(il);
    std::sort(v.begin(), v.end());
    return v;
}

int main() {
    // Empty tree.
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase({1, 2}));

    t.insert({1, 10});
    t.insert({5, 7});
    t.insert({12, 20});
    t.insert({0, 3});
    t.insert({7, 7});
    t.insert({5, 5});
    t.insert({2, 4});
    assert(!t.empty());

    // Overlaps and touching endpoints (closed intervals: p == endpoint counts).
    assert(t.query(-1) == vec({}));
    assert(t.query(0)  == vec({{0, 3}}));
    assert(t.query(4)  == vec({{1, 10}}));            // {2,4} ends exactly at 4
    assert(t.query(5)  == vec({{0, 3}, {1, 10}, {2, 4}, {5, 5}, {5, 7}, {7, 7}}));
    assert(t.query(7)  == vec({{1, 10}, {5, 5}, {5, 7}, {7, 7}}));
    assert(t.query(10) == vec({{1, 10}}));            // p touches hi endpoint
    assert(t.query(11) == vec({}));
    assert(t.query(12) == vec({{12, 20}}));           // p touches lo endpoint
    assert(t.query(100) == vec({}));

    // Erase existing intervals.
    assert(t.erase({5, 7}));
    assert(t.query(5) == vec({{0, 3}, {1, 10}, {2, 4}, {5, 5}, {7, 7}}));
    assert(t.erase({7, 7}));
    assert(t.query(7) == vec({{1, 10}, {5, 5}}));

    // Erase a nonexistent interval returns false.
    assert(!t.erase({9, 9}));
    assert(t.query(9) == vec({{1, 10}}));

    // Duplicates: erase removes exactly one copy.
    t.insert({5, 5});
    assert((t.query(5) == vec({{0, 3}, {1, 10}, {2, 4}, {5, 5}, {5, 5}})));
    assert(t.erase({5, 5}));
    assert(t.query(5) == vec({{0, 3}, {1, 10}, {2, 4}, {5, 5}}));

    // Erase everything, then query.
    for (auto iv : {std::pair<int,int>{0, 3}, {1, 10}, {2, 4}, {5, 5}, {12, 20}})
        assert(t.erase({iv.first, iv.second}));
    assert(t.empty());
    assert(t.query(0).empty());
    assert(t.query(5).empty());
    assert(t.query(12).empty());

    return 0;
}
