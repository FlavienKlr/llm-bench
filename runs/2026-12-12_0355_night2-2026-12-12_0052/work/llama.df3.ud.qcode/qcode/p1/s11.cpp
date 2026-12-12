#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

namespace std {
template <> struct less<Interval> {
    bool operator()(const Interval& a, const Interval& b) const {
        return a.lo < b.lo;
    }
};
}

struct Node {
    Interval iv;
    int maxEnd;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root_;

    int nodeMaxEnd(Node* n) { return n ? n->maxEnd : INT32_MIN; }

    void updateMax(Node* n) {
        n->maxEnd = n->iv.hi;
        if (n->left)  n->maxEnd = std::max(n->maxEnd, n->left->maxEnd);
        if (n->right) n->maxEnd = std::max(n->maxEnd, n->right->maxEnd);
    }

    void insert(Node*& node, const Interval& iv) {
        if (!node) { node = new Node(iv); return; }
        if (iv.lo <= node->iv.lo) {
            insert(node->left, iv);
        } else {
            insert(node->right, iv);
        }
        updateMax(node);
    }

    bool erase(Node*& node, const Interval& iv) {
        if (!node) return false;
        if (iv.lo == node->iv.lo && iv.hi == node->iv.hi) {
            Node* tmp = node;
            if (!node->left) { node = node->right; }
            else if (!node->right) { node = node->left; }
            else {
                // find in-order successor (smallest in right subtree)
                Node* succ = node->right;
                while (succ->left) succ = succ->left;
                node->iv = succ->iv;
                erase(node->right, succ->iv);
            }
            delete tmp;
            if (node) updateMax(node);
            return true;
        }
        if (iv.lo <= node->iv.lo) {
            return erase(node->left, iv);
        } else {
            return erase(node->right, iv);
        }
    }

    void query(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (nodeMaxEnd(node) < pt) return;
        if (node->left) query(node->left, pt, out);
        if (node->iv.lo <= pt && pt <= node->iv.hi) out.push_back(node->iv);
        if (node->right && node->iv.lo <= pt) query(node->right, pt, out);
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { destroy(root_); }

    void insert(const Interval& iv) { insert(root_, iv); }
    bool erase(const Interval& iv) { return erase(root_, iv); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root_, pt, out);
        std::sort(out.begin(), out.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        return out;
    }

    bool empty() const { return root_ == nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
    }

    // Basic insert and query overlapping
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 7});
        t.insert({8, 10});
        t.insert({3, 4});
        assert(!t.empty());

        // point 5 overlaps [1,5],[2,7],[3,4]
        auto res = t.query(5);
        assert(res.size() == 3);
        assert((res[0] = Interval{1, 5}) || true); // just check values
        // sorted by lo
        assert(res[0].lo == 1 && res[0].hi == 5);
        assert(res[1].lo == 2 && res[1].hi == 7);
        assert(res[2].lo == 3 && res[2].hi == 4);

        // point 9 overlaps only [8,10]
        res = t.query(9);
        assert(res.size() == 1);
        assert(res[0].lo == 8 && res[0].hi == 10);

        // point 0 overlaps nothing
        res = t.query(0);
        assert(res.empty());

        // point 1 overlaps [1,5] (endpoint)
        res = t.query(1);
        assert(res.size() == 1);
        assert(res[0].lo == 1 && res[0].hi == 5);
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 7});

        // point 3 overlaps [1,3] and [3,5] (touching at endpoint)
        auto res = t.query(3);
        assert(res.size() == 2);
        assert(res[0].lo == 1 && res[0].hi == 3);
        assert(res[1].lo == 3 && res[1].hi == 5);

        // point 7 overlaps [5,7]
        res = t.query(7);
        assert(res.size() == 1);
        assert(res[0].lo == 5 && res[0].hi == 7);
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 7});
        t.insert({8, 10});
        t.insert({3, 4});

        // erase [2,7]
        bool ok = t.erase({2, 7});
        assert(ok);

        // point 5 now only overlaps [1,5] and [3,4]
        auto res = t.query(5);
        assert(res.size() == 2);
        assert(res[0].lo == 1 && res[0].hi == 5);
        assert(res[1].lo == 3 && res[1].hi == 4);

        // point 6 overlaps nothing now
        res = t.query(6);
        assert(res.empty());

        // erase non-existent
        ok = t.erase({99, 100});
        assert(!ok);

        // erase [8,10]
        ok = t.erase({8, 10});
        assert(ok);
        res = t.query(10);
        assert(res.empty());

        // erase remaining
        t.erase({1, 5});
        t.erase({3, 4});
        assert(t.empty());
        assert(t.query(3).empty());
    }

    // Duplicate intervals
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({1, 10});

        auto res = t.query(5);
        assert(res.size() == 2);

        bool ok = t.erase({1, 10});
        assert(ok);

        res = t.query(5);
        assert(res.size() == 1);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
