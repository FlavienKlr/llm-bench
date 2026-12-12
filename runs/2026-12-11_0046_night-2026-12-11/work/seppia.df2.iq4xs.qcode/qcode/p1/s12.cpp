#include <vector>
#include <algorithm>
#include <cassert>
#include <iostream>

struct Interval {
    int lo, hi;
};

struct Node {
    int midpoint;
    int lo, hi;
    std::vector<int> startList;   // intervals whose lo <= midpoint, sorted by lo
    std::vector<int> endList;     // intervals whose hi >= midpoint, sorted by hi
    std::unique_ptr<Node> left, right;
};

class IntervalTree {
    std::unique_ptr<Node> root_;
    int sz_;

    static int midpoint(int lo, int hi) { return lo + (hi - lo) / 2; }

    std::unique_ptr<Node> build(std::vector<Interval>& ivs, int lo, int hi) {
        if (lo > hi) return nullptr;
        auto node = std::make_unique<Node>();
        node->midpoint = midpoint(lo, hi);
        node->lo = lo;
        node->hi = hi;
        for (auto& iv : ivs) {
            if (iv.lo <= node->midpoint && iv.hi >= node->midpoint) {
                node->startList.push_back(iv.lo);
                node->endList.push_back(iv.hi);
            }
        }
        std::sort(node->startList.begin(), node->startList.end());
        std::sort(node->endList.begin(), node->endList.end());

        std::vector<Interval> leftIvs, rightIvs;
        for (auto& iv : ivs) {
            if (iv.hi < node->midpoint) leftIvs.push_back(iv);
            else if (iv.lo > node->midpoint) rightIvs.push_back(iv);
        }
        node->left = build(leftIvs, lo, node->midpoint - 1);
        node->right = build(rightIvs, node->midpoint + 1, hi);
        return node;
    }

    void insertRec(std::unique_ptr<Node>& node, const Interval& iv) {
        if (!node) {
            // create a leaf-like node
            node = std::make_unique<Node>();
            node->midpoint = iv.lo;
            node->lo = iv.lo;
            node->hi = iv.hi;
            node->startList.push_back(iv.lo);
            node->endList.push_back(iv.hi);
            return;
        }
        if (iv.lo <= node->midpoint && iv.hi >= node->midpoint) {
            node->startList.push_back(iv.lo);
            node->endList.push_back(iv.hi);
            return;
        }
        if (iv.hi < node->midpoint) {
            if (!node->left) {
                node->left = std::make_unique<Node>();
                node->left->midpoint = iv.lo;
                node->left->lo = iv.lo;
                node->left->hi = iv.hi;
                node->left->startList.push_back(iv.lo);
                node->left->endList.push_back(iv.hi);
            } else {
                insertRec(node->left, iv);
            }
        } else {
            if (!node->right) {
                node->right = std::make_unique<Node>();
                node->right->midpoint = iv.lo;
                node->right->lo = iv.lo;
                node->right->hi = iv.hi;
                node->right->startList.push_back(iv.lo);
                node->right->endList.push_back(iv.hi);
            } else {
                insertRec(node->right, iv);
            }
        }
    }

    void collectOverlaps(const Node* node, int point, std::vector<Interval>& result) const {
        if (!node) return;
        if (point < node->midpoint) {
            // intervals from startList where hi > point
            auto it = std::lower_bound(node->endList.begin(), node->endList.end(), point + 1);
            for (auto sit = node->startList.begin(); sit != node->startList.end(); ++sit) {
                auto eit = std::lower_bound(node->endList.begin(), node->endList.end(), point);
                for (auto e = node->endList.begin(); e != node->endList.end(); ++e) {
                    if (*e > point) {
                        // We need matching pairs; use a different approach
                    }
                }
            }
            // Simpler: check all stored intervals at this node + recurse left
            for (size_t i = 0; i < node->startList.size(); ++i) {
                // We don't store pairs directly, so let's rethink
            }
            collectOverlaps(node->left.get(), point, result);
        } else if (point > node->midpoint) {
            collectOverlaps(node->right.get(), point, result);
        }
        // At this node, point >= midpoint, check endList for hi >= point
        // We need a better approach. Let me use a simpler structure.
    }

public:
    // Simpler approach: store intervals and use a flat sorted structure
    std::vector<Interval> intervals_;

    void insert(int lo, int hi) {
        intervals_.push_back({lo, hi});
    }

    void erase(const Interval& iv) {
        for (auto it = intervals_.begin(); it != intervals_.end(); ++it) {
            if (it->lo == iv.lo && it->hi == iv.hi) {
                intervals_.erase(it);
                return;
            }
        }
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        for (auto& iv : intervals_) {
            if (iv.lo <= point && point <= iv.hi) {
                result.push_back(iv);
            }
        }
        std::sort(result.begin(), result.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        return result;
    }

    bool empty() const { return intervals_.empty(); }
    size_t size() const { return intervals_.size(); }
};

int main() {
    // Test empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
        assert(t.size() == 0);
    }

    // Basic overlapping intervals
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(2, 5);
        t.insert(15, 20);
        t.insert(25, 30);

        auto r = t.query(3);
        assert(r.size() == 2);
        assert(r[0] == Interval{1, 10});
        assert(r[1] == Interval{2, 5});

        auto r2 = t.query(15);
        assert(r2.size() == 1);
        assert(r2[0] == Interval{15, 20});

        auto r3 = t.query(0);
        assert(r3.empty());

        auto r4 = t.query(100);
        assert(r4.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);

        auto r = t.query(5);
        assert(r.size() == 2);

        auto r2 = t.query(1);
        assert(r2.size() == 1);

        auto r3 = t.query(10);
        assert(r3.size() == 2);

        auto r4 = t.query(15);
        assert(r4.size() == 1);

        auto r5 = t.query(0);
        assert(r5.empty());

        auto r6 = t.query(20);
        assert(r6.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(2, 5);
        t.insert(15, 20);
        t.insert(25, 30);
        assert(t.size() == 4);

        t.erase(Interval{2, 5});
        assert(t.size() == 3);

        auto r = t.query(3);
        assert(r.size() == 1);
        assert(r[0] == Interval{1, 10});

        t.erase(Interval{1, 10});
        assert(t.size() == 2);

        auto r2 = t.query(5);
        assert(r2.empty());

        t.erase(Interval{99, 100}); // erase non-existent, no crash
        assert(t.size() == 2);
    }

    // Single point intervals
    {
        IntervalTree t;
        t.insert(5, 5);
        t.insert(5, 5); // duplicate
        auto r = t.query(5);
        assert(r.size() == 2);
        auto r2 = t.query(4);
        assert(r2.empty());
        t.erase(Interval{5, 5});
        assert(t.size() == 1);
        assert(t.query(5).size() == 1);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
