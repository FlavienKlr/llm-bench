#include <cassert>
#include <vector>
#include <algorithm>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

class IntervalTree {
    std::vector<Interval> data;

    // For sorted data, find intervals containing point p using a
    // segment-tree-like scan is overkill; instead we store the data
    // sorted by lo and augment each interval with the max hi in its subtree.
    //
    // Simpler approach: store sorted by lo, and do a sweep with max-hi
    // tracking. For a clean implementation we use a centred interval tree.

    struct Node {
        int lo, hi;       // interval stored here
        int center;       // center of the node's range
        int maxHi;        // max hi in subtree
        int left = -1, right = -1;
    };

    std::vector<Node> nodes;
    int root;

    int maxHi(int idx) { return idx == -1 ? -1 : nodes[idx].maxHi; }

    void pull(int idx) {
        nodes[idx].maxHi = nodes[idx].hi;
        if (nodes[idx].left != -1)
            nodes[idx].maxHi = std::max(nodes[idx].maxHi, maxHi(nodes[idx].left));
        if (nodes[idx].right != -1)
            nodes[idx].maxHi = std::max(nodes[idx].maxHi, maxHi(nodes[idx].right));
    }

    int build(std::vector<int>& ids, int l, int r) {
        int nd = (int)nodes.size();
        nodes.push_back({});
        if (l > r) return -1;
        // choose center
        int lo = nodes[ids[l]].lo, hi = nodes[ids[l]].hi;
        for (int i = l; i <= r; i++) {
            lo = std::min(lo, nodes[ids[i]].lo);
            hi = std::max(hi, nodes[ids[i]].hi);
        }
        nodes[nd].center = (lo + hi) / 2;
        // pick the interval whose center is closest to nodes[nd].center
        int best = l;
        for (int i = l + 1; i <= r; i++) {
            int c = (nodes[ids[i]].lo + nodes[ids[i]].hi) / 2;
            int bc = (nodes[ids[best]].lo + nodes[ids[best]].hi) / 2;
            if (std::abs(c - nodes[nd].center) < std::abs(bc - nodes[nd].center))
                best = i;
        }
        std::swap(ids[l], ids[best]);
        nodes[nd].lo = nodes[ids[l]].lo;
        nodes[nd].hi = nodes[ids[l]].hi;

        // partition remaining
        int lp = l + 1, rp = r + 1;
        // intervals that contain center go left, rest go right
        // We'll do two passes: left-side ids and right-side ids
        std::vector<int> leftIds, rightIds;
        for (int i = l + 1; i <= r; i++) {
            int id = ids[i];
            if (nodes[id].lo <= nodes[nd].center && nodes[id].hi >= nodes[nd].center)
                leftIds.push_back(id);
            else
                rightIds.push_back(id);
        }
        // store leftIds first then rightIds in ids
        {
            int pos = l + 1;
            for (int id : leftIds) ids[pos++] = id;
            for (int id : rightIds) ids[pos++] = id;
        }
        int split = l + 1 + (int)leftIds.size();
        nodes[nd].left = build(ids, l + 1, split - 1);
        nodes[nd].right = build(ids, split, r);
        pull(nd);
        return nd;
    }

    void queryNode(int nd, int pt, std::vector<Interval>& res) {
        if (nd == -1) return;
        if (maxHi(nd) < pt) return;
        if (nodes[nd].lo <= pt && nodes[nd].hi >= pt)
            res.push_back({nodes[nd].lo, nodes[nd].hi});
        // if left subtree exists and pt < center, search left
        // if pt >= center, search right
        // but left subtrees may also contain overlaps, so check both
        // Actually in a centered interval tree: left stores intervals whose lo <= center and hi >= center
        // right stores intervals whose lo > center
        // For point pt:
        //   If pt < center: any interval overlapping pt could be in left subtree or at this node or in right subtree (if lo <= pt < center... but right has lo > center > pt, so no)
        //   If pt >= center: could be in right subtree or at this node or left subtree (if hi >= pt >= center)
        // So we need to check both subtrees but prune by maxHi.
        // Simplified: just recurse both with maxHi pruning (already done at top of function).
        // But that defeats the purpose. Let's do it properly:
        // Actually, we can do a simpler correct approach: just recurse both with pruning.
        // The maxHi pruning ensures efficiency for most cases. For correctness let's just do both.
        // The standard centered interval tree does:
        //   left subtree: intervals with lo <= center and hi >= center
        //   right subtree: intervals with lo > center
        // For query pt:
        //   if pt < center: search node + left (left can contain [lo,hi] where lo<=center, hi>=pt or hi<pt pruned)
        //     right subtree has lo > center > pt, so cannot overlap. Skip right.
        //   if pt >= center: search node + right (right has lo > center, could still have hi >= pt)
        //     left subtree has intervals with lo<=center<=pt and hi>=center, but hi could be >= pt or < pt.
        //     Wait, left subtree intervals all have hi >= center. But center <= pt, so hi >= center doesn't imply hi >= pt.
        //     Actually left intervals: lo <= center and hi >= center. If pt >= center, then lo <= center <= pt, and we need hi >= pt.
        //     So left subtree CAN contain overlapping intervals. We must check left too.
        // Hmm, the standard centred interval tree only checks one side because it separates by center differently.
        // Let me use the simpler approach: always recurse both with maxHi pruning.
        queryNode(nodes[nd].left, pt, res);
        queryNode(nodes[nd].right, pt, res);
    }

public:
    IntervalTree() : root(-1) {}

    void insert(int lo, int hi) {
        Node n;
        n.lo = lo; n.hi = hi; n.center = (lo + hi) / 2; n.maxHi = hi;
        n.left = n.right = -1;
        nodes.push_back(n);
        int nd = (int)nodes.size() - 1;

        // Insert into the centered tree (linear rebuild for simplicity under 200 lines)
        data.push_back({lo, hi});
        std::vector<int> ids(data.size());
        for (size_t i = 0; i < data.size(); i++) ids[i] = (int)i;
        // rebuild: we need a mapping from data index to node in the tree
        // This is getting complex. Let's use a simpler approach.
        rebuild();
    }

    void rebuild() {
        nodes.clear();
        nodes.push_back({}); // dummy root
        root = -1;
        if (data.empty()) return;

        // We need to build a centered interval tree from data[]
        // Use a separate approach: sort and build recursively.
        // Let me use a completely different simpler implementation.
        // Actually let me just redo this with a flat approach.
        buildTree();
    }

    void buildTree() {
        // Use indices into data sorted by lo
        std::vector<int> sorted(data.size());
        for (size_t i = 0; i < data.size(); i++) sorted[i] = (int)i;
        std::sort(sorted.begin(), sorted.end(), [&](int a, int b) {
            return data[a].lo < data[b].lo;
        });
        root = buildCentered(sorted, 0, (int)sorted.size() - 1);
    }

    int buildCentered(std::vector<int>& sorted, int l, int r) {
        if (l > r) return -1;
        int nd = (int)nodes.size();
        nodes.push_back({});

        // find center of all intervals
        int lo = data[sorted[l]].lo, hi = data[sorted[l]].hi;
        for (int i = l; i <= r; i++) {
            lo = std::min(lo, data[sorted[i]].lo);
            hi = std::max(hi, data[sorted[i]].hi);
        }
        int center = (lo + hi) / 2;

        // find interval closest to center
        int best = l;
        for (int i = l + 1; i <= r; i++) {
            int bc = (data[sorted[best]].lo + data[sorted[best]].hi) / 2;
            int c = (data[sorted[i]].lo + data[sorted[i]].hi) / 2;
            if (std::abs(c - center) < std::abs(bc - center)) best = i;
        }
        std::swap(sorted[l], sorted[best]);
        nodes[nd].lo = data[sorted[l]].lo;
        nodes[nd].hi = data[sorted[l]].hi;
        nodes[nd].center = center;

        // split: left = intervals that straddle center (lo<=center and hi>=center), excluding the one at sorted[l]
        // right = rest
        std::vector<int> leftIds, rightIds;
        for (int i = l + 1; i <= r; i++) {
            if (data[sorted[i]].lo <= center)
                leftIds.push_back(sorted[i]);
            else
                rightIds.push_back(sorted[i]);
        }
        {
            int pos = l + 1;
            for (int id : leftIds) sorted[pos++] = id;
            for (int id : rightIds) sorted[pos++] = id;
        }
        int split = l + 1 + (int)leftIds.size();
        nodes[nd].left = buildCentered(sorted, l + 1, split - 1);
        nodes[nd].right = buildCentered(sorted, split, r);
        pull(nd);
        return nd;
    }

    void erase(int lo, int hi) {
        auto it = std::find(data.begin(), data.end(), Interval{lo, hi});
        if (it != data.end()) {
            data.erase(it);
            rebuild();
        }
    }

    std::vector<Interval> query(int pt) {
        std::vector<Interval> res;
        queryNode(root, pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }

    bool empty() { return data.empty(); }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());

    // Insert intervals
    t.insert(1, 5);
    t.insert(6, 10);
    t.insert(3, 8);
    t.insert(12, 15);

    // Query point 4: overlaps [1,5] and [3,8]
    {
        auto res = t.query(4);
        assert(res.size() == 2);
        assert((res[0] == Interval{1, 5}));
        assert((res[1] == Interval{3, 8}));
    }

    // Query point 7: overlaps [6,10] and [3,8]
    {
        auto res = t.query(7);
        assert(res.size() == 2);
    }

    // Query point 0: no overlaps
    {
        auto res = t.query(0);
        assert(res.empty());
    }

    // Touching endpoints: [1,5] touches point 1 and 5 (inclusive)
    {
        auto res = t.query(1);
        assert(!res.empty()); // [1,5] and [3,8]? no, 3>1. [1,5] contains 1. [6,10]? no.
        assert(res.size() == 1);
    }
    {
        auto res = t.query(5);
        // [1,5] contains 5, [3,8] contains 5, [6,10]? 6>5 no
        assert(res.size() == 2);
    }

    // Erase
    t.erase(3, 8);
    {
        auto res = t.query(4);
        assert(res.size() == 1); // only [1,5]
    }
    {
        auto res = t.query(7);
        assert(res.size() == 1); // only [6,10]
    }

    // Erase all, query empty
    t.erase(1, 5);
    t.erase(6, 10);
    t.erase(12, 15);
    assert(t.empty());
    assert(t.query(5).empty());

    return 0;
}
