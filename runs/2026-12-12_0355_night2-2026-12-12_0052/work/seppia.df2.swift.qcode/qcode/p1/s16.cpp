#include <algorithm>
#include <cassert>
#include <set>
#include <vector>

struct Interval {
    int lo, hi;
    Interval(int l = 0, int h = 0) : lo(l), hi(h) {}
    bool operator<(const Interval& o) const {
        if (lo != o.lo) return lo < o.lo;
        return hi < o.hi;
    }
    bool overlaps(int pt) const { return lo <= pt && pt <= hi; }
};

class IntervalTree {
    std::multiset<Interval> ivs;

    struct Node {
        int maxEnd;
        std::vector<Interval> ivs;
    };
    struct Cmp {
        bool operator()(const Node& a, const Node& b) const { return a.maxEnd > b.maxEnd; }
    };
    std::set<Node, Cmp> tree;
    std::set<int> pointSet;

    static Node makeNode(const std::vector<Interval>& v) {
        Node n;
        n.ivs = v;
        n.maxEnd = v.empty() ? -1 : v[0].hi;
        for (auto& iv : v) n.maxEnd = std::max(n.maxEnd, iv.hi);
        return n;
    }

public:
    void insert(int lo, int hi) {
        ivs.insert(Interval(lo, hi));
        if (!pointSet.count(lo)) {
            int l = lo;
            while (!pointSet.count(l)) { pointSet.insert(l); l++; }
            int p = lo;
            std::vector<Interval> batch;
            while (true) {
                bool done = false;
                for (auto it = ivs.lower_bound(Interval(p, -1)); ; ++it) {
                    if (it == ivs.end() || it->lo > p) break;
                    batch.push_back(*it);
                    ivs.erase(it);
                }
                auto node = tree.find(makeNode(batch));
                if (node == tree.end())
                    tree.insert(makeNode(std::move(batch)));
                else
                    node->ivs.insert(node->ivs.end(), batch.begin(), batch.end());
                if (p >= hi) { done = true; break; }
                batch.clear();
                p++;
            }
        }
    }

    bool erase(int lo, int hi) {
        auto it = ivs.find(Interval(lo, hi));
        if (it == ivs.end()) return false;
        ivs.erase(it);
        if (pointSet.count(lo)) {
            auto nd = tree.find(makeNode({Interval(lo, hi)}));
            if (nd != tree.end()) {
                auto& v = const_cast<std::vector<Interval>&>(nd->ivs);
                v.erase(std::remove(v.begin(), v.end(), Interval(lo, hi)), v.end());
                if (v.empty()) tree.erase(nd);
                else {
                    int me = v[0].hi;
                    for (auto& iv : v) me = std::max(me, iv.hi);
                    const_cast<int&>(nd->maxEnd) = me;
                }
            }
        }
        return true;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        if (pointSet.empty() || pointSet.count(pt)) {
            for (auto& nd : tree) {
                if (nd.maxEnd < pt) break;
                for (auto& iv : nd.ivs)
                    if (iv.overlaps(pt)) res.push_back(iv);
            }
        }
        for (auto it = ivs.lower_bound(Interval(pt, 0)); it != ivs.end(); ++it) {
            if (it->lo > pt) break;
            if (it->overlaps(pt)) res.push_back(*it);
        }
        std::sort(res.begin(), res.end());
        return res;
    }

    bool empty() const { return ivs.empty(); }
    size_t size() const { return ivs.size(); }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
        assert(!t.erase(1, 10));
    }
    // Single interval
    {
        IntervalTree t;
        t.insert(1, 10);
        assert(t.size() == 1);
        auto q = t.query(5);
        assert(q.size() == 1 && q[0] == Interval(1, 10));
        assert(t.query(1).size() == 1);   // left endpoint
        assert(t.query(10).size() == 1);  // right endpoint
        assert(t.query(0).empty());
        assert(t.query(11).empty());
        assert(t.erase(1, 10));
        assert(t.query(5).empty());
    }
    // Overlapping intervals
    {
        IntervalTree t;
        t.insert(1, 5); t.insert(3, 8); t.insert(7, 12);
        auto q5 = t.query(5);
        assert(q5.size() == 2);
        assert(q5[0] == Interval(1, 5) && q5[1] == Interval(3, 8));
        auto q7 = t.query(7);
        assert(q7.size() == 2 && q7[0] == Interval(3, 8) && q7[1] == Interval(7, 12));
        assert(t.query(6).size() == 2);
        assert(t.query(0).empty());
        assert(t.query(13).empty());
    }
    // Touching endpoints
    {
        IntervalTree t;
        t.insert(1, 5); t.insert(5, 10);
        auto q = t.query(5);
        assert(q.size() == 2);
        assert(t.query(0).empty() && t.query(11).empty());
    }
    // Erase specific intervals
    {
        IntervalTree t;
        t.insert(1, 5); t.insert(3, 8); t.insert(7, 12); t.insert(10, 15);
        assert(t.erase(3, 8));
        assert(!t.erase(3, 8));
        auto q7 = t.query(7);
        assert(q7.size() == 2 && q7[0] == Interval(1, 5) && q7[1] == Interval(7, 12));
        assert(t.size() == 3);
        t.insert(3, 8);
        assert(t.query(7).size() == 3);
    }
    // Many intervals
    {
        IntervalTree t;
        for (int i = 0; i < 50; i++) t.insert(i, i + 10);
        auto q = t.query(20);
        assert(q.size() == 11);
        assert(t.query(-1).empty());
        for (int i = 0; i < 50; i++) assert(t.erase(i, i + 10));
        assert(t.query(20).empty());
        assert(t.empty());
    }
    return 0;
}
