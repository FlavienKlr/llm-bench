#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval &o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
    bool operator==(const Interval &o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    struct Node {
        int lo, hi, maxEnd;
        int size; // intervals in subtree
        std::vector<Interval> ints;
        std::unique_ptr<Node> left, right;

        Node(int l, int h, std::vector<Interval> iv)
            : lo(l), hi(h), maxEnd(h), size(0), ints(std::move(iv)) {}

        void pushUp() {
            maxEnd = hi;
            for (auto &i : ints) maxEnd = std::max(maxEnd, i.hi);
            if (left) maxEnd = std::max(maxEnd, left->maxEnd);
            if (right) maxEnd = std::max(maxEnd, right->maxEnd);
            size = static_cast<int>(ints.size());
            if (left) size += left->size;
            if (right) size += right->size;
        }
        int lSize() const { return left ? left->size : 0; }
        void insert(int v, const Interval &iv);
        void erase(int v, const Interval &iv);
        void query(int p, std::vector<Interval> &out) const;
    };

    std::unique_ptr<Node> root;

    void Node::insert(int v, const Interval &iv) {
        if (static_cast<int>(ints.size()) < 8 &&
            (!left || !right)) { // small node, keep as list
            ints.push_back(iv);
            std::sort(ints.begin(), ints.end());
            pushUp();
            return;
        }
        int lsz = lSize();
        if (v < ints[lsz].lo || (lsz == 0 && v <= ints[0].lo)) {
            if (!left) { left = std::make_unique<Node>(v, iv.hi, std::vector{iv}); left->pushUp(); }
            else left->insert(v, iv);
        } else if (v > ints[lsz].lo) {
            if (!right) { right = std::make_unique<Node>(v, iv.hi, std::vector{iv}); right->pushUp(); }
            else right->insert(v, iv);
        } else {
            ints.push_back(iv);
            std::sort(ints.begin(), ints.end());
        }
        pushUp();
    }

    void Node::erase(int v, const Interval &iv) {
        int lsz = lSize();
        if (v < ints[lsz].lo || (lsz == 0 && v <= ints[0].lo)) {
            if (left) { left->erase(v, iv); }
        } else if (v > ints[lsz].lo) {
            if (right) { right->erase(v, iv); }
        } else {
            ints.erase(std::remove(ints.begin(), ints.end(), iv), ints.end());
        }
        pushUp();
    }

    void Node::query(int p, std::vector<Interval> &out) const {
        for (auto &iv : ints) {
            if (iv.lo <= p && p <= iv.hi) out.push_back(iv);
        }
        if (left && left->minStart() <= p) left->query(p, out);
        if (right && p < ints[lsz].lo) return;
        if (right && p >= ints[lsz].lo) right->query(p, out);
    }

    int Node::minStart() const {
        int m = lo;
        for (auto &iv : ints) m = std::min(m, iv.lo);
        if (left) m = std::min(m, left->minStart());
        return m;
    }

public:
    void insert(const Interval &iv) {
        if (!root) { root = std::make_unique<Node>(iv.lo, iv.hi, std::vector{iv}); root->pushUp(); }
        else root->insert(iv.lo, iv);
    }

    void erase(const Interval &iv) {
        if (root) {
            root->erase(iv.lo, iv);
            if (root->size == 0) root.reset();
        }
    }

    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        if (root) root->query(p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    int size() const { return root ? root->size : 0; }
    bool empty() const { return size() == 0; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        t.erase({3, 5}); // erase from empty, no crash
        assert(t.empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 4});
        t.insert({3, 7});
        t.insert({8, 10});
        t.insert({5, 6});
        t.insert({2, 3});

        auto q = t.query(3);
        assert(q.size() == 3); // [1,4], [3,7], [2,3]

        q = t.query(8);
        assert(q.size() == 1);
        assert(q[0] == Interval{8, 10});

        q = t.query(100);
        assert(q.empty());

        q = t.query(0);
        assert(q.empty());
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 8});

        auto q = t.query(3);
        assert(q.size() == 2); // [1,3] and [3,5]

        q = t.query(5);
        assert(q.size() == 2); // [3,5] and [5,8]

        q = t.query(4);
        assert(q.size() == 1);
        assert(q[0] == Interval{3, 5});
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 4});
        t.insert({3, 7});
        t.insert({8, 10});
        t.insert({5, 6});

        assert(t.query(5).size() == 2); // [3,7], [5,6]

        t.erase({5, 6});
        assert(t.query(5).size() == 1); // [3,7]

        t.erase({3, 7});
        assert(t.query(3).size() == 1); // [1,4]

        t.erase({1, 4});
        t.erase({8, 10});
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Duplicate intervals
    {
        IntervalTree t;
        t.insert({2, 5});
        t.insert({2, 5});

        auto q = t.query(3);
        assert(q.size() == 2);

        t.erase({2, 5});
        q = t.query(3);
        assert(q.size() == 1);

        t.erase({2, 5});
        assert(t.empty());
    }

    // Larger set
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i) t.insert({i * 2, i * 2 + 5});

        auto q = t.query(20);
        assert(q.size() == 4); // intervals covering 20: [16,21],[18,23],[20,25] -> need 3..4

        for (int i = 0; i < 50; ++i) t.erase({i * 2, i * 2 + 5});
        assert(t.empty());
    }

    std::cerr << "All tests passed.\n";
    return 0;
}
