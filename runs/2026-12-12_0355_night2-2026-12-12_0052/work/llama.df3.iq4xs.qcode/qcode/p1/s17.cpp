#include <algorithm>
#include <cassert>
#include <vector>

struct Interval {
    int lo, hi;
    int mx; // max hi in this subtree
    std::vector<Interval> children;
    int index; // used to locate interval in tree for erase
};

struct IntervalTree {
    using Ptr = Interval*;

    struct Node {
        int center;
        std::vector<std::pair<Interval, Node*>> items; // intervals containing center
        Ptr left, right;
        Node(int c) : center(c), left(nullptr), right(nullptr) {}
    };

    Node* root = nullptr;
    int totalSize = 0;

    static int findCenter(Node* n) {
        if (!n) return 0;
        // Compute median of all lo/hi values in subtree
        std::vector<int> vals;
        getCenters(n, vals);
        return vals[vals.size() / 2];
    }

    static void getCenters(Node* n, std::vector<int>& vals) {
        if (!n) return;
        vals.push_back(n->center);
        for (auto& [iv, ch] : n->items) {
            vals.push_back(iv.lo);
            vals.push_back(iv.hi);
        }
        getCenters(n->left, vals);
        getCenters(n->right, vals);
    }

    static void collectAll(Node* n, std::vector<Interval>& out) {
        if (!n) return;
        for (auto& [iv, ch] : n->items) out.push_back(iv);
        collectAll(n->left, out);
        collectAll(n->right, out);
    }

    void insert(int lo, int hi) {
        assert(lo <= hi);
        std::vector<Interval> all;
        collectAll(root, all);
        all.push_back({lo, hi, 0, 0, totalSize});
        totalSize++;
        root = build(all);
    }

    static Interval* build(std::vector<Interval>& ints) {
        if (ints.empty()) return nullptr;
        // Sort by lo
        std::sort(ints.begin(), ints.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        // Compute center as median of all endpoints
        std::vector<int> pts;
        for (auto& iv : ints) { pts.push_back(iv.lo); pts.push_back(iv.hi); }
        std::sort(pts.begin(), pts.end());
        int center = pts[pts.size() / 2];

        Node* node = new Node(center);
        std::vector<Interval> leftInts, rightInts;

        for (auto& iv : ints) {
            if (iv.lo <= center && iv.hi >= center) {
                node->items.push_back({iv, nullptr});
            } else if (iv.hi < center) {
                leftInts.push_back(iv);
            } else {
                rightInts.push_back(iv);
            }
        }

        node->left = build(leftInts);
        node->right = build(rightInts);
        return node;
    }

    void erase(int lo, int hi) {
        std::vector<Interval> all;
        collectAll(root, all);
        bool found = false;
        std::vector<Interval> updated;
        for (auto& iv : all) {
            if (iv.lo == lo && iv.hi == hi && !found) {
                found = true; // erase first match
            } else {
                updated.push_back(iv);
            }
        }
        if (!found) return;
        totalSize--;
        freeTree(root);
        root = build(updated);
    }

    static void freeTree(Node* n) {
        if (!n) return;
        freeTree(n->left);
        freeTree(n->right);
        delete n;
    }

    // Query: return all intervals overlapping point p (lo <= p <= hi)
    std::vector<Interval> query(int p) {
        std::vector<Interval> result;
        queryNode(root, p, result);
        std::sort(result.begin(), result.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        return result;
    }

    static void queryNode(Node* n, int p, std::vector<Interval>& out) {
        if (!n) return;
        if (p < n->center) {
            // Intervals containing center have lo <= center <= hi, so if p < center
            // they overlap if hi >= p, which is always true since hi >= center > p.
            // Actually: lo <= center <= hi and p < center => lo <= center, but hi >= center > p
            // so lo <= p? Not necessarily. Need to check lo <= p too.
            // We need lo <= p for overlap. Items at this node have lo <= center.
            // But lo could be > p. So we must still check items.
            // Optimal: items at node have lo <= center, hi >= center.
            // If hi >= p: since hi >= center > p, yes. So overlap iff lo <= p.
            // Recurse left.
            for (auto& [iv, ch] : n->items) {
                if (iv.lo <= p) out.push_back(iv);
            }
            queryNode(n->left, p, out);
        } else { // p >= center
            // Items at node: lo <= center <= hi. p >= center.
            // Overlap iff hi >= p (since lo <= center <= p).
            for (auto& [iv, ch] : n->items) {
                if (iv.hi >= p) out.push_back(iv);
            }
            queryNode(n->right, p, out);
        }
    }

    int size() const { return totalSize; }
    bool empty() const { return totalSize == 0; }
};

int main() {
    // Empty tree tests
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
        assert(t.size() == 0);
    }

    // Basic overlap tests
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);

        auto r = t.query(7);
        assert(r.size() == 2);
        // Should contain [1,10] and [5,15]

        r = t.query(25);
        assert(r.size() == 1);
        assert(r[0].lo == 20 && r[0].hi == 30);

        r = t.query(0);
        assert(r.empty());

        r = t.query(10); // point on endpoint
        assert(r.size() == 2); // [1,10] and [5,15] both contain 10

        r = t.query(15); // touching endpoint
        assert(r.size() == 1); // only [5,15]
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);

        auto r = t.query(5);
        assert(r.size() == 2); // [1,5] and [5,10]

        r = t.query(1);
        assert(r.size() == 1); // [1,5]

        r = t.query(15);
        assert(r.size() == 1); // [10,15]
    }

    // Erase tests
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        assert(t.size() == 3);

        t.erase(5, 15);
        assert(t.size() == 2);

        auto r = t.query(7);
        assert(r.size() == 1); // only [1,10]

        r = t.query(25);
        assert(r.size() == 1); // [20,30]

        // Erase non-existent
        t.erase(100, 200);
        assert(t.size() == 2);

        // Erase all
        t.erase(1, 10);
        t.erase(20, 30);
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Many intervals
    {
        IntervalTree t;
        for (int i = 0; i < 50; i++) {
            t.insert(i * 2, i * 2 + 5);
        }
        assert(t.size() == 50);

        // Point 4 overlaps [0,5] and [2,7]
        auto r = t.query(4);
        assert(r.size() == 3); // [0,5],[2,7],[4,9] -> wait
        // intervals: [0,5],[2,7],[4,9],[6,11],...
        // 4 in [0,5]: yes (0<=4<=5)
        // 4 in [2,7]: yes (2<=4<=7)
        // 4 in [4,9]: yes (4<=4<=9)
        // 4 in [6,11]: no (6>4)
        assert(r.size() == 3);

        // Point 0
        r = t.query(0);
        assert(r.size() == 1); // [0,5]
    }

    return 0;
}
