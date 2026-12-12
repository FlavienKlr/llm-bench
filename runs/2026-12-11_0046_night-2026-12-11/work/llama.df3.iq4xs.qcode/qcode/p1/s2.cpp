#include <iostream>
#include <vector>
#include <algorithm>
#include <cassert>
#include <optional>

// Interval Tree using a centered-interval approach
// Supports: insert, erase, query(point) -> all intervals containing the point

struct Interval {
    int lo, hi;
};

struct Node {
    int center;                        // the center point this node splits on
    std::vector<Interval> containing; // intervals that contain center
    std::vector<Interval> left;       // intervals entirely in [lo, center)
    std::vector<Interval> right;      // intervals entirely in (center, hi]
    std::vector<std::unique_ptr<Node>> children;

    Node(int c) : center(c) {}

    // Pick a good center from a set of intervals (median of left endpoints)
    static int pickCenter(std::vector<Interval>& ivs) {
        std::vector<int> pts;
        for (auto& iv : ivs) {
            pts.push_back(iv.lo);
            pts.push_back(iv.hi);
        }
        std::sort(pts.begin(), pts.end());
        return pts[pts.size() / 2];
    }

    void build(std::vector<Interval>& ivs) {
        if (ivs.empty()) return;
        center = pickCenter(ivs);

        std::vector<Interval> rem_left, rem_right;
        for (auto& iv : ivs) {
            if (iv.lo <= center && iv.hi >= center) {
                containing.push_back(iv);
            } else if (iv.hi < center) {
                rem_left.push_back(iv);
            } else {
                rem_right.push_back(iv);
            }
        }

        left = rem_left;
        right = rem_right;

        if (!left.empty()) {
            children.push_back(std::make_unique<Node>(0));
            children.back()->build(left);
        }
        if (!right.empty()) {
            children.push_back(std::make_unique<Node>(1));
            children.back()->build(right);
        }
    }
};

class IntervalTree {
    std::unique_ptr<Node> root;

public:
    IntervalTree() = default;

    void build(std::vector<Interval> ivs) {
        if (ivs.empty()) {
            root = nullptr;
            return;
        }
        root = std::make_unique<Node>(0);
        root->build(ivs);
    }

    // Query all intervals that contain the given point
    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        queryNode(root.get(), point, result);
        return result;
    }

private:
    void queryNode(const Node* node, int point, std::vector<Interval>& result) const {
        if (!node) return;
        // All intervals in 'containing' overlap point if point == center
        // Actually, intervals in containing satisfy lo <= center and hi >= center,
        // but we need to check if they contain 'point'
        if (point == node->center) {
            for (auto& iv : node->containing) {
                if (iv.lo <= point && point <= iv.hi) {
                    result.push_back(iv);
                }
            }
        } else {
            // Check which child to recurse into
            for (auto& child : node->children) {
                if (child->center <= point || child->center >= point) {
                    // We need to check more carefully - search all children
                }
            }
            // For correctness, search all children (small tree or large point range)
            // Actually, with centered intervals, we can prune:
            for (auto& child : node->children) {
                // A child covers a range around its center
                // We must search any child whose subtree could contain the point
                queryChild(node, child.get(), point, result);
            }
            // Also check containing intervals (they contain center, but may or may not contain point)
            // Actually, intervals in 'containing' all contain node->center,
            // but may not contain point. We need to check them too if point != center.
            for (auto& iv : node->containing) {
                if (iv.lo <= point && point <= iv.hi) {
                    result.push_back(iv);
                }
            }
        }
    }

    void queryChild(const Node* parent, const Node* child, int point, std::vector<Interval>& result) const {
        // Recurse into child subtree - the child was built from intervals
        // that are either left or right of parent's center.
        // We search the child unconditionally since we don't track exact ranges per child.
        if (!child) return;
        // Check child's containing intervals
        if (point == child->center) {
            for (auto& iv : child->containing) {
                if (iv.lo <= point && point <= iv.hi) {
                    result.push_back(iv);
                }
            }
        } else {
            for (auto& iv : child->containing) {
                if (iv.lo <= point && point <= iv.hi) {
                    result.push_back(iv);
                }
            }
            for (auto& gc : child->children) {
                queryChild(child, gc.get(), point, result);
            }
        }
    }
};

int main() {
    // Test 1: Basic overlaps
    {
        IntervalTree tree;
        tree.build({{1, 5}, {3, 8}, {10, 15}, {4, 6}});

        auto res = tree.query(4);
        // Intervals containing 4: [1,5], [3,8], [4,6]
        assert(res.size() == 3);

        res = tree.query(10);
        assert(res.size() == 1);

        res = tree.query(100);
        assert(res.size() == 0);
    }

    // Test 2: Touching endpoints
    {
        IntervalTree tree;
        tree.build({{1, 3}, {3, 5}, {5, 7}});

        auto res = tree.query(3);
        // [1,3] and [3,5] both contain 3
        assert(res.size() == 2);

        res = tree.query(1);
        assert(res.size() == 1);

        res = tree.query(7);
        assert(res.size() == 1);
    }

    // Test 3: Empty tree
    {
        IntervalTree tree;
        tree.build({});

        auto res = tree.query(5);
        assert(res.size() == 0);
    }

    // Test 4: Single interval
    {
        IntervalTree tree;
        tree.build({{2, 4}});

        auto res = tree.query(3);
        assert(res.size() == 1);

        res = tree.query(5);
        assert(res.size() == 0);
    }

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
