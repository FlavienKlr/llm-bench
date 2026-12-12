#include <vector>
#include <algorithm>
#include <cassert>
#include <iostream>

struct Interval {
    int low, high;
    Interval(int l, int h) : low(l), high(h) {}
    bool contains(int pt) const { return low <= pt && pt <= high; }
    bool overlaps(int l, int h) const { return low <= h && l <= high; }
};

class IntervalTree {
    std::vector<Interval> intervals;
    struct Node {
        int point;
        int idx; // index into intervals
        int left, right;
        Node(int p, int i) : point(p), idx(i), left(-1), right(-1) {}
    };
    std::vector<Node> nodes;
    int root;

    int insertRec(int node, int lo, int hi, const Interval& iv) {
        if (node == -1) {
            int mid = (lo + hi) / 2;
            nodes.push_back(Node(mid, (int)intervals.size() - 1));
            return (int)nodes.size() - 1;
        }
        if (iv.contains(nodes[node].point)) {
            // store at this node, recurse for further
            // We'll handle by adding duplicate entries if needed
        }
        int mid = nodes[node].point;
        if (iv.low <= mid) {
            nodes[node].left = insertRec(nodes[node].left, lo, mid, iv);
        } else {
            nodes[node].right = insertRec(nodes[node].right, mid + 1, hi, iv);
        }
        return node;
    }

    // Build a balanced BST from sorted intervals
    int build(int lo, int hi, int rangeLo, int rangeHi) {
        if (lo > hi) return -1;
        int mid = (rangeLo + rangeHi) / 2;
        int nodeIdx = (int)nodes.size();
        nodes.push_back(Node(mid, -1));
        // We store intervals differently - let me use a different approach
        return nodeIdx;
    }

public:
    // Simpler approach: store intervals in a vector, build tree over coordinate space
    std::vector<Interval> data;
    struct TreeNode {
        int center;
        std::vector<int> intervals; // intervals containing center
        int left, right;
        TreeNode(int c) : center(c), left(-1), right(-1) {}
    };
    std::vector<TreeNode> tree;
    int rootIdx;

    IntervalTree() : rootIdx(-1) {}

    void buildTree() {
        tree.clear();
        if (data.empty()) { rootIdx = -1; return; }
        rootIdx = buildHelper(0, (int)data.size() - 1);
    }

    int buildHelper(int lo, int hi) {
        if (lo > hi) return -1;
        // Find interval with median low endpoint
        // Collect all intervals, pick the one whose center is the median
        std::vector<int> ids(hi - lo + 1);
        for (int i = lo; i <= hi; i++) ids[i - lo] = i;

        // Pick the interval whose midpoint is the median
        std::sort(ids.begin(), ids.end(), [&](int a, int b) {
            int ma = (data[a].low + data[a].high) / 2;
            int mb = (data[b].low + data[b].high) / 2;
            return ma < mb;
        });

        int pivotId = ids[ids.size() / 2];
        int center = (data[pivotId].low + data[pivotId].high) / 2;

        int nodeIdx = (int)tree.size();
        tree.push_back(TreeNode(center));

        // Collect intervals containing center
        for (int i = lo; i <= hi; i++) {
            if (data[i].contains(center)) {
                tree[nodeIdx].intervals.push_back(i);
            }
        }

        // Partition remaining into left and right
        std::vector<int> leftIds, rightIds;
        for (int i = lo; i <= hi; i++) {
            if (data[i].contains(center)) continue;
            if (i == pivotId) continue;
            if (data[i].high < center) leftIds.push_back(i);
            else rightIds.push_back(i);
        }

        std::sort(leftIds.begin(), leftIds.end(), [&](int a, int b) {
            return (data[a].low + data[a].high) < (data[b].low + data[b].high);
        });
        std::sort(rightIds.begin(), rightIds.end(), [&](int a, int b) {
            return (data[a].low + data[a].high) < (data[b].low + data[b].high);
        });

        // Build left
        if (!leftIds.empty()) {
            tree[nodeIdx].left = buildSubtree(leftIds);
        }
        if (!rightIds.empty()) {
            tree[nodeIdx].right = buildSubtree(rightIds);
        }
        return nodeIdx;
    }

    int buildSubtree(std::vector<int>& ids) {
        if (ids.empty()) return -1;
        int pivotId = ids[ids.size() / 2];
        int center = (data[pivotId].low + data[pivotId].high) / 2;

        int nodeIdx = (int)tree.size();
        tree.push_back(TreeNode(center));

        std::vector<int> leftIds, rightIds;
        for (int id : ids) {
            if (id == pivotId) continue;
            if (data[id].contains(center)) {
                tree[nodeIdx].intervals.push_back(id);
            } else if (data[id].high < center) {
                leftIds.push_back(id);
            } else {
                rightIds.push_back(id);
            }
        }

        tree[nodeIdx].left = buildSubtree(leftIds);
        tree[nodeIdx].right = buildSubtree(rightIds);
        return nodeIdx;
    }

    void insert(int low, int high) {
        data.push_back(Interval(low, high));
        buildTree();
    }

    bool erase(int low, int high) {
        for (int i = 0; i < (int)data.size(); i++) {
            if (data[i].low == low && data[i].high == high) {
                data.erase(data.begin() + i);
                buildTree();
                return true;
            }
        }
        return false;
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        queryRec(rootIdx, point, result);
        std::sort(result.begin(), result.end(), [](const Interval& a, const Interval& b) {
            return a.low < b.low;
        });
        return result;
    }

private:
    void queryRec(int node, int point, std::vector<Interval>& result) const {
        if (node == -1) return;
        if (point < tree[node].center) {
            for (int idx : tree[node].intervals) {
                if (data[idx].contains(point)) {
                    result.push_back(data[idx]);
                }
            }
            queryRec(tree[node].left, point, result);
        } else {
            for (int idx : tree[node].intervals) {
                if (data[idx].contains(point)) {
                    result.push_back(data[idx]);
                }
            }
            queryRec(tree[node].right, point, result);
        }
    }
};

int main() {
    // Test empty tree
    {
        IntervalTree t;
        auto res = t.query(5);
        assert(res.empty());
    }

    // Test basic insert and query
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(3, 7);
        t.insert(12, 20);
        t.insert(15, 18);

        auto res = t.query(5);
        assert(res.size() == 2);

        res = t.query(15);
        assert(res.size() == 2);

        res = t.query(1);
        assert(res.size() == 1);

        res = t.query(20);
        assert(res.size() == 1);

        res = t.query(0);
        assert(res.empty());

        res = t.query(25);
        assert(res.empty());
    }

    // Test touching endpoints
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);

        auto res = t.query(5);
        assert(res.size() == 2);

        res = t.query(1);
        assert(res.size() == 1);

        res = t.query(10);
        assert(res.size() == 1);
    }

    // Test erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(3, 7);
        t.insert(12, 20);

        auto res = t.query(5);
        assert(res.size() == 2);

        bool ok = t.erase(3, 7);
        assert(ok);

        res = t.query(5);
        assert(res.size() == 1);
        assert(res[0].low == 1 && res[0].high == 10);

        ok = t.erase(1, 10);
        assert(ok);
        res = t.query(5);
        assert(res.empty());

        ok = t.erase(100, 200); // non-existent
        assert(!ok);
    }

    // Test erase all then query
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 7);
        t.erase(1, 5);
        t.erase(3, 7);
        auto res = t.query(4);
        assert(res.empty());
    }

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
