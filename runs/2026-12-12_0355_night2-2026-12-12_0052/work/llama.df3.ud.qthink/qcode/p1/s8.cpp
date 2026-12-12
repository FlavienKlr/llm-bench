#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

struct Interval {
    int low = 0, high = 0;
};
bool operator<(const Interval& a, const Interval& b) {
    return a.low != b.low ? a.low < b.low : a.high < b.high;
}
bool operator==(const Interval& a, const Interval& b) {
    return a.low == b.low && a.high == b.high;
}
std::ostream& operator<<(std::ostream& os, const Interval& iv) {
    return os << '[' << iv.low << ',' << iv.high << ']';
}

// Augmented BST keyed by (low, high); each node stores the maximum high
// of its subtree so point queries can prune whole branches.
class IntervalTree {
    struct Node {
        Interval iv;
        int maxHigh;
        int cnt;
        std::unique_ptr<Node> l, r;
        explicit Node(Interval i) : iv(i), maxHigh(i.high), cnt(1) {}
    };

    static void fix(Node* n) {
        n->maxHigh = n->iv.high;
        n->cnt = 1;
        if (n->l) {
            n->maxHigh = std::max(n->maxHigh, n->l->maxHigh);
            n->cnt += n->l->cnt;
        }
        if (n->r) {
            n->maxHigh = std::max(n->maxHigh, n->r->maxHigh);
            n->cnt += n->r->cnt;
        }
    }

    static std::unique_ptr<Node> insertRec(std::unique_ptr<Node> node, Interval iv) {
        if (!node) return std::make_unique<Node>(iv);
        if (iv < node->iv) node->l = insertRec(std::move(node->l), iv);
        else node->r = insertRec(std::move(node->r), iv);
        fix(node.get());
        return node;
    }

    static std::unique_ptr<Node> eraseRec(std::unique_ptr<Node> node, Interval iv) {
        if (!node) return nullptr;
        if (iv == node->iv) {
            if (!node->l) return std::move(node->r);
            if (!node->r) return std::move(node->l);
            Node* s = node->r.get();                 // in-order successor
            while (s->l) s = s->l.get();
            Interval succ = s->iv;
            node->iv = succ;
            node->r = eraseRec(std::move(node->r), succ);
            fix(node.get());
            return node;
        }
        if (iv < node->iv) node->l = eraseRec(std::move(node->l), iv);
        else node->r = eraseRec(std::move(node->r), iv);
        fix(node.get());
        return node;
    }

    static void collect(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHigh < p) return;            // no high in subtree reaches p
        collect(n->l.get(), p, out);
        if (n->iv.low <= p && p <= n->iv.high) out.push_back(n->iv);
        if (n->iv.low <= p) collect(n->r.get(), p, out);  // right keys may still reach p
    }

public:
    void insert(Interval iv) { root_ = insertRec(std::move(root_), iv); }
    void erase(Interval iv) { root_ = eraseRec(std::move(root_), iv); }

    std::vector<Interval> query(int p) const {       // all intervals with low <= p <= high
        std::vector<Interval> out;
        collect(root_.get(), p, out);
        return out;
    }
    bool empty() const { return !root_; }
    int size() const { return root_ ? root_->cnt : 0; }

private:
    std::unique_ptr<Node> root_;
};

int main() {
    // Empty tree.
    IntervalTree t;
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(0).empty());
    assert(t.query(-5).empty());
    t.erase({1, 2});  // erasing from an empty tree is a no-op
    assert(t.empty());

    // Plain overlaps and outside-the-range queries.
    t.insert({1, 5});
    t.insert({3, 9});
    t.insert({6, 10});
    t.insert({8, 12});
    t.insert({13, 20});
    assert(!t.empty());
    assert(t.size() == 5);

    auto q7 = t.query(7);
    assert(q7.size() == 2);
    assert(q7[0] == Interval{3, 9} && q7[1] == Interval{6, 10});
    assert(t.query(0).empty());
    assert(t.query(21).empty());
    auto q1 = t.query(1);
    assert(q1.size() == 1 && q1[0] == Interval{1, 5});
    auto q5 = t.query(5);
    assert(q5.size() == 2 && q5[0] == Interval{1, 5} && q5[1] == Interval{3, 9});

    // Touching endpoints: closed intervals sharing a point both overlap it.
    IntervalTree touch;
    touch.insert({1, 5});
    touch.insert({5, 9});
    auto tq = touch.query(5);
    assert(tq.size() == 2);
    assert(tq[0] == Interval{1, 5} && tq[1] == Interval{5, 9});
    assert(touch.query(4).size() == 1);
    assert(touch.query(6).size() == 1);
    assert(touch.query(0).empty());
    assert(touch.query(10).empty());

    // Erase removes the interval and keeps the maxima consistent.
    t.erase({6, 10});
    assert(t.size() == 4);
    auto q7b = t.query(7);
    assert(q7b.size() == 1 && q7b[0] == Interval{3, 9});
    t.erase({1, 5});
    t.erase({13, 20});
    assert(t.size() == 2);
    auto q9 = t.query(9);
    assert(q9.size() == 2 && q9[0] == Interval{3, 9} && q9[1] == Interval{8, 12});
    t.erase({3, 9});
    t.erase({8, 12});
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(9).empty());

    // maxHigh must shrink after removing the tall interval.
    IntervalTree tall;
    tall.insert({1, 100});
    tall.insert({2, 3});
    assert(tall.query(50).size() == 1);
    tall.erase({1, 100});
    assert(tall.size() == 1);
    assert(tall.query(50).empty());
    assert(tall.query(2).size() == 1);

    // Duplicates and erasing a value that is not stored.
    IntervalTree dup;
    for (int i = 0; i < 3; ++i) dup.insert({2, 4});
    assert(dup.size() == 3);
    assert(dup.query(3).size() == 3);
    dup.erase({2, 4});
    assert(dup.size() == 2);
    assert(dup.query(3).size() == 2);
    dup.erase({2, 5});  // absent: nothing changes
    assert(dup.size() == 2);
    dup.erase({2, 4});
    dup.erase({2, 4});
    assert(dup.empty());

    IntervalTree demo;
    for (auto iv : {Interval{1, 5}, Interval{3, 9}, Interval{6, 10},
                    Interval{8, 12}, Interval{13, 20}})
        demo.insert(iv);
    std::cout << "overlapping 7: ";
    for (Interval iv : demo.query(7)) std::cout << iv << ' ';
    std::cout << "\nAll tests passed.\n";
    return 0;
}
