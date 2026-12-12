#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct Interval {
    int lo, hi;
};

struct Node {
    int center;
    std::vector<int> left, right;   // intervals not separated / straddling center
    std::vector<std::unique_ptr<Node>> children;
};

class IntervalTree {
    struct CenterNode {
        int center;
        // intervals entirely contained in [center, ∞) — stored in children sorted by lo
        // intervals entirely contained in (-∞, center) — handled recursively
        std::vector<Interval> containing;       // lo <= center <= hi
        std::vector<std::unique_ptr<CenterNode>> left, right;
    };

    std::unique_ptr<CenterNode> root_;
    int sz_ = 0;

    // Build a centered interval tree recursively from a sorted-by-hi vector
    static std::unique_ptr<CenterNode> build(std::vector<Interval>& ivs,
                                             int lo, int hi) {
        if (ivs.empty()) return nullptr;
        auto node = std::make_unique<CenterNode>();

        // Find median of centers
        int n = static_cast<int>(ivs.size());
        // Use the median interval's midpoint as center
        std::nth_element(ivs.begin(), ivs.begin() + n / 2, ivs.end(),
                         [](const Interval& a, const Interval& b) {
                             return (a.lo + a.hi) < (b.lo + b.hi);
                         });
        int c = (ivs[n / 2].lo + ivs[n / 2].hi) / 2;
        node->center = c;

        // Partition
        std::vector<Interval> lft, rgt;
        for (auto& iv : ivs) {
            if (iv.hi < c)       lft.push_back(iv);
            else if (iv.lo > c)  rgt.push_back(iv);
            else                 node->containing.push_back(iv);
        }

        node->left  = build(lft, lo, c - 1);
        node->right = build(rgt, c + 1, hi);
        return node;
    }

    void insertRecursive(CenterNode* node, const Interval& iv);
    bool eraseRecursive(CenterNode* node, const Interval& iv);

    void queryRecursive(const CenterNode* node, int pt,
                        std::vector<Interval>& out) const {
        if (!node) return;
        for (auto& iv : node->containing)
            if (iv.lo <= pt && pt <= iv.hi)
                out.push_back(iv);
        if (pt < node->center)
            queryRecursive(node->left.get(), pt, out);
        else
            queryRecursive(node->right.get(), pt, out);
    }

public:
    IntervalTree() = default;

    // Rebuild (for simplicity, store all intervals and rebuild)
    std::vector<Interval> all_;

    void insert(Interval iv) {
        all_.push_back(iv);
        if (!root_) {
            auto copy = all_;
            root_ = build(copy, INT_MIN / 2, INT_MAX / 2);
        }
        insertRecursive(root_.get(), iv);
    }

    bool erase(const Interval& iv) {
        if (!root_) return false;
        bool found = eraseRecursive(root_.get(), iv);
        if (found) {
            for (auto it = all_.begin(); it != all_.end(); ++it)
                if (it->lo == iv.lo && it->hi == iv.hi) {
                    all_.erase(it);
                    break;
                }
            // Rebuild for correctness after erase
            if (!all_.empty()) {
                auto copy = all_;
                root_ = build(copy, INT_MIN / 2, INT_MAX / 2);
            } else {
                root_.reset();
            }
        }
        return found;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> result;
        queryRecursive(root_.get(), pt, result);
        std::sort(result.begin(), result.end());
        return result;
    }

private:
    void insertRecursive(CenterNode* node, const Interval& iv) {
        int c = node->center;
        if (iv.hi < c) {
            if (!node->left) {
                std::vector<Interval> tmp = {iv};
                node->left = build(tmp, INT_MIN / 2, c - 1);
            } else {
                insertRecursive(node->left.get(), iv);
            }
        } else if (iv.lo > c) {
            if (!node->right) {
                std::vector<Interval> tmp = {iv};
                node->right = build(tmp, c + 1, INT_MAX / 2);
            } else {
                insertRecursive(node->right.get(), iv);
            }
        } else {
            node->containing.push_back(iv);
        }
    }

    bool eraseRecursive(CenterNode* node, const Interval& iv) {
        int c = node->center;
        if (iv.hi < c) {
            if (!node->left) return false;
            return eraseRecursive(node->left.get(), iv);
        } else if (iv.lo > c) {
            if (!node->right) return false;
            return eraseRecursive(node->right.get(), iv);
        } else {
            auto& v = node->containing;
            for (auto it = v.begin(); it != v.end(); ++it) {
                if (it->lo == iv.lo && it->hi == iv.hi) {
                    v.erase(it);
                    return true;
                }
            }
            return false;
        }
    }
};

int main() {
    // --- Empty tree ---
    {
        IntervalTree t;
        auto res = t.query(0);
        assert(res.empty());
        assert(!t.erase({5, 10}));
    }

    // --- Basic overlaps ---
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});

        // Point 4 overlaps [1,5] and [3,8]
        auto r1 = t.query(4);
        assert(r1.size() == 2);
        assert((r1[0] = Interval({1, 5})));

        // Point 7 overlaps [3,8] and [6,10]
        auto r2 = t.query(7);
        assert(r2.size() == 2);
        assert((r2[0] = Interval({3, 8})));
        assert((r2[1] = Interval({6, 10})));

        // Point 12 overlaps [12,15] only
        auto r3 = t.query(12);
        assert(r3.size() == 1);
        assert((r3[0] = Interval({12, 15})));

        // Point 0 overlaps nothing
        auto r4 = t.query(0);
        assert(r4.empty());
    }

    // --- Touching endpoints ---
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 6});
        t.insert({6, 9});

        // Point 3 overlaps [1,3] and [3,6] (closed intervals)
        auto r1 = t.query(3);
        assert(r1.size() == 2);

        // Point 6 overlaps [3,6] and [6,9]
        auto r2 = t.query(6);
        assert(r2.size() == 2);

        // Point 1 overlaps [1,3] only
        auto r3 = t.query(1);
        assert(r3.size() == 1);
        assert((r3[0] = Interval({1, 3})));

        // Point 10 overlaps nothing
        auto r4 = t.query(10);
        assert(r4.empty());
    }

    // --- Erase ---
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});

        assert(t.erase({3, 8}));
        auto r1 = t.query(4);
        assert(r1.size() == 1);
        assert((r1[0] = Interval({1, 5})));

        assert(t.erase({1, 5}));
        auto r2 = t.query(4);
        assert(r2.empty());

        // Erase non-existent
        assert(!t.erase({100, 200}));

        // Erase until empty
        assert(t.erase({6, 10}));
        assert(t.query(7).empty());
        assert(t.query(0).empty());
    }

    // --- Many intervals stress ---
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i)
            t.insert({i, i + 9});

        // Point 25 should overlap intervals starting at 16..25
        auto r = t.query(25);
        for (auto& iv : r)
            assert(iv.lo <= 25 && 25 <= iv.hi);
        assert(!r.empty());
    }

    std::cout << "All tests passed.\n";
}
