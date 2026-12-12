// Interval tree: BST on (lo,hi) augmented with subtree min(lo) / max(hi).
// Supports insert, erase (one occurrence) and query(p) -> all [lo,hi] with lo<=p<=hi.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <limits>
#include <vector>

struct Interval {
    int lo, hi;  // inclusive [lo, hi]
};

inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}
inline bool operator<(const Interval& a, const Interval& b) {  // total order on keys
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}
inline bool hits(const Interval& a, int p) { return a.lo <= p && p <= a.hi; }

class IntervalTree {
public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { destroy(root_); }

    void insert(Interval iv) { root_ = insertRec(root_, iv); ++size_; }

    bool erase(const Interval& iv) {  // removes one copy; false if not present
        bool removed = false;
        root_ = eraseRec(root_, iv, removed);
        if (removed) --size_;
        return removed;
    }

    std::vector<Interval> query(int p) const {  // sorted, duplicates included
        std::vector<Interval> out;
        queryRec(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }
    void clear() { destroy(root_); root_ = nullptr; size_ = 0; }

private:
    struct Node {
        Interval iv;
        int maxHi, minLo;
        Node *l, *r;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi), minLo(i.lo), l(nullptr), r(nullptr) {}
    };
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static int maxHiOf(const Node* n) { return n ? n->maxHi : std::numeric_limits<int>::min(); }
    static int minLoOf(const Node* n) { return n ? n->minLo : std::numeric_limits<int>::max(); }
    static void refresh(Node* n) {
        n->maxHi = std::max({n->iv.hi, maxHiOf(n->l), maxHiOf(n->r)});
        n->minLo = std::min({n->iv.lo, minLoOf(n->l), minLoOf(n->r)});
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->l); destroy(n->r); delete n;
    }
    Node* insertRec(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->l = insertRec(n->l, iv);
        else n->r = insertRec(n->r, iv);  // duplicates go right
        refresh(n);
        return n;
    }
    static Node* eraseMinRec(Node* n) {
        if (!n->l) { Node* r = n->r; delete n; return r; }
        n->l = eraseMinRec(n->l);
        refresh(n);
        return n;
    }
    Node* eraseRec(Node* n, const Interval& iv, bool& removed) {
        if (!n) return nullptr;
        if (iv < n->iv) n->l = eraseRec(n->l, iv, removed);
        else if (n->iv < iv) n->r = eraseRec(n->r, iv, removed);
        else {
            removed = true;
            if (!n->l) { Node* r = n->r; delete n; return r; }
            if (!n->r) { Node* r = n->l; delete n; return r; }
            Node* s = n->r;                      // successor takes this node's key,
            while (s->l) s = s->l;               // then is deleted from the right subtree
            n->iv = s->iv;
            n->r = eraseMinRec(n->r);
        }
        refresh(n);
        return n;
    }
    void queryRec(const Node* n, int p, std::vector<Interval>& out) const {
        if (!n) return;
        if (n->maxHi < p || n->minLo > p) return;  // no interval of the subtree reaches p
        if (hits(n->iv, p)) out.push_back(n->iv);
        if (n->iv.lo > p) { queryRec(n->l, p, out); return; }  // right side has lo >= n->iv.lo > p
        queryRec(n->l, p, out);
        queryRec(n->r, p, out);
    }
};

int main() {
    {   // empty tree
        IntervalTree t;
        assert(t.empty() && t.size() == 0);
        assert(t.query(-100).empty() && t.query(0).empty() && t.query(100).empty());
        assert(!t.erase({5, 9}));
        t.insert({1, 2});
        assert(t.size() == 1 && t.query(2) == std::vector<Interval>{{1, 2}});
        t.clear();
        assert(t.empty() && t.query(1).empty() && t.query(2).empty());
    }
    {   // overlaps, touching endpoints, gaps
        IntervalTree t;
        const std::vector<Interval> data = {{1, 4}, {3, 6}, {5, 8}, {7, 9}, {10, 12}, {2, 2}};
        for (const Interval& iv : data) t.insert(iv);
        assert(t.size() == data.size() && !t.empty());
        assert(t.query(1) == std::vector<Interval>{{1, 4}});           // touching lo
        assert(t.query(4) == std::vector<Interval>{{1, 4}, {3, 6}});   // touching hi
        assert(t.query(5) == std::vector<Interval>{{3, 6}, {5, 8}});
        assert(t.query(8) == std::vector<Interval>{{5, 8}, {7, 9}});
        assert(t.query(9) == std::vector<Interval>{{7, 9}});
        assert(t.query(2) == std::vector<Interval>{{1, 4}, {2, 2}});   // zero-length interval
        assert(t.query(3) == std::vector<Interval>{{1, 4}, {3, 6}});
        assert(t.query(0).empty() && t.query(13).empty());             // just outside
        IntervalTree g;
        g.insert({1, 3}); g.insert({5, 7});
        assert(g.query(4).empty());                                     // gap between intervals
        assert(g.query(3) == std::vector<Interval>{{1, 3}});
        assert(g.query(5) == std::vector<Interval>{{5, 7}});
    }
    {   // duplicates, leaves, nodes with two children
        IntervalTree t;
        for (Interval iv : {{1, 4}, {1, 4}, {3, 6}, {10, 12}}) t.insert(iv);
        assert(t.size() == 4);
        assert(t.query(3) == std::vector<Interval>{{1, 4}, {1, 4}, {3, 6}});
        assert(t.erase({1, 4}) && t.size() == 3);
        assert(t.query(3) == std::vector<Interval>{{1, 4}, {3, 6}});
        assert(t.erase({1, 4}) && !t.erase({1, 4}) && t.size() == 2);
        assert(!t.erase({99, 99}));
        assert(t.erase({10, 12}) && t.size() == 1);                     // leaf removal
        assert(t.query(11).empty() && t.query(3) == std::vector<Interval>{{3, 6}});
        IntervalTree big;
        for (int i = 0; i < 20; ++i) big.insert({i, i + 5});
        assert(big.size() == 20);
        for (int i = 0; i < 20; i += 2) assert(big.erase({i, i + 5}));
        assert(big.size() == 10);
        for (int p = -1; p <= 26; ++p) {
            std::vector<Interval> want;
            for (int i = 1; i < 20; i += 2)
                if (hits({i, i + 5}, p)) want.push_back({i, i + 5});
            assert(big.query(p) == want);
        }
    }
    {   // randomized cross-check against brute force
        IntervalTree t;
        std::vector<Interval> all;
        unsigned seed = 20240607u;
        auto rnd = [&seed]() { seed = seed * 1664525u + 1013904223u; return (seed >> 16) & 0xFFFFu; };
        for (int i = 0; i < 300; ++i) {
            Interval iv{int(rnd() % 60), 0};
            iv.hi = iv.lo + int(rnd() % 12);
            all.push_back(iv);
            t.insert(iv);
        }
        assert(t.size() == all.size());
        for (int p = -2; p <= 75; ++p) {
            std::vector<Interval> want;
            for (const Interval& iv : all) if (hits(iv, p)) want.push_back(iv);
            std::sort(want.begin(), want.end());
            assert(t.query(p) == want);
        }
        std::vector<bool> gone(all.size(), false);
        for (int i = 0; i < 200; ++i) {
            std::size_t k = rnd() % all.size();
            if (gone[k]) { assert(!t.erase(all[k])); continue; }
            gone[k] = true;
            assert(t.erase(all[k]));
        }
        std::vector<Interval> keep;
        for (std::size_t i = 0; i < all.size(); ++i) if (!gone[i]) keep.push_back(all[i]);
        std::sort(keep.begin(), keep.end());
        assert(t.size() == keep.size());
        for (int p = -2; p <= 75; ++p) {
            std::vector<Interval> want;
            for (const Interval& iv : keep) if (hits(iv, p)) want.push_back(iv);
            assert(t.query(p) == want);
        }
    }
    std::cout << "all tests passed\n";
    return 0;
}
