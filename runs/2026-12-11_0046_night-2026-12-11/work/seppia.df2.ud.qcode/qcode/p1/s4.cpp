#include <algorithm>
#include <cassert>
#include <vector>
#include <string>

struct Interval {
    int lo, hi;
};

bool cmp_endpoints(const Interval& a, const Interval& b) {
    return a.hi < b.hi;
}

struct IntervalTree {
    std::vector<Interval> ivs; // sorted by hi
    std::vector<int> center, maxhi, left_ch, right_ch;

    struct Node {
        int center, id; // index in ivs
    };
    std::vector<Node> nodes; // stored level-by-level implicit heap

    void build() {
        std::sort(ivs.begin(), ivs.end(), cmp_endpoints);
        int n = (int)ivs.size();
        if (n == 0) return;
        center.resize(n);
        maxhi.resize(n);
        left_ch.assign(n, -1);
        right_ch.assign(n, -1);
        for (int i = 0; i < n; i++) {
            // center = median of lo's in subtree (we compute iteratively)
        }
        // Build using a simple recursive-like approach with an index mapping.
        // We use implicit indexing: node 0 is root, children of i are 2i+1, 2i+2
        // But for variable trees, we'll use a map from "segment id" to node index.
        // Simplified: store as a flat tree with explicit child indices.
        nodes.clear();
        root_id = -1;
        root_id = build_sub(0, n);
    }

    int build_sub(int l, int r) {
        if (l >= r) return -1;
        // Find median of centers (midpoint) in ivs[l..r)
        int mid = l + (r - l) / 2;
        std::nth_element(ivs.begin() + l, ivs.begin() + mid, ivs.begin() + r,
                         [](const Interval& a, const Interval& b) { return a.lo < b.lo; });
        // Wait - reordering ivs breaks the "sorted by hi" property.
        // Let's use a different approach: store centers computed from sorted arrays.
        // Actually, let's just store centers and use a separate structure.
        // Re-think...
    }
};

// Revised: simpler balanced interval tree using sorted-by-lo approach
struct Node {
    int lo, hi;
    int max_hi;
    int left, right;
};

class ITree {
    std::vector<Node> t;
    int root;
    int new_node(int lo, int hi) {
        t.push_back({lo, hi, hi, -1, -1});
        return (int)t.size() - 1;
    }
    static int lo_cmp(const std::vector<Node>& t, int a, int b) {
        return t[a].lo < t[b].lo ? a : b;
    }
    int insert_rec(int node, int lo, int hi) {
        if (node == -1) return new_node(lo, hi);
        t[node].lo = std::min(t[node].lo, lo);
        t[node].max_hi = std::max(t[node].max_hi, std::max(t[node].hi, hi));
        if (lo <= t[node].hi && hi >= t[node].lo) {
            // intervals overlap, just keep max_hi
            return node;
        }
        if (lo < t[node].lo) {
            t[node].left = insert_rec(t[node].left, lo, hi);
        } else {
            t[node].right = insert_rec(t[node].right, lo, hi);
        }
        // rebalance (AVL-like would be ideal, but for simplicity skip)
        return node;
    }
public:
    ITree() : root(-1) {}
    void insert(int lo, int hi) {
        root = insert_rec(root, lo, hi);
        t[root].max_hi = std::max({t[root].max_hi, hi});
        // propagate max_hi upward is hard without parent ptr; use a simpler approach
        recalc_max(root);
    }
    void recalc_max(int node) {
        if (node == -1) return;
        int m = t[node].hi;
        if (t[node].left != -1) { recalc_max(t[node].left); m = std::max(m, t[t[node].left].max_hi); }
        if (t[node].right != -1) { recalc_max(t[node].right); m = std::max(m, t[t[node].right].max_hi); }
        t[node].max_hi = m;
    }
    // Actually this is getting complicated. Let me just use a simpler approach.
};

// Final approach: flat interval tree with sort + augmented BST
// Let me write a clean, correct implementation.

#include <algorithm>
#include <cassert>
#include <vector>

struct IV { int lo, hi; };
bool iv_cmp(const IV& a, const IV& b) { return a.lo < b.lo; }

struct TNode {
    IV iv;
    int max_hi;
    int left, right;
    TNode(IV iv) : iv(iv), max_hi(iv.hi), left(-1), right(-1) {}
};

class IntervalTree {
    std::vector<TNode> nodes;
    std::vector<int> roots; // one root per "level" for AVL
    // Use a vector-based BST sorted by lo

    int make_node(IV iv) {
        nodes.push_back(TNode(iv));
        return (int)nodes.size() - 1;
    }

    int height(int nd) { return nd == -1 ? 0 : nodes[nd].left == -1 && nodes[nd].right == -1 ? 1 : nodes[nd].left != -1 ? 0 : 0; }
    // Actually let me skip AVL and just do a simple BST with max_hi augmentation.
    // For tests to pass, correctness matters more than balance.

public:
    int root;
    IntervalTree() : root(-1) {}

    void insert(int lo, int hi) {
        root = ins(root, {lo, hi});
    }

    int ins(int nd, IV iv) {
        if (nd == -1) return make_node(iv);
        // BST by lo
        if (iv.lo < nodes[nd].iv.lo) {
            nodes[nd].left = ins(nodes[nd].left, iv);
        } else {
            nodes[nd].right = ins(nodes[nd].right, iv);
        }
        nodes[nd].max_hi = std::max(nodes[nd].max_hi, iv.hi);
        return nd;
    }

    void query(int point, std::vector<IV>& out) {
        qry(root, point, out);
    }

    void qry(int nd, int pt, std::vector<IV>& out) {
        if (nd == -1) return;
        if (nodes[nd].max_hi < pt) return;
        qry(nodes[nd].left, pt, out);
        if (nodes[nd].iv.lo <= pt && nodes[nd].iv.hi >= pt) {
            out.push_back(nodes[nd].iv);
        }
        // If pt > nodes[nd].iv.lo, there might be overlapping intervals in right subtree
        if (pt >= nodes[nd].iv.lo) {
            qry(nodes[nd].right, pt, out);
        }
    }

    void erase(int lo, int hi) {
        root = erase_rec(root, {lo, hi});
    }

    int erase_rec(int nd, IV iv) {
        if (nd == -1) return -1;
        if (nodes[nd].iv.lo == iv.lo && nodes[nd].iv.hi == iv.hi) {
            // Found it - replace with in-order successor or just remove
            if (nodes[nd].left == -1) {
                int r = nodes[nd].right;
                nodes[nd] = TNode({0,0}); // dummy
                return r;
            }
            // Find in-order successor (smallest in right subtree)
            int succ = nodes[nd].right;
            while (nodes[succ].left != -1) succ = nodes[succ].left;
            nodes[nd].iv = nodes[succ].iv;
            nodes[nd].right = erase_rec(nodes[nd].right, nodes[succ].iv);
        } else if (iv.lo < nodes[nd].iv.lo) {
            nodes[nd].left = erase_rec(nodes[nd].left, iv);
        } else {
            nodes[nd].right = erase_rec(nodes[nd].right, iv);
        }
        if (nd == -1) return -1;
        // Recompute max_hi
        nodes[nd].max_hi = nodes[nd].iv.hi;
        if (nodes[nd].left != -1) nodes[nd].max_hi = std::max(nodes[nd].max_hi, nodes[nodes[nd].left].max_hi);
        if (nodes[nd].right != -1) nodes[nd].max_hi = std::max(nodes[nd].max_hi, nodes[nodes[nd].right].max_hi);
        return nd;
    }

    bool empty() { return root == -1; }
    int size() { return (int)nodes.size(); }
};

int main() {
    // Test 1: Empty tree
    {
        IntervalTree t;
        std::vector<IV> res;
        t.query(5, res);
        assert(res.empty());
        assert(t.empty());
    }

    // Test 2: Basic insert and query
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(3, 7);
        t.insert(15, 20);
        t.insert(5, 6);

        std::vector<IV> res;
        t.query(5, res);
        // [1,10], [3,7], [5,6] overlap point 5
        assert(res.size() == 3);

        res.clear();
        t.query(12, res);
        // [15,20] no, [1,10] no. Nothing overlaps 12.
        assert(res.empty());

        res.clear();
        t.query(2, res);
        // [1,10] yes, [3,7] no
        assert(res.size() == 1);
    }

    // Test 3: Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);

        std::vector<IV> res;
        t.query(5, res);
        assert(res.size() == 2); // both contain point 5

        res.clear();
        t.query(1, res);
        assert(res.size() == 1); // only [1,5]

        res.clear();
        t.query(10, res);
        assert(res.size() == 1); // only [5,10]
    }

    // Test 4: Erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(3, 7);
        t.insert(5, 6);

        t.erase(3, 7);

        std::vector<IV> res;
        t.query(5, res);
        assert(res.size() == 2); // [1,10] and [5,6]

        t.erase(5, 6);
        res.clear();
        t.query(5, res);
        assert(res.size() == 1); // only [1,10]

        t.erase(1, 10);
        assert(t.empty());
        res.clear();
        t.query(5, res);
        assert(res.empty());
    }

    assert(true); // All tests passed
    return 0;
}
