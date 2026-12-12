#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    int center;
    std::vector<std::pair<int,int>> intervals; // (lo, hi) pairs
    std::vector<std::shared_ptr<Node>> left, right;

    explicit Node(int c) : center(c) {}
};

class IntervalTree {
    std::shared_ptr<Node> root_;
    int universe_lo_, universe_hi_;

    static int midOf(int lo, int hi) { return lo + (hi - lo) / 2; }

    bool overlapsCenter(int lo, int hi, int c) const { return lo <= c && c <= hi; }

    bool fitsLeft(int lo, int hi, int c) const { return hi < c; }

    static bool leftOfCenter(const std::pair<int,int>& iv, int c) { return iv.second < c; }

    int build(std::vector<std::pair<int,int>>& ivs, int lo, int hi, int depth) {
        if (ivs.empty()) return -1;
        int c = (depth % 2 == 0) ? midOf(lo, hi) : midOf(lo, hi + 1);
        if (depth % 2 == 1) c = midOf(lo, hi); // ensure progress
        if (depth % 2 == 1) c = midOf(lo, hi);
        c = (depth % 2 == 0) ? midOf(lo, hi) : hi;
        // simpler: pick center from range
        c = lo + ((hi - lo) * (depth % 2 == 0 ? 1 : 2)) / 3;
        if (c < lo) c = lo;
        if (c > hi) c = hi;
        // Actually just use lo + (hi-lo)/2
        c = lo + (hi - lo) / 2;
        auto node = std::make_shared<Node>(c);
        std::vector<std::pair<int,int>> left_ivs, right_ivs;
        for (auto& iv : ivs) {
            if (overlapsCenter(iv.first, iv.second, c)) {
                node->intervals.push_back(iv);
            } else if (fitsLeft(iv.first, iv.second, c)) {
                left_ivs.push_back(iv);
            } else {
                right_ivs.push_back(iv);
            }
        }
        std::sort(node->intervals.begin(), node->intervals.end());
        node->left.push_back(build(left_ivs, lo, c - 1, depth + 1));
        node->right.push_back(build(right_ivs, c + 1, hi, depth + 1));
        root_ = node;
        return c;
    }

    // Find a leaf center for a given point
    int findLeaf(int lo, int hi, int p) const {
        return p; // treat as point location
    }

    void insertNode(std::shared_ptr<Node>& node, int lo, int hi, int iv_lo, int iv_hi, int depth) {
        if (!node) {
            int c = lo + (hi - lo) / 2;
            node = std::make_shared<Node>(c);
            node->intervals.push_back({iv_lo, iv_hi});
            return;
        }
        int c = node->center;
        if (overlapsCenter(iv_lo, iv_hi, c)) {
            auto it = std::lower_bound(node->intervals.begin(), node->intervals.end(),
                                       std::make_pair(iv_lo, iv_hi));
            node->intervals.insert(it, {iv_lo, iv_hi});
            return;
        }
        if (fitsLeft(iv_lo, iv_hi, c)) {
            if (!node->left.empty()) {
                insertNode(node->left[0], lo, c - 1, iv_lo, iv_hi, depth + 1);
            } else {
                node->left.push_back(nullptr);
                insertNode(node->left[0], lo, c - 1, iv_lo, iv_hi, depth + 1);
            }
        } else {
            if (!node->right.empty()) {
                insertNode(node->right[0], c + 1, hi, iv_lo, iv_hi, depth + 1);
            } else {
                node->right.push_back(nullptr);
                insertNode(node->right[0], c + 1, hi, iv_lo, iv_hi, depth + 1);
            }
        }
    }

    void collectOverlapping(const std::shared_ptr<Node>& node, int p,
                            std::vector<Interval>& result) const {
        if (!node) return;
        for (auto& [lo, hi] : node->intervals) {
            if (lo <= p && p <= hi) {
                result.push_back({lo, hi});
            }
        }
        if (node->left.size() > 0 && node->left[0] && p < node->center) {
            collectOverlapping(node->left[0], p, result);
        }
        if (node->right.size() > 0 && node->right[0] && p > node->center) {
            collectOverlapping(node->right[0], p, result);
        }
    }

    bool eraseInterval(std::shared_ptr<Node>& node, int lo, int hi, int depth) {
        if (!node) return false;
        int c = node->center;
        auto it = std::find(node->intervals.begin(), node->intervals.end(),
                            std::make_pair(lo, hi));
        if (it != node->intervals.end()) {
            node->intervals.erase(it);
            return true;
        }
        if (fitsLeft(lo, hi, c)) {
            if (node->left.size() > 0 && node->left[0])
                return eraseInterval(node->left[0], lo, hi, depth + 1);
        } else {
            if (node->right.size() > 0 && node->right[0])
                return eraseInterval(node->right[0], lo, hi, depth + 1);
        }
        return false;
    }

public:
    IntervalTree() : universe_lo_(0), universe_hi_(1000000) {}

    void insert(int lo, int hi) {
        if (!root_) {
            int c = lo + (hi - lo) / 2;
            root_ = std::make_shared<Node>(c);
            root_->intervals.push_back({lo, hi});
            return;
        }
        insertNode(root_, universe_lo_, universe_hi_, lo, hi, 0);
    }

    bool erase(int lo, int hi) {
        return eraseInterval(root_, lo, hi, 0);
    }

    std::vector<Interval> query(int p) const {
        std::vector<Interval> result;
        collectOverlapping(root_, p, result);
        std::sort(result.begin(), result.end());
        return result;
    }

    bool empty() const { return root_ == nullptr || root_->intervals.empty(); }
};

int main() {
    // Test 1: empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
        assert(!t.erase(1, 10));
    }

    // Test 2: single interval
    {
        IntervalTree t;
        t.insert(1, 10);
        assert(!t.empty());
        auto res = t.query(5);
        assert(res.size() == 1);
        assert(res[0].lo == 1 && res[0].hi == 10);

        res = t.query(0);
        assert(res.empty());

        res = t.query(10);
        assert(res.size() == 1);

        res = t.query(11);
        assert(res.empty());

        assert(t.erase(1, 10));
        assert(t.empty());
        assert(!t.erase(1, 10));
    }

    // Test 3: multiple overlapping intervals
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(6, 12);
        t.insert(10, 15);
        t.insert(20, 25);

        // Query at point 4: overlaps [1,5] and [3,8]
        auto res = t.query(4);
        assert(res.size() == 2);

        // Query at point 7: overlaps [3,8] and [6,12]
        res = t.query(7);
        assert(res.size() == 2);

        // Query at point 11: overlaps [6,12] and [10,15]
        res = t.query(11);
        assert(res.size() == 2);

        // Query at point 20: only [20,25]
        res = t.query(20);
        assert(res.size() == 1);

        // Query at point 16: none
        res = t.query(16);
        assert(res.empty());

        // Erase and re-query
        assert(t.erase(3, 8));
        res = t.query(4);
        assert(res.size() == 1); // only [1,5]

        res = t.query(7);
        assert(res.size() == 1); // only [6,12]

        assert(!t.erase(100, 200)); // doesn't exist
    }

    // Test 4: touching endpoints
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);

        // At point 5: overlaps [1,5] and [5,10]
        auto res = t.query(5);
        assert(res.size() == 2);

        // At point 10: overlaps [5,10] and [10,15]
        res = t.query(10);
        assert(res.size() == 2);

        // At point 0: none
        res = t.query(0);
        assert(res.empty());

        // At point 16: none
        res = t.query(16);
        assert(res.empty());
    }

    // Test 5: duplicate intervals
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(1, 5);

        auto res = t.query(3);
        assert(res.size() == 2);

        assert(t.erase(1, 5));
        res = t.query(3);
        assert(res.size() == 1);

        assert(t.erase(1, 5));
        res = t.query(3);
        assert(res.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
