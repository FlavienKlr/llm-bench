#include <cassert>
#include <algorithm>
#include <memory>
#include <limits>
#include <vector>

struct Interval {
    int low, high;
    bool operator<(const Interval& o) const {
        return low != o.low ? low < o.low : high < o.high;
    }
    bool operator==(const Interval& o) const { return low == o.low && high == o.high; }
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHigh; // max high endpoint in this subtree
        std::unique_ptr<Node> left, right;
        explicit Node(Interval i) : iv(i), maxHigh(i.high) {}
    };
    std::unique_ptr<Node> root_;

    static int maxHighOf(const Node* n) {
        return n ? n->maxHigh : std::numeric_limits<int>::min();
    }

    static std::unique_ptr<Node> insertRec(std::unique_ptr<Node> n, Interval iv) {
        if (!n) return std::make_unique<Node>(iv);
        if (iv < n->iv) n->left = insertRec(std::move(n->left), iv);
        else            n->right = insertRec(std::move(n->right), iv);
        n->maxHigh = std::max({n->iv.high, maxHighOf(n->left.get()), maxHighOf(n->right.get())});
        return n;
    }

    static bool eraseRec(std::unique_ptr<Node>& n, Interval iv) {
        if (!n) return false;
        if (iv == n->iv) {
            if (!n->left)       { n = std::move(n->right); return true; }
            else if (!n->right) { n = std::move(n->left);  return true; }
            Node* s = n->right.get();
            while (s->left) s = s->left.get();   // successor: min of right subtree
            n->iv = s->iv;
            eraseRec(n->right, n->iv);           // remove duplicate successor node
        } else if (iv < n->iv) {
            eraseRec(n->left, iv);
        } else {
            eraseRec(n->right, iv);
        }
        n->maxHigh = std::max({n->iv.high, maxHighOf(n->left.get()), maxHighOf(n->right.get())});
        return true;
    }

    static void collectRec(const Node* n, int p, std::vector<Interval>& out) {
        if (!n) return;
        if (maxHighOf(n->left.get()) >= p) collectRec(n->left.get(), p, out);
        if (n->iv.low <= p) {                    // this node and right subtree can still overlap
            if (n->iv.high >= p) out.push_back(n->iv);
            collectRec(n->right.get(), p, out);
        }
    }

    static int count(const Node* n) { return n ? 1 + count(n->left.get()) + count(n->right.get()) : 0; }

public:
    void insert(Interval iv) { root_ = insertRec(std::move(root_), iv); }
    bool erase(Interval iv) { return eraseRec(root_, iv); }
    std::vector<Interval> query(int p) const {  // all intervals with low <= p <= high
        std::vector<Interval> out;
        collectRec(root_.get(), p, out);
        return out;
    }
    bool empty() const { return !root_; }
    int size() const { return count(root_.get()); }
};

static bool contains(std::vector<Interval>& v, Interval iv) {
    return std::find(v.begin(), v.end(), iv) != v.end();
}

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(0).empty());          // empty tree query

    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({10, 12});
    t.insert({10, 14});
    t.insert({15, 20});
    assert(!t.empty());
    assert(t.size() == 5);

    // overlaps in the middle
    auto q = t.query(4);
    assert(q.size() == 2 && contains(q, {1, 5}) && contains(q, {3, 8}));

    // touching endpoints (inclusive intervals)
    q = t.query(5);
    assert(q.size() == 2 && contains(q, {1, 5}));
    q = t.query(20);
    assert(q.size() == 1 && contains(q, {15, 20}));
    q = t.query(0);
    assert(q.empty());
    q = t.query(9);                      // gap between 8 and 10
    assert(q.empty());
    q = t.query(10);                     // duplicate low endpoints
    assert(q.size() == 2 && contains(q, {10, 12}) && contains(q, {10, 14}));

    // erase existing and missing
    assert(t.erase({3, 8}));
    assert(!t.erase({3, 8}));
    assert(t.erase({7, 7}));
    assert(t.size() == 4);
    q = t.query(4);
    assert(q.size() == 1 && contains(q, {1, 5}));
    q = t.query(8);
    assert(q.empty());                   // stale maxHigh must not resurface

    // erase nodes affecting subtree maxima
    assert(t.erase({1, 5}));
    assert(t.erase({15, 20}));
    q = t.query(2);
    assert(q.empty());
    q = t.query(11);
    assert(q.size() == 2);

    // erase a node with two children (max recomputation path)
    t.insert({6, 100});
    t.insert({7, 8});
    assert(t.erase({6, 100}));
    assert(t.query(50).empty());
    q = t.query(7);
    assert(q.size() == 1 && contains(q, {7, 8}));

    // erase everything, tree becomes empty
    for (Interval iv : {Interval{10, 12}, Interval{10, 14}, Interval{7, 8}})
        assert(t.erase(iv));
    assert(t.empty() && t.size() == 0);
    assert(t.query(10).empty());

    // reinsert into emptied tree still works
    t.insert({2, 3});
    q = t.query(3);
    assert(q.size() == 1 && contains(q, {2, 3}));

    return 0;
}
