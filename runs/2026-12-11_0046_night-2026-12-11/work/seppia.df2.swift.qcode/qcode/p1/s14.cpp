#include <algorithm>
#include <cassert>
#include <vector>

namespace itl {
struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    int center;
    int left = -1;
    std::vector<std::pair<int, std::vector<Interval>>> children;
};

class Tree {
    std::vector<Node> nodes;
    int root;
    static constexpr int NIL = -1;

    int build(std::vector<Interval>& ivs, int l, int r) {
        if (l > r) return NIL;
        int idx = (int)nodes.size();
        nodes.emplace_back();
        // find median by lo
        int mid = (l + r) / 2;
        std::nth_element(ivs.begin() + l, ivs.begin() + mid, ivs.begin() + r + 1,
                         [](const Interval& a, const Interval& b) { return a.lo < b.lo; });
        nodes[idx].center = ivs[mid].lo;

        std::vector<Interval> lefts, rights;
        for (int i = l; i <= r; i++) {
            if (i == mid) continue;
            if (ivs[i].hi < nodes[idx].center) lefts.push_back(ivs[i]);
            else rights.push_back(ivs[i]);
        }
        std::sort(lefts.begin(), lefts.end(), [](const Interval& a, const Interval& b) {
            return a.hi < b.hi;
        });
        std::sort(rights.begin(), rights.end(), [](const Interval& a, const Interval& b) {
            return a.hi < b.hi;
        });

        nodes[idx].left = build(ivs, l, mid - 1);

        // split rights by lo into groups (for simplicity, one group sorted by hi)
        if (!rights.empty())
            nodes[idx].children.push_back({0, std::move(rights)});

        return idx;
    }

    void rebuild() {
        std::vector<Interval> all;
        collect_all(root, all);
        nodes.clear();
        root = build(all, 0, (int)all.size() - 1);
    }

    void collect_all(int u, std::vector<Interval>& out) {
        if (u == NIL) return;
        for (auto& [_, ivs] : nodes[u].children)
            for (auto& iv : ivs) out.push_back(iv);
        // center intervals (those containing center) are stored where?
        // We need to store them. Let me redesign.
        collect_all(nodes[u].left, out);
    }

public:
    // Simpler approach: centered interval tree with vector storage
    std::vector<Interval> intervals;
    struct Node2 {
        int center;
        int left, right;
        std::vector<Interval> containing; // intervals containing center
        std::vector<Interval> left_sorted; // sorted by hi
        std::vector<Interval> right_sorted; // sorted by hi
    };
    std::vector<Node2> nodes2;
    int root2;
    bool empty_tree;

    Tree() : root2(NIL), empty_tree(true) {}

    void insert(Interval iv) {
        intervals.push_back(iv);
        rebuild2();
    }

    void erase(const Interval& iv) {
        auto it = std::find(intervals.begin(), intervals.end(), iv);
        if (it != intervals.end()) intervals.erase(it);
        rebuild2();
    }

    void rebuild2() {
        empty_tree = intervals.empty();
        if (empty_tree) { root2 = NIL; nodes2.clear(); return; }
        nodes2.clear();
        std::vector<Interval> tmp = intervals;
        root2 = build2(tmp, 0, (int)tmp.size() - 1);
    }

    int build2(std::vector<Interval>& ivs, int l, int r) {
        if (l > r) return NIL;
        int idx = (int)nodes2.size();
        nodes2.emplace_back();
        int mid = (l + r) / 2;
        std::nth_element(ivs.begin() + l, ivs.begin() + mid, ivs.begin() + r + 1,
                         [](const Interval& a, const Interval& b) { return a.lo < b.lo; });
        nodes2[idx].center = ivs[mid].lo;

        std::vector<Interval> lefts, rights, cont;
        for (int i = l; i <= r; i++) {
            if (i == mid) continue;
            if (ivs[i].lo <= nodes2[idx].center && ivs[i].hi >= nodes2[idx].center)
                cont.push_back(ivs[i]);
            else if (ivs[i].hi < nodes2[idx].center)
                lefts.push_back(ivs[i]);
            else
                rights.push_back(ivs[i]);
        }
        std::sort(lefts.begin(), lefts.end(), [](const Interval& a, const Interval& b) { return a.hi < b.hi; });
        std::sort(rights.begin(), rights.end(), [](const Interval& a, const Interval& b) { return a.hi < b.hi; });

        nodes2[idx].containing = std::move(cont);
        nodes2[idx].left_sorted = std::move(lefts);
        nodes2[idx].right_sorted = std::move(rights);
        nodes2[idx].left = build2(ivs, l, mid - 1);
        nodes2[idx].right = build2(ivs, mid + 1, r);
        return idx;
    }

    std::vector<Interval> query(int pt) {
        std::vector<Interval> res;
        if (empty_tree) return res;
        query_node(root2, pt, res);
        return res;
    }

    void query_node(int u, int pt, std::vector<Interval>& res) const {
        if (u == NIL) return;
        const auto& nd = nodes2[u];
        // check containing
        for (auto& iv : nd.containing)
            if (iv.lo <= pt && pt <= iv.hi) res.push_back(iv);
        // recurse left
        if (nd.left != NIL && pt < nd.center)
            query_node(nd.left, pt, res);
        else if (nd.left != NIL) {
            // might still have intervals overlapping pt in left subtree
            // only if left subtree's max hi >= pt; we check sorted by hi
            if (!nd.left_sorted.empty() && nd.left_sorted.back().hi >= pt)
                query_node(nd.left, pt, res);
        }
        // recurse right
        if (nd.right != NIL && pt >= nd.center)
            query_node(nd.right, pt, res);
        else if (nd.right != NIL) {
            if (!nd.right_sorted.empty() && nd.right_sorted.back().hi >= pt)
                query_node(nd.right, pt, res);
        }
    }
};
} // namespace itl

int main() {
    itl::Tree t;

    // Empty tree
    assert(t.query(5).empty());

    // Insert and query overlaps
    t.insert({1, 10});
    t.insert({5, 15});
    t.insert({20, 30});
    t.insert({0, 1});
    t.insert({9, 12});

    auto r = t.query(5);
    // [1,10] overlaps 5, [5,15] overlaps 5, [0,1] no, [9,12] no, [20,30] no
    assert(r.size() == 2);

    // Touching endpoints: [1,10] and point 10 -> overlaps
    r = t.query(10);
    // [1,10] yes, [5,15] yes, [9,12] yes
    assert(r.size() == 3);

    // Point outside all
    r = t.query(100);
    assert(r.empty());

    // Erase
    t.erase({5, 15});
    r = t.query(5);
    // [1,10] yes, [9,12] yes (9<=5? no, 9>5). Actually [9,12] doesn't overlap 5.
    // Only [1,10] overlaps 5, and [0,1] doesn't, [9,12] doesn't.
    assert(r.size() == 1);

    r = t.query(10);
    // [1,10] yes (1<=10<=10). [9,12] no wait 9<=10<=12 yes. [0,1] no.
    assert(r.size() == 2);

    // Single interval
    itl::Tree t2;
    t2.insert({3, 7});
    r = t2.query(7);
    assert(r.size() == 1);
    r = t2.query(8);
    assert(r.empty());
    t2.erase({3, 7});
    assert(t2.query(5).empty());

    return 0;
}
