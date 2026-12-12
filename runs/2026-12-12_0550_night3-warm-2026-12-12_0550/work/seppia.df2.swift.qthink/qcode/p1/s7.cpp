#include <cassert>
#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

// Centered interval tree: stores [low, high] intervals.
struct IntervalTree {
    using Iv = std::pair<int, int>; // (low, high), low <= high

    struct Node {
        int lo, hi, center;
        std::vector<Iv> at;                       // intervals containing center, sorted
        std::unique_ptr<Node> left, right;        // high < center  |  low > center
        Node(int a, int b) : lo(a), hi(b), center(a + (b - a) / 2) {}
        bool empty() const {
            return at.empty() && !left && !right;
        }
    };

    std::unique_ptr<Node> root;
    int loBound = 0, hiBound = 0;
    bool built = false;
    std::vector<Iv> all; // used only to rebuild when bounds are exceeded

    void insert(int l, int h) {
        assert(l <= h);
        if (!built) { loBound = l; hiBound = h; built = true; }
        else if (l < loBound || h > hiBound) { // expand bounds and rebuild
            loBound = std::min(loBound, l);
            hiBound = std::max(hiBound, h);
            for (auto& iv : all) insertNoRebuild(iv.first, iv.second);
            all.clear();
            built = false;
            insert(l, h);
            return;
        }
        insertNoRebuild(l, h);
        all.emplace_back(l, h);
    }

    bool erase(int l, int h) {
        assert(l <= h);
        return eraseRec(root, {l, h});
    }

    // All stored intervals overlapping the single point p (touching counts).
    std::vector<Iv> queryPoint(int p) const {
        std::vector<Iv> out;
        queryRec(root, p, out);
        return out;
    }

private:
    void insertNoRebuild(int l, int h) { insertRec(root, {l, h}, loBound, hiBound); }

    static void insertRec(std::unique_ptr<Node>& n, Iv iv, int a, int b) {
        assert(a <= b && a <= iv.first && iv.second <= b);
        if (!n) n = std::make_unique<Node>(a, b);
        if (iv.first <= n->center && n->center <= iv.second) {
            auto pos = std::lower_bound(n->at.begin(), n->at.end(), iv);
            n->at.insert(pos, iv);
        } else if (iv.second < n->center) {
            insertRec(n->left, iv, a, n->center - 1);
        } else {
            insertRec(n->right, iv, n->center + 1, b);
        }
    }

    static bool eraseRec(std::unique_ptr<Node>& n, Iv iv) {
        if (!n) return false;
        auto pos = std::lower_bound(n->at.begin(), n->at.end(), iv);
        if (pos != n->at.end() && *pos == iv) {
            n->at.erase(pos);
        } else if (iv.second < n->center) {
            if (!eraseRec(n->left, iv)) return false;
        } else if (!eraseRec(n->right, iv)) return false;
        if (n->left && n->left->empty()) n->left.reset();
        if (n->right && n->right->empty()) n->right.reset();
        return true;
    }

    static void queryRec(const std::unique_ptr<Node>& n, int p, std::vector<Iv>& out) const {
        if (!n) return;
        if (p < n->center) {
            for (const auto& iv : n->at)
                if (iv.first <= p && p <= iv.second) out.push_back(iv);
            queryRec(n->left, p, out);
        } else if (p == n->center) {
            out.insert(out.end(), n->at.begin(), n->at.end());
        } else {
            for (const auto& iv : n->at)
                if (iv.first <= p && p <= iv.second) out.push_back(iv);
            queryRec(n->right, p, out);
        }
    }
};

int main() {
    IntervalTree t;

    // Empty tree.
    assert(t.queryPoint(0).empty());
    assert(!t.erase(1, 5));
    assert(t.erase(0, 0) == false);

    // Basic overlaps and touching endpoints.
    t.insert(1, 3);
    t.insert(3, 5);
    t.insert(10, 12);
    t.insert(2, 2);

    auto q = t.queryPoint(3);
    std::sort(q.begin(), q.end());
    assert((q == std::vector<IntervalTree::Iv>{{1,3},{2,2},{3,5}}));

    assert(t.queryPoint(0).empty());
    assert(t.queryPoint(20).empty());

    auto q2 = t.queryPoint(11);
    assert(q2.size() == 1 && q2[0] == IntervalTree::Iv{10, 12});

    // Duplicate intervals.
    t.insert(4, 6);
    t.insert(4, 6);
    assert(t.queryPoint(5).size() == 2);

    // Erase removes exactly one copy, queries stay correct.
    assert(t.erase(4, 6));
    assert(t.queryPoint(5).size() == 1);
    assert(!t.erase(4, 6));

    // Erase everything, verify empty.
    assert(t.erase(1, 3) && t.erase(3, 5) && t.erase(10, 12) && t.erase(2, 2));
    assert(t.queryPoint(3).empty());

    // Rebuild path: insert wide values forcing bound expansion.
    IntervalTree u;
    for (int i = 0; i < 50; ++i) u.insert(i, i + 5);
    assert(u.queryPoint(49).size() == 6);
    u.insert(-100, 1000);
    assert(u.queryPoint(0).size() == 8); // -100..1000 plus 0..5 .. 4..9 style hits
    assert(u.queryPoint(2000).empty());
    assert(u.erase(0, 5));
    assert(u.queryPoint(0).size() == 7);

    return 0;
}
