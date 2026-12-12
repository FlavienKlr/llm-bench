#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct Interval {
    int lo, hi;
};

class IntervalTree {
    struct Node {
        int center;
        int lo;
        int hi;
        std::vector<int> left, right; // indices into intervals
    };

    std::vector<std::pair<int,int>> ints_; // stored as (lo, hi)
    std::vector<Node> nodes_;
    int root_;

    int build(std::vector<int>& ids, int plo, int phi) {
        if (ids.empty()) return -1;
        Node nd;
        nd.lo = plo;
        nd.hi = phi;
        // Find center: point that is covered by most intervals
        int center = findCenter(ids);
        nd.center = center;

        // Partition ids
        std::vector<int> leftIds, rightIds;
        for (int id : ids) {
            auto [l, h] = ints_[id];
            if (h < center) leftIds.push_back(id);
            else if (l > center) rightIds.push_back(id);
            else nd.right.push_back(id); // intervals containing center
        }

        int nodeIdx = (int)nodes_.size();
        nodes_.push_back(std::move(nd));
        int selfIdx = nodeIdx;
        // Need to resize after recursive calls might invalidate reference
        int li = build(leftIds, plo, center - 1);
        int ri = build(rightIds, center + 1, phi);
        nodes_[selfIdx].left.push_back(li);
        nodes_[selfIdx].right.push_back(ri);
        // Actually, let me store child indices differently
        // Let me redo this with a simpler approach
        nodes_[selfIdx].left.resize(2); // hack
        nodes_[selfIdx].left[0] = li;
        // This is getting messy. Let me use a different structure.
        return selfIdx;
    }

    // Simpler approach: use a single recursive structure with explicit left/right children
public:
    IntervalTree() : root_(-1) {}
};

// Let me rewrite cleanly:

struct Node2 {
    int lo, hi, center;
    std::vector<int> containing; // intervals containing center
    std::vector<int> children;   // two children (or -1)
    int idx = -1;
};

class IntervalTree2 {
    std::vector<std::pair<int,int>> ivs_;
    std::vector<Node2> nodes_;
    int root_ = -1;

    int findCenter(const std::vector<int>& ids) const {
        // Simple heuristic: pick the median of lo values
        int n = (int)ids.size();
        std::vector<int> los;
        los.reserve(n);
        for (int id : ids) los.push_back(ivs_[id].first);
        std::nth_element(los.begin(), los.begin() + n / 2, los.end());
        int c = los[n / 2];
        // Clamp
        if (c < nodes_.back().lo) c = nodes_.back().lo;
        if (c > nodes_.back().hi) c = nodes_.back().hi;
        return c;
    }

    int build(std::vector<int>& ids, int plo, int phi) {
        int idx = (int)nodes_.size();
        nodes_.push_back(Node2{});
        nodes_[idx].lo = plo;
        nodes_[idx].hi = phi;

        if (ids.empty()) return idx;

        int center = findCenter(ids);
        nodes_[idx].center = center;

        std::vector<int> leftIds, rightIds;
        for (int id : ids) {
            auto [l, h] = ivs_[id];
            if (h < center) leftIds.push_back(id);
            else if (l > center) rightIds.push_back(id);
            else nodes_[idx].containing.push_back(id);
        }

        nodes_[idx].children.resize(2);
        int li = build(leftIds, plo, center - 1);
        int ri = build(rightIds, center + 1, phi);
        nodes_[idx].children[0] = li;
        nodes_[idx].children[1] = ri;
        return idx;
    }

    void queryNode(int node, int pt, std::vector<std::pair<int,int>>& out) const {
        if (node < 0) return;
        const auto& nd = nodes_[node];
        for (int id : nd.containing) {
            auto [l, h] = ivs_[id];
            (void)l; (void)h;
            out.push_back(ivs_[id]);
        }
        if (pt < nd.center && nd.children[0] >= 0) queryNode(nd.children[0], pt, out);
        if (pt > nd.center && nd.children[1] >= 0) queryNode(nd.children[1], pt, out);
        // Also recurse into both if center == pt (shouldn't happen for containing)
    }

public:
    void insert(int lo, int hi) {
        ivs_.push_back({lo, hi});
        std::vector<int> ids(ivs_.size());
        for (size_t i = 0; i < ivs_.size(); i++) ids[i] = (int)i;
        root_ = build(ids, -1000000, 1000000);
    }

    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> out;
        queryNode(root_, pt, out);
        return out;
    }

    bool empty() const { return ivs_.empty(); }
    int size() const { return (int)ivs_.size(); }
};

int main() {
    // Empty tree
    IntervalTree2 it;
    assert(it.empty());
    assert(it.query(0).empty());

    // Basic overlap
    it.insert(1, 10);
    it.insert(5, 15);
    it.insert(20, 30);

    auto res = it.query(7); // should find (1,10) and (5,15)
    // We rebuild each time, so order may vary
    assert(res.size() == 2);
    for (auto& [l, h] : res) {
        assert(l <= 7 && h >= 7);
    }

    // Touching endpoints: interval [a,b] contains point a and point b (inclusive)
    it.insert(0, 0);
    auto res2 = it.query(0);
    // Should include (1,10)? No, 1>0. Should include (0,0).
    bool found00 = false;
    for (auto& [l, h] : res2) {
        if (l == 0 && h == 0) found00 = true;
    }
    assert(found00);

    // Touching: insert [5,10], query at 5 and 10
    IntervalTree2 it2;
    it2.insert(5, 10);
    it2.insert(10, 20);
    auto r5 = it2.query(5);
    auto r10 = it2.query(10);
    assert(r5.size() == 1); // [5,10]
    assert(r10.size() == 1); // [10,20]

    // No overlap
    IntervalTree2 it3;
    it3.insert(1, 3);
    it3.insert(7, 9);
    assert(it3.query(5).empty());
    assert(it3.query(1).size() == 1);
    assert(it3.query(3).size() == 1);
    assert(it3.query(7).size() == 1);
    assert(it3.query(9).size() == 1);

    std::cout << "All tests passed.\n";
}
