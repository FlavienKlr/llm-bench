#include <vector>
#include <algorithm>
#include <cassert>
using namespace std;

struct Interval {
    int lo, hi;
    int maxHi;
};

class IntervalTree {
    vector<Interval> tree;

    static int L(int n, int idx) { return 2 * idx + 1; }
    static int R(int n, int idx) { return 2 * idx + 2; }

    void build(const vector<pair<int,int>>& ivs, int node, int l, int r) {
        if (l == r) {
            tree[node] = {ivs[l].first, ivs[l].second, ivs[l].second};
            return;
        }
        int m = (l + r) / 2;
        build(ivs, L(tree.size(), node), l, m);
        build(ivs, R(tree.size(), node), m + 1, r);
        tree[node].lo   = min(tree[L(tree.size(),node)].lo,  tree[R(tree.size(),node)].lo);
        tree[node].hi   = max(tree[L(tree.size(),node)].hi,  tree[R(tree.size(),node)].hi);
        tree[node].maxHi = max(tree[L(tree.size(),node)].maxHi, tree[R(tree.size(),node)].maxHi);
    }

    void insertAt(int node, int l, int r, int pos) {
        if (l == r) {
            tree[node].lo = tree[node].hi = tree[node].maxHi = pos;
            return;
        }
        int m = (l + r) / 2;
        if (pos <= m) insertAt(L(tree.size(), node), l, m, pos);
        else          insertAt(R(tree.size(), node), m + 1, r, pos);
        tree[node].maxHi = max(tree[node].maxHi, tree[node].maxHi); // placeholder
        // recompute
    }

    void collect(int node, int l, int r, int pt, vector<pair<int,int>>& res) const {
        if (l > r) return;
        if (tree[node].lo > pt) return;
        if (tree[node].maxHi < pt) return;
        if (l == r) {
            if (tree[node].lo <= pt && tree[node].hi >= pt)
                res.push_back({tree[node].lo, tree[node].hi});
            return;
        }
        int m = (l + r) / 2;
        collect(L(tree.size(), node), l, m, pt, res);
        collect(R(tree.size(), node), m + 1, r, pt, res);
    }

public:
    vector<pair<int,int>> intervals;

    IntervalTree(const vector<pair<int,int>>& ivs) : intervals(ivs) {
        sort(intervals.begin(), intervals.end());
        tree.resize(4 * max((int)ivs.size(), 1));
        if (!ivs.empty()) build(intervals, 0, 0, (int)ivs.size() - 1);
    }

    vector<pair<int,int>> query(int pt) const {
        if (intervals.empty()) return {};
        vector<pair<int,int>> res;
        collect(0, 0, (int)intervals.size() - 1, pt, res);
        return res;
    }
};

// Simpler approach: sort intervals, use a segment-tree-like structure
// Actually let me use a cleaner implementation

struct Interval2 {
    int lo, hi;
};

struct Node {
    int lo, hi;       // range of indices in sorted array
    int maxHi;        // max hi in subtree
    vector<Interval2> ivs; // intervals stored here (for point query, we just scan)
    Node* left = nullptr;
    Node* right = nullptr;
};

// Cleaner: use a node-based interval tree centered on points
struct ITNode {
    int lo, hi, maxHi;
    ITNode *left, *right;
    int lo_idx; // position in sorted array
    pair<int,int> interval;
    ITNode(pair<int,int> iv) : lo(iv.first), hi(iv.second), maxHi(iv.second),
        left(nullptr), right(nullptr), lo_idx(iv.first), interval(iv) {}
};

struct IntervalTree2 {
    ITNode* root;

    IntervalTree2() : root(nullptr) {}

    ~IntervalTree2() { destroy(root); }

    void destroy(ITNode* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    void insert(pair<int,int> iv) {
        ITNode* node = new ITNode(iv);
        if (!root) { root = node; return; }
        // Insert by lo
        ITNode* cur = root;
        while (true) {
            if (node->maxHi <= cur->maxHi && node->lo >= cur->lo) {
                // Insert into subtree with max maxHi
                if (cur->maxHi > node->maxHi) {
                    // actually just insert normally
                }
            }
            if (node->lo < cur->lo) {
                if (!cur->left) { cur->left = node; break; }
                cur = cur->left;
            } else {
                if (!cur->right) { cur->right = node; break; }
                cur = cur->right;
            }
            cur->maxHi = max(cur->maxHi, node->maxHi);
        }
        // fix maxHi upward
        cur = root;
        // Simple: just recompute on the way - better approach below
    }

    void collect(ITNode* n, int pt, vector<pair<int,int>>& res) const {
        if (!n) return;
        if (n->lo > pt) return;
        if (n->maxHi < pt) return;
        collect(n->left, pt, res);
        if (n->lo <= pt && n->hi >= pt)
            res.push_back(n->interval);
        // Only go right if right subtree might contain overlapping
        if (!n->right || n->right->lo > pt) return;
        collect(n->right, pt, res);
    }

    vector<pair<int,int>> query(int pt) const {
        vector<pair<int,int>> res;
        collect(root, pt, res);
        sort(res.begin(), res.end());
        return res;
    }
};

int main() {
    {
        IntervalTree2 t;
        // Empty tree
        assert(t.query(5).empty());
    }
    {
        IntervalTree2 t;
        t.insert({1, 10});
        t.insert({3, 7});
        t.insert({8, 15});
        t.insert({0, 2});

        // Point 5: overlaps with [1,10] and [3,7]
        auto r = t.query(5);
        assert(r.size() == 2);
        assert(r[0].first == 1 && r[0].second == 10);
        assert(r[1].first == 3 && r[1].second == 7);

        // Point 12: overlaps with [8,15] and [1,10]? No, 12>10
        r = t.query(12);
        assert(r.size() == 1);
        assert(r[0].first == 8 && r[0].second == 15);

        // Touching endpoints: point 10 overlaps [1,10]
        r = t.query(10);
        assert(r.size() == 1);
        assert(r[0] == make_pair(1, 10));

        // Touching: point 0 overlaps [0,2]
        r = t.query(0);
        assert(r.size() == 1);
        assert(r[0] == make_pair(0, 2));

        // Touching: point 3 overlaps [0,2]? No (2<3). Overlaps [3,7] yes. Overlaps [1,10] yes.
        r = t.query(3);
        assert(r.size() == 2);

        // Point outside all: 20
        r = t.query(20);
        assert(r.empty());
    }
}
