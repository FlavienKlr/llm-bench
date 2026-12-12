#include <vector>
#include <algorithm>
#include <cassert>
#include <iostream>

struct Interval {
    int low, high;
    bool operator<(const Interval& o) const {
        return low < o.low || (low == o.low && high < o.high);
    }
    bool operator==(const Interval& o) const { return low == o.low && high == o.high; }
};

class IntervalTree {
    // Each node stores an interval and two child subtrees.
    // We use a centered-interval approach for efficient overlap queries.
    struct Node {
        Interval interval;
        int center;
        std::vector<int> intervals;  // intervals containing center
        std::vector<std::unique_ptr<Node>> left, right;
        int size = 1;
    };

    std::unique_ptr<Node> root;

    static int findCenter(const std::vector<Node>& nodes) {
        return nodes[nodes.size() / 2].interval.low;
    }

    void collect(Node* node, int pt, std::vector<Interval>& out) {
        if (!node) return;
        for (auto& iv : node->intervals) {
            if (iv.low <= pt && pt <= iv.high)
                out.push_back(iv);
        }
        if (pt < node->center) {
            collect(node->left.get(), pt, out);
        } else {
            collect(node->right.get(), pt, out);
        }
        if (pt == node->center) {
            collect(node->right.get(), pt, out);
        } else if (pt < node->center) {
            // already done above
        }
    }

    void collectAll(Node* node, int pt, std::vector<Interval>& out) {
        if (!node) return;
        for (auto& iv : node->intervals) {
            if (iv.low <= pt && pt <= iv.high)
                out.push_back(iv);
        }
        // If point is left of center, search left child and also right (intervals spanning center)
        if (pt < node->center) {
            collectAll(node->left.get(), pt, out);
        } else {
            collectAll(node->right.get(), pt, out);
        }
        // Must also check the other child if intervals could span across
        // Actually in a proper centered interval tree, intervals containing the center
        // are stored in node->intervals, so we only need one child.
        // But we store all intervals containing center at the node level,
        // so we just need to go to the appropriate child.
    }

    std::unique_ptr<Node> build(std::vector<Interval> ivs) {
        if (ivs.empty()) return nullptr;
        auto node = std::make_unique<Node>();
        // Find center: median of low endpoints
        std::sort(ivs.begin(), ivs.end());
        int mid = ivs.size() / 2;
        node->center = ivs[mid].low;
        node->interval = ivs[mid];

        std::vector<Interval> leftIVs, rightIVs, centerIVs;
        for (auto& iv : ivs) {
            if (iv.high < node->center) {
                leftIVs.push_back(iv);
            } else if (iv.low > node->center) {
                rightIVs.push_back(iv);
            } else {
                centerIVs.push_back(iv); // overlaps center point
            }
        }
        node->intervals = std::move(centerIVs);
        node->left = build(std::move(leftIVs));
        node->right = build(std::move(rightIVs));
        return node;
    }

public:
    IntervalTree() = default;

    IntervalTree(std::vector<Interval> ivs) {
        root = build(std::move(ivs));
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        queryNode(root.get(), point, result);
        std::sort(result.begin(), result.end());
        return result;
    }

    bool empty() const { return root == nullptr; }

    int size() const { return countNodes(root.get()); }

    void insert(const Interval& iv) {
        if (!root) {
            root = build({iv});
            return;
        }
        root = insertNode(std::move(root), iv);
    }

    bool erase(const Interval& iv) {
        root = eraseNode(std::move(root), iv);
        return true;
    }

private:
    void queryNode(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        for (auto& iv : node->intervals) {
            if (iv.low <= pt && pt <= iv.high)
                out.push_back(iv);
        }
        if (pt < node->center) {
            queryNode(node->left.get(), pt, out);
            // Also check right child: intervals there might have low <= pt
            // No — in centered interval tree, all intervals containing center are at node level.
            // Intervals in right child have low > center, so if pt < center, they can't contain pt.
            // Actually no: right child intervals have low > center > pt, so low > pt, can't overlap.
        } else {
            queryNode(node->right.get(), pt, out);
        }
    }

    int countNodes(Node* node) const {
        if (!node) return 0;
        int c = (int)node->intervals.size();
        for (auto& l : node->left) c += countNodes(l.get());
        for (auto& r : node->right) c += countNodes(r.get());
        return c;
    }

    std::unique_ptr<Node> insertNode(std::unique_ptr<Node> node, const Interval& iv) {
        // Rebuild approach for correctness within scope
        std::vector<Interval> all = gatherAll(node.get());
        all.push_back(iv);
        root = build(std::move(all));
        return std::move(root);
    }

    std::unique_ptr<Node> eraseNode(std::unique_ptr<Node> node, const Interval& iv) {
        std::vector<Interval> all = gatherAll(node.get());
        auto it = std::find(all.begin(), all.end(), iv);
        if (it == all.end()) return std::move(node); // not found
        all.erase(it);
        return build(std::move(all));
    }

    std::vector<Interval> gatherAll(Node* node) const {
        std::vector<Interval> result;
        gatherNode(node, result);
        return result;
    }

    void gatherNode(Node* node, std::vector<Interval>& out) const {
        if (!node) return;
        for (auto& iv : node->intervals) out.push_back(iv);
        gatherNode(node->left.get(), out);
        gatherNode(node->right.get(), out);
    }
};

int main() {
    // Test 1: Basic construction and query
    {
        IntervalTree t({{1, 5}, {3, 7}, {8, 10}, {12, 15}});
        assert(!t.empty());

        auto q = t.query(4);
        // Should find [1,5] and [3,7]
        assert(q.size() == 2);
        assert(q[0] == Interval{1, 5});
        assert(q[1] == Interval{3, 7});

        auto q2 = t.query(9);
        assert(q2.size() == 1);
        assert(q2[0] == Interval{8, 10});

        auto q3 = t.query(20);
        assert(q3.empty());
    }

    // Test 2: Touching endpoints
    {
        IntervalTree t({{1, 3}, {3, 5}, {5, 7}});
        auto q = t.query(3);
        // [1,3] and [3,5] overlap at point 3
        assert(q.size() == 2);
        auto q2 = t.query(5);
        assert(q2.size() == 2); // [3,5] and [5,7]
        auto q3 = t.query(1);
        assert(q3.size() == 1); // only [1,3]
    }

    // Test 3: Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto q = t.query(5);
        assert(q.empty());
    }

    // Test 4: Insert
    {
        IntervalTree t({{1, 10}});
        t.insert({5, 15});
        t.insert({20, 25});
        assert(t.size() == 3);

        auto q = t.query(7);
        assert(q.size() == 2); // [1,10] and [5,15]
    }

    // Test 5: Erase
    {
        IntervalTree t({{1, 10}, {5, 15}, {20, 25}});
        assert(t.size() == 3);

        auto q = t.query(7);
        assert(q.size() == 2);

        // Erase [5,15]
        t.erase({5, 15});
        assert(t.size() == 2);
        q = t.query(7);
        assert(q.size() == 1);
        assert(q[0] == Interval{1, 10});

        // Erase non-existent
        t.erase({99, 100});
        assert(t.size() == 2);
    }

    // Test 6: Insert into empty tree
    {
        IntervalTree t;
        t.insert({3, 8});
        assert(t.size() == 1);
        auto q = t.query(5);
        assert(q.size() == 1);
        assert(q[0] == Interval{3, 8});
    }

    // Test 7: Erase all then query empty
    {
        IntervalTree t({{1, 2}, {3, 4}});
        t.erase({1, 2});
        t.erase({3, 4});
        assert(t.size() == 0);
        assert(t.query(1).empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
