#include <algorithm>
#include <cassert>
#include <vector>

struct Interval {
    int low, high;
};

struct IntervalTree {
    struct Node {
        int center;
        int lo, hi; // sorted by lo
        std::vector<std::pair<int,int>> intervals; // (low, high)
        std::vector<int> left, right; // child indices
    };

    std::vector<Node> nodes;

    int build(std::vector<std::pair<int,int>>& ivals, int lo, int hi) {
        if (lo > hi) return -1;
        int idx = nodes.size();
        nodes.push_back(Node());
        int& nd = nodes[idx];

        // find center point
        int minL = INT32_MAX, maxH = INT32_MIN;
        for (int i = lo; i <= hi; ++i) {
            minL = std::min(minL, ivals[i].first);
            maxH = std::max(maxH, ivals[i].second);
        }
        // approximate center
        int center = (minL + maxH) / 2;
        nd.center = center;
        nd.lo = lo;
        nd.hi = hi;

        std::vector<std::pair<int,int>> containing, leftIv, rightIv;
        for (int i = lo; i <= hi; ++i) {
            auto [l, h] = ivals[i];
            if (l <= center && h >= center) {
                nd.intervals.push_back({l, h});
            } else if (h < center) {
                leftIv.push_back({l, h});
            } else {
                rightIv.push_back({l, h});
            }
        }

        // sort nd.intervals by lo then hi
        std::sort(nd.intervals.begin(), nd.intervals.end());

        // partition back into left/right arrays for recursion
        std::vector<std::pair<int,int>> nextIvals;
        nextIvals.insert(nextIvals.end(), leftIv.begin(), leftIv.end());
        nextIvals.insert(nextIvals.end(), rightIv.begin(), rightIv.end());

        int splitL = (int)leftIv.size();
        nd.left.resize(1, -1);
        nd.right.resize(1, -1);

        if (splitL > 0) {
            int child = build(nextIvals, 0, splitL - 1);
            nd.left[0] = child;
        }
        if (splitL < (int)nextIvals.size()) {
            int child = build(nextIvals, splitL, (int)nextIvals.size() - 1);
            nd.right[0] = child;
        }
        return idx;
    }

    int root = -1;

    void insert(int low, int high) {
        allIntervals.push_back({low, high});
        root = -1;
        nodes.clear();
        rebuild();
    }

    void erase(int low, int high) {
        auto it = std::find(allIntervals.begin(), allIntervals.end(), std::make_pair(low, high));
        if (it != allIntervals.end()) {
            allIntervals.erase(it);
            rebuild();
        }
    }

    void rebuild() {
        root = -1;
        nodes.clear();
        if (allIntervals.empty()) return;
        // copy so build can modify
        auto copy = allIntervals;
        std::sort(copy.begin(), copy.end());
        root = build(copy, 0, (int)copy.size() - 1);
    }

    std::vector<std::pair<int,int>> query(int point) const {
        std::vector<std::pair<int,int>> result;
        if (root == -1) return result;
        queryNode(root, point, result);
        std::sort(result.begin(), result.end());
        result.erase(std::unique(result.begin(), result.end()), result.end());
        return result;
    }

private:
    std::vector<std::pair<int,int>> allIntervals;

    void queryNode(int nodeIdx, int point, std::vector<std::pair<int,int>>& result) const {
        const auto& nd = nodes[nodeIdx];
        // check intervals at this node
        for (auto& [l, h] : nd.intervals) {
            if (l <= point && h >= point) {
                result.push_back({l, h});
            }
        }
        // traverse children
        if (point < nd.center) {
            if (nd.left[0] != -1) queryNode(nd.left[0], point, result);
        } else {
            if (nd.right[0] != -1) queryNode(nd.right[0], point, result);
        }
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        auto res = t.query(5);
        assert(res.empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 15);
        t.insert(12, 20);

        auto res = t.query(4);
        assert(res.size() == 2);
        assert((res[0] == std::make_pair(1,5) || res[1] == std::make_pair(1,5)));

        res = t.query(12);
        assert(res.size() == 2);
    }

    // Touching endpoints (closed intervals)
    {
        IntervalTree t;
        t.insert(1, 3);
        t.insert(3, 6);

        auto res = t.query(3);
        assert(res.size() == 2);
    }

    // No overlap
    {
        IntervalTree t;
        t.insert(1, 3);
        t.insert(5, 8);

        auto res = t.query(4);
        assert(res.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 15);

        t.erase(3, 8);
        auto res = t.query(4);
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(1, 5));

        t.erase(1, 5);
        res = t.query(4);
        assert(res.empty());
    }

    // Single point interval
    {
        IntervalTree t;
        t.insert(7, 7);
        auto res = t.query(7);
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(7, 7));

        res = t.query(6);
        assert(res.empty());
    }

    return 0;
}
