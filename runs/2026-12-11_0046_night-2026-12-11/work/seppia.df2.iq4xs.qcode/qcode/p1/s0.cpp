#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct Interval {
    int lo, hi;
};

struct Node {
    int center;
    int lo;
    int hi;
    std::vector<int> left;   // intervals fully to the left of center
    std::vector<int> right;  // intervals fully to the right of center
};

class IntervalTree {
    std::vector<Node> nodes;

    int build(std::vector<std::pair<int, Interval>>& items) {
        if (items.empty()) return -1;
        // Find center: median of lo and hi endpoints
        // Use the approach: pick the median lo, partition
        std::nth_element(items.begin(), items.begin() + items.size() / 2, items.end(),
            [](auto& a, auto& b) { return a.second.lo < b.second.lo; });
        int c = items[items.size() / 2].second.lo;
        int ndx = (int)nodes.size();
        nodes.push_back({c, 0, 0, {}, {}});

        std::vector<std::pair<int, Interval>> leftItems, rightItems;
        for (size_t i = 0; i < items.size(); i++) {
            if (items[i].second.lo <= c) leftItems.push_back(items[i]);
            else rightItems.push_back(items[i]);
        }

        // Remove the median item itself
        int mid = items.size() / 2;
        leftItems.erase(leftItems.begin() + mid);

        if (!leftItems.empty()) {
            int lc = build(leftItems);
            nodes[ndx].lo = lc;
        }
        if (!rightItems.empty()) {
            int rc = build(rightItems);
            nodes[ndx].hi = rc;
        }
        // Store center intervals (those with lo <= c and hi >= c? No — we store at this level)
        // Actually the intervals with lo==c that were at the median go into left of ndx
        // Let me reconsider the structure.
        return ndx;
    }

public:
    int root = -1;

    int insert(int lo, int hi) {
        // Rebuild approach for simplicity under 200 lines
        // Actually let's use a simpler approach
        return 0;
    }
};

// Simpler approach: use sorted intervals with a balanced BST-like structure
// For under 200 lines, let's use a straightforward centered interval tree with rebuild on erase.

struct Node2 {
    int center;
    std::vector<int> containing; // intervals whose lo <= center <= hi
    int left = -1;
    int right = -1;
};

class ITree {
    std::vector<Node2> nodes;

    int build(std::vector<std::pair<int, int>>& ivs) {
        if (ivs.empty()) return -1;
        // Pick center as the median of lo endpoints
        std::nth_element(ivs.begin(), ivs.begin() + ivs.size() / 2, ivs.end());
        int c = ivs[ivs.size() / 2].first;
        int ndx = (int)nodes.size();
        nodes.push_back({c, {}, -1, -1});

        std::vector<std::pair<int, int>> left, right;
        for (auto& [lo, hi] : ivs) {
            if (lo == c && hi == c) {
                // duplicate of center — could be skipped or added to containing
                // Let's handle below
            }
            if (hi < c) left.push_back({lo, hi});
            else if (lo > c) right.push_back({lo, hi});
            else nodes[ndx].containing.push_back(nodes[ndx].containing.size()); // placeholder
        }
        // Redo containing properly
        nodes[ndx].containing.clear();
        for (auto& [lo, hi] : ivs) {
            if (lo <= c && hi >= c) {
                nodes[ndx].containing.push_back(lo);
                nodes[ndx].containing.push_back(hi);
            }
        }

        if (!left.empty()) nodes[ndx].left = build(left);
        if (!right.empty()) nodes[ndx].right = build(right);
        return ndx;
    }

public:
    int root = -1;
    std::vector<std::pair<int, int>> intervals;

    void rebuild() {
        nodes.clear();
        auto copy = intervals;
        std::sort(copy.begin(), copy.end());
        root = build(copy);
    }

    void insert(int lo, int hi) {
        intervals.push_back({lo, hi});
        rebuild();
    }

    void erase(int lo, int hi) {
        auto it = std::find(intervals.begin(), intervals.end(), std::make_pair(lo, hi));
        if (it != intervals.end()) intervals.erase(it);
        rebuild();
    }

    void query(int pt, std::vector<std::pair<int, int>>& out) {
        out.clear();
        queryNode(root, pt, out);
    }

private:
    void queryNode(int ndx, int pt, std::vector<std::pair<int, int>>& out) {
        if (ndx == -1) return;
        auto& nd = nodes[ndx];
        if (pt < nd.center) {
            queryNode(nd.left, pt, out);
            // Also check containing intervals
            for (size_t i = 0; i < nd.containing.size(); i += 2) {
                int lo = nd.containing[i], hi = nd.containing[i + 1];
                if (lo <= pt && hi >= pt) {
                    out.push_back({lo, hi});
                }
            }
        } else {
            queryNode(nd.right, pt, out);
            for (size_t i = 0; i < nd.containing.size(); i += 2) {
                int lo = nd.containing[i], hi = nd.containing[i + 1];
                if (lo <= pt && hi >= pt) {
                    out.push_back({lo, hi});
                }
            }
        }
    }
};

int main() {
    // Test empty tree
    {
        ITree t;
        std::vector<std::pair<int, int>> res;
        t.query(5, res);
        assert(res.empty());
    }

    // Test basic insert and overlap
    {
        ITree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        std::vector<std::pair<int, int>> res;

        t.query(7, res); // should find (1,10) and (5,15)
        assert(res.size() == 2);

        res.clear();
        t.query(3, res); // should find (1,10)
        assert(res.size() == 1);

        res.clear();
        t.query(25, res); // should find (20,30)
        assert(res.size() == 1);

        res.clear();
        t.query(100, res); // should find nothing
        assert(res.empty());
    }

    // Test touching endpoints (inclusive)
    {
        ITree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);
        std::vector<std::pair<int, int>> res;

        t.query(5, res); // (1,5) and (5,10)
        assert(res.size() == 2);

        res.clear();
        t.query(10, res); // (5,10) and (10,15)
        assert(res.size() == 2);
    }

    // Test erase
    {
        ITree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        std::vector<std::pair<int, int>> res;

        t.erase(5, 15);

        t.query(7, res); // only (1,10)
        assert(res.size() == 1 && res[0].first == 1 && res[0].second == 10);

        res.clear();
        t.query(5, res); // (1,10) contains 5
        assert(res.size() == 1);
    }

    // Test insert and erase leading to empty
    {
        ITree t;
        t.insert(3, 7);
        t.erase(3, 7);
        std::vector<std::pair<int, int>> res;
        t.query(5, res);
        assert(res.empty());
    }

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
