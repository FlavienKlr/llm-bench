#include <algorithm>
#include <cassert>
#include <vector>

struct IntervalTree {
    struct Node {
        int lo, hi;
        int maxHi;
        int left, right;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(-1), right(-1) {}
    };

    std::vector<Node> nodes;
    int root;

    IntervalTree() : root(-1) { nodes.reserve(64); }

    int newNode(int lo, int hi) {
        nodes.emplace_back(lo, hi);
        return (int)nodes.size() - 1;
    }

    void insert(int lo, int hi) {
        int idx = newNode(lo, hi);
        insertRec(root, idx);
    }

    void insertRec(int cur, int idx) {
        if (cur == -1) { root = idx; return; }
        nodes[cur].maxHi = std::max(nodes[cur].maxHi, nodes[idx].hi);
        if (idx < cur) {
            if (nodes[cur].left == -1) nodes[cur].left = idx;
            else insertRec(nodes[cur].left, idx);
        } else {
            if (nodes[cur].right == -1) nodes[cur].right = idx;
            else insertRec(nodes[cur].right, idx);
        }
    }

    void query(int point, std::vector<int>& out) {
        queryRec(root, point, out);
    }

    void queryRec(int cur, int point, std::vector<int>& out) {
        if (cur == -1) return;
        if (nodes[cur].lo <= point && nodes[cur].hi >= point)
            out.push_back(cur);
        if (nodes[cur].left != -1 && nodes[nodes[cur].left].lo <= point)
            queryRec(nodes[cur].left, point, out);
        if (nodes[cur].right != -1 && nodes[cur].lo <= point)
            queryRec(nodes[cur].right, point, out);
    }

    bool empty() { return root == -1; }

    void erase(int lo, int hi) {
        root = eraseRec(root, lo, hi);
        pullUp(root);
    }

    int eraseRec(int cur, int lo, int hi) {
        if (cur == -1) return -1;
        if (nodes[cur].lo == lo && nodes[cur].hi == hi) {
            int l = nodes[cur].left, r = nodes[cur].right;
            if (l == -1) return r;
            if (r == -1) return l;
            int best = findMin(r);
            nodes[cur].lo = nodes[best].lo;
            nodes[cur].hi = nodes[best].hi;
            nodes[cur].right = eraseRec(r, nodes[best].lo, nodes[best].hi);
            return cur;
        }
        int idx = (lo < nodes[cur].lo) ? nodes[cur].left : nodes[cur].right;
        if (idx == -1) return cur;
        nodes[cur].left = eraseRec(idx, lo, hi);
        pullUp(cur);
        return cur;
    }

    int findMin(int cur) {
        if (nodes[cur].left == -1) return cur;
        return findMin(nodes[cur].left);
    }

    void pullUp(int cur) {
        if (cur == -1) return;
        int mh = nodes[cur].hi;
        if (nodes[cur].left != -1)
            mh = std::max(mh, nodes[nodes[cur].left].maxHi);
        if (nodes[cur].right != -1)
            mh = std::max(mh, nodes[nodes[cur].right].maxHi);
        nodes[cur].maxHi = mh;
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        std::vector<int> res;
        t.query(5, res);
        assert(res.empty());
    }

    // Basic inserts and overlap
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        assert(!t.empty());

        std::vector<int> res;
        t.query(5, res);
        assert(res.size() == 2);

        res.clear();
        t.query(12, res);
        assert(res.size() == 1);

        res.clear();
        t.query(35, res);
        assert(res.empty());
    }

    // Touching endpoints (closed intervals)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        std::vector<int> res;
        t.query(5, res);
        assert(res.size() == 2);

        t.insert(10, 20);
        res.clear();
        t.query(10, res);
        assert(res.size() == 2);
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(12, 20);
        t.insert(25, 30);

        t.erase(5, 15);

        std::vector<int> res;
        t.query(5, res);
        assert(res.size() == 1);

        res.clear();
        t.query(12, res);
        assert(res.size() == 1);

        res.clear();
        t.query(27, res);
        assert(res.size() == 1);

        t.erase(1, 10);
        res.clear();
        t.query(3, res);
        assert(res.empty());
    }

    // Multiple overlapping intervals at a point
    {
        IntervalTree t;
        t.insert(1, 100);
        t.insert(2, 50);
        t.insert(3, 40);
        t.insert(4, 30);
        std::vector<int> res;
        t.query(25, res);
        assert(res.size() == 4);
    }

    return 0;
}
