#include <algorithm>
#include <cassert>
#include <vector>
#include <optional>

struct Interval {
    int low, high;
    auto operator<=>(const Interval& o) const noexcept {
        if (auto c = low <=> o.low; c != 0) return c;
        return high <=> o.high;
    }
};

class IntervalTree {
    // Each node stores the max high in its subtree, sorted low values for bisect.
    struct Node {
        int low, high, maxHigh;
        std::vector<Node> children;
        bool leaf;
    };

    static constexpr int kMaxChildren = 4;
    Node root_;
    size_t size_ = 0;

    static Node makeLeaf(std::vector<Interval>& ivs, size_t lo, size_t hi) {
        Node n{};
        n.leaf = true;
        n.low = 0;
        n.high = 0;
        n.maxHigh = -1'000'000'000;
        for (size_t i = lo; i < hi; ++i) {
            ivs[i].low = std::min(ivs[i].low, ivs[i].high);
            ivs[i].high = std::max(ivs[i].low, ivs[i].high);
            n.maxHigh = std::max(n.maxHigh, ivs[i].high);
            n.children.push_back({ivs[i].low, ivs[i].high, ivs[i].high, {}, true});
        }
        std::sort(n.children.begin(), n.children.end(),
                  [](const Node& a, const Node& b){ return a.low < b.low; });
        recompute(n);
        return n;
    }

    static void recompute(Node& n) {
        if (!n.leaf) {
            n.maxHigh = -1'000'000'000;
            for (auto& c : n.children)
                n.maxHigh = std::max(n.maxHigh, c.maxHigh);
        }
    }

    static Node makeInternal(Node left, Node right) {
        Node n{};
        n.leaf = false;
        n.low = left.low;
        n.high = std::max(left.high, right.high);
        n.maxHigh = std::max(left.maxHigh, right.maxHigh);
        n.children = {std::move(left), std::move(right)};
        return n;
    }

    static void queryNode(const Node& n, int pt, std::vector<std::pair<int,int>>& out) {
        if (n.leaf) {
            for (auto& c : n.children) {
                if (c.low <= pt && pt <= c.high)
                    out.emplace_back(c.low, c.high);
            }
            return;
        }
        for (auto& c : n.children) {
            if (c.maxHigh >= pt) {
                queryNode(c, pt, out);
            }
        }
    }

    static bool removePoint(Node& n, int pt, std::pair<int,int> iv) {
        if (n.leaf) {
            for (size_t i = 0; i < n.children.size(); ++i) {
                auto& c = n.children[i];
                if (c.low == iv.first && c.high == iv.second) {
                    n.children.erase(n.children.begin() + i);
                    recompute(n);
                    return true;
                }
            }
            return false;
        }
        for (auto& c : n.children) {
            if (c.maxHigh >= pt && removePoint(c, pt, iv)) {
                // Recheck: child may have become empty
                recompute(n);
                return true;
            }
        }
        return false;
    }

    // Simplified: just rebuild root after removal for correctness
    void rebuildRoot() {
        if (size_ == 0) return;
        std::vector<Interval> ivs = collect();
        ivs.erase(std::unique(ivs.begin(), ivs.end()), ivs.end());
        size_ = ivs.size();
        root_ = makeInternal(makeLeaf(ivs, 0, ivs.size()/2),
                             makeLeaf(ivs, ivs.size()/2, ivs.size()));
    }

    std::vector<Interval> collect() const {
        std::vector<Interval> res;
        collectNode(root_, res);
        return res;
    }
    static void collectNode(const Node& n, std::vector<Interval>& out) {
        if (n.leaf) {
            for (auto& c : n.children)
                out.emplace_back(c.low, c.high);
        } else {
            for (auto& c : n.children) collectNode(c, out);
        }
    }

public:
    IntervalTree() { root_ = makeLeaf({*(Interval*)nullptr}, 0, 0); root_.maxHigh = -1'000'000'000; }

    void insert(int lo, int hi) {
        if (lo > hi) std::swap(lo, hi);
        ++size_;
        // Rebuild entire tree (simple & correct for small inputs)
        std::vector<Interval> ivs = collect();
        ivs.emplace_back(lo, hi);
        std::sort(ivs.begin(), ivs.end());
        ivs.erase(std::unique(ivs.begin(), ivs.end()), ivs.end());
        size_ = ivs.size();
        if (ivs.empty()) { root_.maxHigh = -1'000'000'000; return; }
        root_ = makeInternal(makeLeaf(ivs, 0, ivs.size()/2),
                             makeLeaf(ivs, ivs.size()/2, ivs.size()));
    }

    void erase(int lo, int hi) {
        if (lo > hi) std::swap(lo, hi);
        std::vector<Interval> ivs = collect();
        auto it = std::find(ivs.begin(), ivs.end(), Interval{lo, hi});
        if (it == ivs.end()) return;
        ivs.erase(it);
        size_ = ivs.size();
        if (ivs.empty()) { root_.maxHigh = -1'000'000'000; return; }
        root_ = makeInternal(makeLeaf(ivs, 0, ivs.size()/2),
                             makeLeaf(ivs, ivs.size()/2, ivs.size()));
    }

    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> res;
        if (root_.maxHigh < pt) return res;
        queryNode(root_, pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }

    bool empty() const { return size_ == 0; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());

    // Basic inserts
    t.insert(16, 21);
    t.insert(5, 9);
    t.insert(12, 15);
    assert(!t.empty());

    // Query point in [12,15]
    auto res = t.query(13);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(12, 15));

    // Query point in [5,9]
    res = t.query(7);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(5, 9));

    // Query overlapping multiple intervals
    t.insert(1, 14);
    res = t.query(10);
    assert(res.size() == 2); // [1,14] and [5,9]
    // Verify both present
    bool found1 = false, found2 = false;
    for (auto& p : res) {
        if (p == std::make_pair(1, 14)) found1 = true;
        if (p == std::make_pair(5, 9)) found2 = true;
    }
    assert(found1 && found2);

    // Touching endpoints: [5,9] and point 9 (inclusive)
    res = t.query(9);
    found2 = false;
    for (auto& p : res) {
        if (p == std::make_pair(5, 9)) found2 = true;
    }
    assert(found2); // endpoint touch counts as overlap

    // Point 10 should match [5,9]? No: 9 < 10. Check point 16 matches [16,21]
    res = t.query(16);
    bool found16 = false;
    for (auto& p : res) {
        if (p == std::make_pair(16, 21)) found16 = true;
    }
    assert(found16);

    // Erase [16,21]
    t.erase(16, 21);
    res = t.query(16);
    for (auto& p : res) {
        assert(!(p.first == 16 && p.second == 21));
    }

    // Erase all remaining
    auto ivs = t.query(1000); // nothing far out
    // Actually let's erase known ones
    t.erase(1, 14);
    t.erase(5, 9);
    t.erase(12, 15);
    // Now tree should effectively be empty (or have nothing overlapping typical points)
    res = t.query(10);
    assert(res.empty());

    // Insert single, then erase, check empty
    t.insert(3, 7);
    res = t.query(5);
    assert(res.size() == 1 && res[0] == std::make_pair(3, 7));
    t.erase(3, 7);
    res = t.query(5);
    assert(res.empty());

    return 0;
}
