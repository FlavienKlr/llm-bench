#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <ostream>
#include <vector>

struct Interval {
    int lo, hi;
};

bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}

std::ostream& operator<<(std::ostream& os, const Interval& iv) {
    return os << "[" << iv.lo << "," << iv.hi << "]";
}

// Overlap test: closed intervals, touching endpoints count as overlap.
bool overlaps(const Interval& iv, int point) {
    return iv.lo <= point && point <= iv.hi;
}

class IntervalTree {
    struct Node {
        int center;                          // split point of this node
        std::vector<Interval> mid;           // intervals containing center
        std::unique_ptr<Node> left;          // intervals entirely left of center
        std::unique_ptr<Node> right;         // intervals entirely right of center
        explicit Node(int c) : center(c) {}
    };

    std::unique_ptr<Node> root_;

    void insertRec(std::unique_ptr<Node>& node, Interval iv) {
        if (!node) {
            node = std::make_unique(Node((iv.lo + iv.hi) / 2));
            node->mid.push_back(iv);
            return;
        }
        if (iv.hi < node->center) insertRec(node->left, iv);
        else if (iv.lo > node->center) insertRec(node->right, iv);
        else node->mid.push_back(iv);
    }

    void queryRec(const Node* node, int point, std::vector<Interval>& out) const {
        if (!node) return;
        // Every interval straddling the center might also contain `point`.
        for (const Interval& iv : node->mid)
            if (overlaps(iv, point)) out.push_back(iv);
        if (point == node->center) return;  // children cannot contain `point`
        if (point < node->center) queryRec(node->left.get(), point, out);
        else queryRec(node->right.get(), point, out);
    }

    bool eraseRec(Node* node, Interval iv) {
        if (!node) return false;
        if (iv.hi < node->center) return eraseRec(node->left.get(), iv);
        if (iv.lo > node->center) return eraseRec(node->right.get(), iv);
        auto it = std::find(node->mid.begin(), node->mid.end(), iv);
        if (it != node->mid.end()) {
            node->mid.erase(it);
            return true;
        }
        return false;
    }

    bool emptyRec(const Node* node) const {
        if (!node) return true;
        return node->mid.empty() && emptyRec(node->left.get())
               && emptyRec(node->right.get());
    }

public:
    void insert(Interval iv) {
        assert(iv.lo <= iv.hi);
        insertRec(root_, iv);
    }

    // Returns all intervals overlapping the (closed) query point.
    std::vector<Interval> query(int point) const {
        std::vector<Interval> out;
        queryRec(root_.get(), point, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    // Erases one occurrence of iv; returns true if found.
    bool erase(Interval iv) {
        return eraseRec(root_.get(), iv);
    }

    bool empty() const { return emptyRec(root_.get()); }
};

int main() {
    // --- empty tree ---
    IntervalTree empty;
    assert(empty.empty());
    assert(empty.query(0).empty());
    assert(!empty.erase({5, 9}));  // erase from empty tree fails

    // --- basic overlaps ---
    IntervalTree t;
    Interval a{1, 10}, b{6, 8}, c{12, 20}, d{10, 11};
    for (Interval iv : {a, b, c, d}) t.insert(iv);
    assert(!t.empty());

    auto at10 = t.query(10);  // [1,10], [6,8], [10,11]
    assert((at10 == std::vector<Interval>{{1, 10}, {6, 8}, {10, 11}}));

    auto at7 = t.query(7);    // [1,10], [6,8]
    assert((at7 == std::vector<Interval>{{1, 10}, {6, 8}}));

    auto at15 = t.query(15);  // [12,20]
    assert((at15 == std::vector<Interval>{{12, 20}}));

    assert(t.query(0).empty());   // before all intervals
    assert(t.query(100).empty()); // after all intervals

    // --- touching endpoints count as overlap ---
    IntervalTree touch;
    touch.insert({3, 5});
    touch.insert({5, 7});
    touch.insert({1, 3});
    auto at3 = touch.query(3);  // [1,3], [3,5] share endpoint 3
    assert((at3 == std::vector<Interval>{{1, 3}, {3, 5}}));
    auto at5 = touch.query(5);  // [3,5], [5,7] share endpoint 5
    assert((at5 == std::vector<Interval>{{3, 5}, {5, 7}}));

    // --- erase ---
    assert(t.erase({6, 8}));
    auto after = t.query(7);  // [6,8] gone
    assert((after == std::vector<Interval>{{1, 10}}));
    assert(!t.erase({6, 8}));         // already erased
    assert(!t.erase({99, 100}));      // never inserted

    // duplicate intervals: erase removes only one occurrence
    IntervalTree dup;
    dup.insert({2, 4});
    dup.insert({2, 4});
    assert(dup.query(3).size() == 2);
    assert(dup.erase({2, 4}));
    assert(dup.query(3).size() == 1);

    // --- single-point interval ---
    IntervalTree pt;
    pt.insert({4, 4});
    assert((pt.query(4) == std::vector<Interval>{{4, 4}}));
    assert(pt.query(3).empty());
    assert(pt.query(5).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
