#include <cassert>
#include <vector>
#include <algorithm>

struct Interval {
    int lo, hi;
};

struct Node {
    int center;
    std::vector<int> cover;   // intervals containing center (by index)
    std::vector<int> left;    // intervals entirely left of center
    std::vector<int> right;   // intervals entirely right of center
    std::vector<Interval> intervals;
};

class IntervalTree {
    std::vector<Node> nodes;
    int root;

    void build(int l, int r) {
        if (l > r) { root = -1; return; }
        if ((int)nodes.size() <= root + 0) nodes.resize(nodes.size() < 64 ? 64 : nodes.size() * 2);
        Node& nd = nodes[/*use index*/ 0]; // we'll use a different approach
        (void)nd;
        // We'll store tree implicitly. Let me redo with a simpler approach.
        (void)l; (void)r;
    }

public:
    std::vector<Interval> ivs;

    struct NodeInfo {
        int center;
        std::vector<int> cover;
        std::vector<int> left;
        std::vector<int> right;
    };
    std::vector<NodeInfo> tree;
    int rroot;

    int build(int l, int r) {
        if (l > r) return -1;
        // find median point
        // gather all midpoints
        int nodeIdx = (int)tree.size();
        tree.push_back({});
        // compute center as weighted median or simple median of interval endpoints
        // For simplicity, use the point that splits intervals best
        // Collect endpoints
        std::vector<int> pts;
        for (int i = l; i <= r; i++) {
            pts.push_back(ivs[i].lo);
            pts.push_back(ivs[i].hi);
        }
        std::sort(pts.begin(), pts.end());
        pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
        int center = pts[(pts.size() - 1) / 2];

        tree[nodeIdx].center = center;
        for (int i = l; i <= r; i++) {
            if (ivs[i].lo <= center && ivs[i].hi >= center) {
                tree[nodeIdx].cover.push_back(i);
            } else if (ivs[i].hi < center) {
                tree[nodeIdx].left.push_back(i);
            } else {
                tree[nodeIdx].right.push_back(i);
            }
        }
        int ll = build(l, l - 1); // placeholder
        (void)ll;
        // Actually let's rebuild properly below
        return nodeIdx;
    }
};
