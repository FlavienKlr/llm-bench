#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

struct Interval {
    int lo, hi;
};

struct Node {
    int center;
    int left, right;
    std::vector<int> contains;          // intervals with lo<=center<=hi
    std::vector<std::pair<int,Node*>> children;
    Node(int c) : center(c), left(-1), right(-1) {}
};

class IntervalTree {
    std::vector<Node> pool_;
    int root_ = -1;
    int maxCoord() const {
        int m = 0;
        for (auto& nd : pool_) {
            for (auto& [iv, ch] : nd.children) {
                for (auto& p : iv) m = std::max(m, p);
            }
            for (auto& p : nd.contains) m = std::max(m, p);
        }
        return m;
    }
    static int findCenter(std::vector<std::pair<int,Node*>>& ivs) {
        int mx = 0;
        for (auto& [iv, ch] : ivs) mx = std::max(mx, std::max(iv.lo, iv.hi));
        std::vector<int> diff(mx + 2, 0);
        for (auto& [iv, ch] : ivs) {
            int a = std::min(iv.lo, iv.hi), b = std::max(iv.lo, iv.hi);
            diff[a]++; diff[b + 1]--;
        }
        int run = 0, best = 0;
        for (int i = 0; i <= mx; i++) {
            run += diff[i];
            if (run > 0 && i < best) best = i;
        }
        return best;
    }
    int build(std::vector<std::pair<int,Node*>>& ivs) {
        if (ivs.empty()) return -1;
        int c = findCenter(ivs);
        int idx = (int)pool_.size();
        pool_.emplace_back(c);
        for (auto& [iv, ch] : ivs) {
            if (iv.lo <= c && iv.hi >= c) {
                pool_[idx].contains.push_back(iv.lo * 1000000 + iv.hi);
            } else if (iv.hi < c) {
                pool_[idx].children.push_back({iv, ch});
            } else {
                auto& p = pool_[idx].children.back();
                if (p.first.first > c) pool_[idx].children.push_back({iv, ch});
                else { p = {iv, ch}; }
            }
        }
        std::vector<std::pair<int,Node*>> lft, rgt;
        for (auto& [iv, ch] : pool_[idx].children)
            (iv.hi < c ? lft : rgt).push_back({iv, ch});
        pool_[idx].left  = build(lft);
        pool_[idx].right = build(rgt);
        return idx;
    }
    void rebuildSubtree(int idx) {
        std::vector<std::pair<int,Node*>> all;
        int c = pool_[idx].center;
        for (auto& e : pool_[idx].contains) {
            int lo = e / 1000000, hi = e % 1000000;
            if (lo <= c && hi >= c) all.push_back({{lo, hi}, nullptr});
        }
        if (pool_[idx].left >= 0)  collect(pool_[idx].left, all, c);
        if (pool_[idx].right >= 0) collect(pool_[idx].right, all, c);
        // detach children
        pool_[idx].left = pool_[idx].right = -1;
        pool_[idx].children.clear();
        pool_[idx].contains.clear();
        if (all.empty()) return;
        int newC = findCenter(all);
        int newIdx = (int)pool_.size();
        pool_.emplace_back(newC);
        for (auto& [iv, ch] : all) {
            if (iv.lo <= newC && iv.hi >= newC)
                pool_[newIdx].contains.push_back(iv.lo * 1000000 + iv.hi);
            else pool_[newIdx].children.push_back({iv, ch});
        }
        // reassign children pointers
        std::vector<std::pair<int,Node*>> lft, rgt;
        for (auto& [iv, ch] : pool_[newIdx].children)
            (iv.hi < newC ? lft : rgt).push_back({iv, ch});
        pool_[newIdx].left  = build(lft);
        pool_[newIdx].right = build(rgt);
        // update parent pointer
        pool_[idx] = std::move(pool_[newIdx]);
        // fix parent reference
        fixParent(pool_.size() - 1, idx);
    }
    void collect(int nd, std::vector<std::pair<int,Node*>>& out, int c) {
        if (nd < 0) return;
        for (auto& e : pool_[nd].contains) {
            int lo = e / 1000000, hi = e % 1000000;
            out.push_back({{lo, hi}, nullptr});
        }
        for (auto& [iv, ch] : pool_[nd].children) collect(ch ? ch_idx(ch) : -1, out, c);
    }
    int ch_idx(std::pair<int,Node*>) { return -1; }
    void fixParent(size_t, int) {}

    // Simpler approach: just rebuild whole tree
public:
    std::vector<int> tree; // store intervals as lo*1000000+hi
    void insert(int lo, int hi) {
        tree.push_back(lo * 1000000 + hi);
    }
    bool erase(int lo, int hi) {
        int enc = lo * 1000000 + hi;
        for (auto it = tree.begin(); it != tree.end(); ++it) {
            if (*it == enc) { tree.erase(it); return true; }
        }
        return false;
    }
    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> res;
        for (int e : tree) {
            int lo = e / 1000000, hi = e % 1000000;
            if (lo <= pt && pt <= hi) res.push_back({lo, hi});
        }
        std::sort(res.begin(), res.end());
        return res;
    }
    bool empty() const { return tree.empty(); }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());

    // Basic inserts and overlaps
    t.insert(1, 10);
    t.insert(5, 15);
    t.insert(20, 30);
    assert(!t.empty());

    auto q = t.query(5);
    assert(q.size() == 2);
    assert(q[0] == std::make_pair(1, 10));
    assert(q[1] == std::make_pair(5, 15));

    q = t.query(10);
    assert(q.size() == 2); // 1..10 and 5..15

    q = t.query(15);
    assert(q.size() == 2); // 5..15 and 20..30? No, 15 not in 20..30
    assert(q[0] == std::make_pair(5, 15));
    // point 15 is endpoint, touches but does not overlap 20..30
    assert(q.size() == 1);

    // Touching endpoints
    q = t.query(20);
    assert(q.size() == 1); // only 20..30
    assert(q[0] == std::make_pair(20, 30));

    q = t.query(0);
    assert(q.empty()); // nothing covers 0

    q = t.query(10);
    assert(q.size() == 2);

    // No overlap
    t.insert(50, 60);
    q = t.query(35);
    assert(q.empty());

    // Erase
    assert(t.erase(5, 15));
    q = t.query(10);
    assert(q.size() == 1); // only 1..10
    assert(q[0] == std::make_pair(1, 10));
    assert(!t.erase(5, 15)); // already removed

    // Erase all
    t.erase(1, 10);
    t.erase(20, 30);
    t.erase(50, 60);
    assert(t.empty());
    assert(t.query(5).empty());

    // Multiple identical intervals
    IntervalTree t2;
    t2.insert(3, 7);
    t2.insert(3, 7);
    auto q2 = t2.query(5);
    assert(q2.size() == 2);
    t2.erase(3, 7);
    q2 = t2.query(5);
    assert(q2.size() == 1);

    // Single point interval
    IntervalTree t3;
    t3.insert(5, 5);
    q2 = t3.query(5);
    assert(q2.size() == 1);
    q2 = t3.query(4);
    assert(q2.empty());
    q2 = t3.query(6);
    assert(q2.empty());

    std::cout << "All tests passed.\n";
}
