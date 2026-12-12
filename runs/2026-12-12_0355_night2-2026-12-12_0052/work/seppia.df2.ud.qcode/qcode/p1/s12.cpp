#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    int maxEnd;
    std::vector<Interval> ints;
    std::shared_ptr<Node> left, right;
    int sz;
    Node(Interval iv) : maxEnd(iv.hi), sz(1) {
        ints.push_back(iv);
    }
};

class IntervalTree {
    std::shared_ptr<Node> root;

    int getEnd(const std::shared_ptr<Node>& n) { return n ? n->maxEnd : -2147483648; }
    int getSz(const std::shared_ptr<Node>& n) { return n ? n->sz : 0; }

    void update(Node* n) {
        if (!n) return;
        n->sz = getSz(n->left) + getSz(n->right) + (int)n->ints.size();
        n->maxEnd = std::max(getEnd(n->left), getEnd(n->right));
        for (auto& iv : n->ints) n->maxEnd = std::max(n->maxEnd, iv.hi);
    }

    static std::shared_ptr<Node> clone(std::shared_ptr<Node> n) {
        if (!n) return nullptr;
        auto c = std::make_shared<Node>(*n);
        c->left = clone(n->left);
        c->right = clone(n->right);
        return c;
    }

    std::shared_ptr<Node> insert(std::shared_ptr<Node> n, Interval iv) {
        if (!n) return std::make_shared<Node>(iv);
        // pick direction by comparing point to interval midpoint
        int mid = (n->ints[0].lo + n->ints[0].hi) / 2;
        int pt = (iv.lo + iv.hi) / 2;
        if (pt < mid)
            n->left = insert(n->left, iv);
        else
            n->right = insert(n->right, iv);
        // Also allow storing at this node if it straddles
        // For simplicity, store at leaf level based on point
        update(n.get());
        return n;
    }

    std::shared_ptr<Node> erase(std::shared_ptr<Node> n, Interval iv) {
        if (!n) return nullptr;
        // Check if in this node's direct list
        for (auto it = n->ints.begin(); it != n->ints.end(); ++it) {
            if (it->lo == iv.lo && it->hi == iv.hi) {
                n->ints.erase(it);
                update(n.get());
                return n;
            }
        }
        int mid = (n->ints[0].lo + n->ints[0].hi) / 2;
        int pt = (iv.lo + iv.hi) / 2;
        if (pt < mid)
            n->left = erase(n->left, iv);
        else
            n->right = erase(n->right, iv);
        update(n.get());
        return n;
    }

    void query(const std::shared_ptr<Node>& n, int pt, std::vector<Interval>& res) const {
        if (!n) return;
        if (n->maxEnd < pt) return; // no interval here can overlap pt
        if (getEnd(n->left) >= pt) query(n->left, pt, res);
        for (auto& iv : n->ints) {
            if (iv.lo <= pt && pt <= iv.hi) res.push_back(iv);
        }
        // go right if the splitting point allows overlap
        int mid = (n->ints[0].lo + n->ints[0].hi) / 2;
        if (pt >= mid) query(n->right, pt, res);
    }

public:
    IntervalTree() : root(nullptr) {}

    void insert(Interval iv) {
        root = insert(root, iv);
    }

    void erase(Interval iv) {
        root = erase(root, iv);
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        query(root, pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        auto r = t.query(5);
        assert(r.empty());
    }

    // Basic overlap tests
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({6, 9});

        // Point 2 overlaps [1,5] only
        auto r = t.query(2);
        assert(r.size() == 1);
        assert(r[0].lo == 1 && r[0].hi == 5);

        // Point 4 overlaps [1,5] and [3,8]
        r = t.query(4);
        assert(r.size() == 2);
        assert(r[0].lo == 1 && r[0].hi == 5);
        assert(r[1].lo == 3 && r[1].hi == 8);

        // Point 12 overlaps [10,15] only
        r = t.query(12);
        assert(r.size() == 1);
        assert(r[0].lo == 10 && r[0].hi == 15);
    }

    // Touching endpoints (inclusive overlap)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 6});
        t.insert({6, 10});

        // Point 3 overlaps both [1,3] and [3,6]
        auto r = t.query(3);
        assert(r.size() == 2);
        assert((r[0].lo == 1 && r[0].hi == 3) || (r[0].lo == 3 && r[0].hi == 6));
        assert((r[1].lo == 1 && r[1].hi == 3) || (r[1].lo == 3 && r[1].hi == 6));

        // Point 10 overlaps [6,10]
        r = t.query(10);
        assert(r.size() == 1);
        assert(r[0].lo == 6 && r[0].hi == 10);

        // Point 0 overlaps nothing
        r = t.query(0);
        assert(r.empty());
    }

    // Erase tests
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({6, 9});
        t.insert({12, 14});

        // Erase [10,15]
        t.erase({10, 15});
        auto r = t.query(12);
        // [6,9] does NOT overlap 12, [12,14] does
        assert(r.size() == 1);
        assert(r[0].lo == 12 && r[0].hi == 14);

        // Erase [12,14]
        t.erase({12, 14});
        r = t.query(12);
        assert(r.empty());

        // Erase [3,8] and verify
        t.erase({3, 8});
        r = t.query(4);
        // [1,5] overlaps 4, [3,8] removed
        assert(r.size() == 1);
        assert(r[0].lo == 1 && r[0].hi == 5);

        // Erase last interval
        t.erase({1, 5});
        t.erase({6, 9});
        r = t.query(3);
        assert(r.empty());
        r = t.query(7);
        assert(r.empty());
    }

    // Insert then erase non-existent (should not crash)
    {
        IntervalTree t;
        t.insert({2, 4});
        t.erase({5, 7});  // no-op
        auto r = t.query(3);
        assert(r.size() == 1);
        assert(r[0].lo == 2 && r[0].hi == 4);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
