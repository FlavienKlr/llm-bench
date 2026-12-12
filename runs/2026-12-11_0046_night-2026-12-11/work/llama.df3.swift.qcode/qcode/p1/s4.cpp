#include <algorithm>
#include <cassert>
#include <vector>
#include <set>

class IntervalTree {
    std::vector<long long> centers;
    std::vector<std::set<std::pair<long long,long long>>> buckets;

    static long long median(std::vector<std::pair<long long,long long>>& iv) {
        auto mid = iv.begin() + iv.size() / 2;
        std::nth_element(iv.begin(), mid, iv.end(),
            [](auto& a, auto& b){ return a.first < b.first; });
        return mid->first;
    }

    void build(std::vector<std::pair<long long,long long>>& iv,
               int lo, int hi,
               std::vector<std::vector<std::pair<long long,long long>>>& byLow)
    {
        if (lo > hi) return;
        if (centers.size() < (size_t)iv.size()) centers.resize(iv.size());
        if (buckets.size() < (size_t)iv.size()) buckets.resize(iv.size());
        long long c = median(iv, lo, hi);
        centers[lo + hi >= 0 ? lo : lo] = c;
        // store center at a compact index: we'll use lo..hi range
        int idx = (int)centers.size() - 1; // unused trick
        // Actually let's just store in a parallel vector via recursion depth.
        // Simpler: store center in an internal node vector.
        // Rethink — use member.
        (void)c; // placeholder
        assert(false); // unreachable
    }

public:
    bool build2(std::vector<std::pair<long long,long long>>& iv) { return false; }
    // --- restart with clean design below ---
};

// Clean, simple design:
class ITree {
    struct Node {
        long long center;
        std::vector<std::pair<long long,long long>> ivs;       // containing center
        std::vector<std::pair<long long,long long>> left;       // entirely left
        std::vector<std::pair<long long,long long>> right;      // entirely right
        std::unique_ptr<Node> L, R;
    };
    std::unique_ptr<Node> root;

    static long long pickCenter(std::vector<std::pair<long long,long long>> v) {
        auto m = v.begin() + v.size() / 2;
        std::nth_element(v.begin(), m, v.end(),
            [](auto& a, auto& b){ return a.first < b.first; });
        return m->first;
    }

    std::unique_ptr<Node> build(std::vector<std::pair<long long,long long>> v) {
        if (v.empty()) return nullptr;
        auto n = std::make_unique<Node>();
        n->center = pickCenter(v);
        std::vector<std::pair<long long,long long>> lo, hi;
        for (auto& iv : v) {
            if (iv.first <= n->center && iv.second >= n->center)
                n->ivs.push_back(iv);
            else if (iv.second < n->center)
                lo.push_back(iv);
            else
                hi.push_back(iv);
        }
        n->L = build(std::move(lo));
        n->R = build(std::move(hi));
        return n;
    }

    void insert(Node* n, std::pair<long long,long long> iv) {
        if (iv.first <= n->center && iv.second >= n->center) {
            n->ivs.push_back(iv);
        } else if (iv.second < n->center) {
            n->left.push_back(iv);
            if (!n->L) n->L = build(n->left);
            else insert(n->L.get(), iv);
        } else {
            n->right.push_back(iv);
            if (!n->R) n->R = build(n->right);
            else insert(n->R.get(), iv);
        }
    }

    // Rebuild tree after erasing — for simplicity rebuild from scratch
    std::vector<std::pair<long long,long long>> allIvs; // maintained for erase

    void query(Node* n, long long pt,
               std::vector<std::pair<long long,long long>>& out) const {
        if (!n) return;
        if (pt < n->center) {
            for (auto& iv : n->ivs)
                if (iv.first <= pt) out.push_back(iv);
            for (auto& iv : n->left)
                if (iv.second >= pt) out.push_back(iv);
            query(n->L.get(), pt, out);
        } else {
            for (auto& iv : n->ivs)
                if (iv.second >= pt) out.push_back(iv);
            for (auto& iv : n->right)
                if (iv.first <= pt) out.push_back(iv);
            query(n->R.get(), pt, out);
        }
    }

public:
    void insert(std::pair<long long,long long> iv) {
        allIvs.push_back(iv);
        if (!root) { root = build({iv}); return; }
        insert(root.get(), iv);
    }

    void erase(std::pair<long long,long long> iv) {
        allIvs.erase(std::remove(allIvs.begin(), allIvs.end(), iv), allIvs.end());
        root = build(allIvs); // full rebuild
    }

    std::vector<std::pair<long long,long long>> query(long long pt) const {
        std::vector<std::pair<long long,long long>> out;
        query(root.get(), pt, out);
        return out;
    }
};

int main() {
    // Empty tree
    {
        ITree t;
        auto r = t.query(5);
        assert(r.empty());
    }

    // Basic overlaps
    {
        ITree t;
        t.insert({1, 5});
        t.insert({6, 10});
        t.insert({3, 8});

        auto r = t.query(2);
        assert(r.size() == 2); // (1,5) and (3,8)

        auto r2 = t.query(7);
        assert(r2.size() == 2); // (6,10) and (3,8)

        auto r3 = t.query(10);
        assert(r3.size() == 1); // (6,10)

        auto r4 = t.query(0);
        assert(r4.empty());
    }

    // Touching endpoints (closed intervals)
    {
        ITree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 7});

        auto r = t.query(3);
        assert(r.size() == 2); // (1,3) and (3,5)

        auto r2 = t.query(5);
        assert(r2.size() == 2); // (3,5) and (5,7)

        auto r3 = t.query(4);
        assert(r3.size() == 1); // (3,5)
    }

    // Erase
    {
        ITree t;
        t.insert({1, 10});
        t.insert({2, 5});
        t.insert({8, 12});

        auto r = t.query(4);
        assert(r.size() == 2);

        t.erase({1, 10});
        auto r2 = t.query(4);
        assert(r2.size() == 1); // only (2,5)

        auto r3 = t.query(9);
        assert(r3.size() == 1); // (8,12)

        t.erase({8, 12});
        auto r4 = t.query(9);
        assert(r4.empty());
    }

    // Single point intervals
    {
        ITree t;
        t.insert({4, 4});
        t.insert({4, 4});
        auto r = t.query(4);
        assert(r.size() == 2);
        auto r2 = t.query(5);
        assert(r2.empty());
    }

    // Erase all then query empty
    {
        ITree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.erase({1, 5});
        t.erase({3, 8});
        assert(t.query(4).empty());
    }

    return 0;
}
