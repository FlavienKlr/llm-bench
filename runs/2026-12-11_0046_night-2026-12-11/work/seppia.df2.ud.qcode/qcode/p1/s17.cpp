#include <algorithm>
#include <cassert>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        int left, right; // indices into nodes_, -1 = null
    };

    std::vector<Node> nodes_;
    std::vector<int> free_; // recycled indices

    int alloc(const Interval& iv) {
        int idx;
        if (!free_.empty()) { idx = free_.back(); free_.pop_back(); }
        else { idx = (int)nodes_.size(); nodes_.push_back({iv, iv.hi, -1, -1}); }
        nodes_[idx].iv = iv;
        nodes_[idx].maxHi = iv.hi;
        nodes_[idx].left = nodes_[idx].right = -1;
        return idx;
    }

    void release(int idx) { free_.push_back(idx); }

    static int maxHi(const std::vector<Node>& n, int idx) {
        return idx == -1 ? INT32_MIN : n[idx].maxHi;
    }

    void insert(Interval iv) {
        int root = -1;
        if (nodes_.empty() && free_.empty()) { root = alloc(iv); return; }
        // If tree is empty (root is conceptually null)
        // We'll use a simple approach: find root from a member or rebuild
        // Let's store root
        if (rootIdx_ == -1) { rootIdx_ = alloc(iv); return; }
        insertHelper(rootIdx_, iv);
    }

    int rootIdx_ = -1;

    void insertHelper(int& idx, Interval iv) {
        if (idx == -1) { idx = alloc(iv); return; }
        if (iv.lo <= nodes_[idx].iv.lo) {
            // new node becomes left child, old becomes right
            int old = idx;
            idx = alloc(iv);
            nodes_[idx].right = old;
        } else {
            nodes_[idx].maxHi = std::max(nodes_[idx].maxHi, iv.hi);
            insertHelper(nodes_[idx].right, iv);
        }
    }

    void erase(Interval iv) {
        rootIdx_ = eraseHelper(rootIdx_, iv);
    }

    int eraseHelper(int idx, Interval iv) {
        if (idx == -1) return -1;
        if (nodes_[idx].iv.lo == iv.lo && nodes_[idx].iv.hi == iv.hi) {
            int l = nodes_[idx].left, r = nodes_[idx].right;
            release(idx);
            if (l == -1) return r;
            if (r == -1) return l;
            // merge: find min from right subtree
            int mn = r;
            while (nodes_[mn].left != -1) mn = nodes_[mn].left;
            nodes_[idx].iv = nodes_[mn].iv;
            nodes_[idx].right = eraseMinDelete(r);
            recalcMax(idx);
            return idx;
        }
        nodes_[idx].maxHi = std::max(nodes_[idx].maxHi, iv.hi);
        if (iv.lo <= nodes_[idx].iv.lo)
            nodes_[idx].left = eraseHelper(nodes_[idx].left, iv);
        else
            nodes_[idx].right = eraseHelper(nodes_[idx].right, iv);
        recalcMax(idx);
        return idx;
    }

    int eraseMinDelete(int idx) {
        if (nodes_[idx].left == -1) { int r = nodes_[idx].right; release(idx); return r; }
        nodes_[idx].left = eraseMinDelete(nodes_[idx].left);
        recalcMax(idx);
        return idx;
    }

    void recalcMax(int idx) {
        if (idx == -1) return;
        nodes_[idx].maxHi = nodes_[idx].iv.hi;
        if (nodes_[idx].left != -1) nodes_[idx].maxHi = std::max(nodes_[idx].maxHi, nodes_[nodes_[idx].left].maxHi);
        if (nodes_[idx].right != -1) nodes_[idx].maxHi = std::max(nodes_[idx].maxHi, nodes_[nodes_[idx].right].maxHi);
    }

    void query(int point, std::vector<Interval>& out) const {
        queryHelper(rootIdx_, point, out);
    }

    void queryHelper(int idx, int point, std::vector<Interval>& out) const {
        if (idx == -1) return;
        if (nodes_[idx].maxHi < point) return;
        queryHelper(nodes_[idx].left, point, out);
        if (nodes_[idx].iv.lo <= point && point <= nodes_[idx].iv.hi)
            out.push_back(nodes_[idx].iv);
        if (nodes_[idx].iv.lo < point)
            queryHelper(nodes_[idx].right, point, out);
    }

    bool empty() const { return rootIdx_ == -1; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        std::vector<Interval> res;
        t.query(5, res);
        assert(res.empty());
    }
    // Insert and query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});
        assert(!t.empty());

        std::vector<Interval> res;
        t.query(4, res); // overlaps [1,5] and [3,8]
        std::sort(res.begin(), res.end());
        assert(res.size() == 2);
        assert(res[0] == (Interval{1,5}));
        assert(res[1] == (Interval{3,8}));

        res.clear();
        t.query(7, res); // overlaps [3,8] and [6,10]
        std::sort(res.begin(), res.end());
        assert(res.size() == 2);
        assert(res[0] == (Interval{3,8}));
        assert(res[1] == (Interval{6,10}));

        res.clear();
        t.query(11, res); // no overlap
        assert(res.empty());

        // Touching endpoints
        res.clear();
        t.query(5, res); // [1,5] overlaps at endpoint
        assert(res.size() == 1);
        assert(res[0] == (Interval{1,5}));

        res.clear();
        t.query(8, res); // [3,8] endpoint
        assert(res.size() == 1);
        assert(res[0] == (Interval{3,8}));
    }
    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});

        t.erase({3, 8});
        std::vector<Interval> res;
        t.query(4, res);
        assert(res.size() == 1);
        assert(res[0] == (Interval{1,5}));

        res.clear();
        t.query(7, res);
        assert(res.size() == 1);
        assert(res[0] == (Interval{6,10}));

        t.erase({1, 5});
        res.clear();
        t.query(4, res);
        assert(res.empty());
    }
    return 0;
}
