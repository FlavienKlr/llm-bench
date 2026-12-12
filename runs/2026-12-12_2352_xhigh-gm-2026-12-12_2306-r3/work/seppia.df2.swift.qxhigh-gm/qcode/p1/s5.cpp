// Interval tree over closed integer intervals [lo, hi].
// insert / erase / query(p) where query returns every stored interval that
// overlaps the point p, i.e. iv.lo <= p && p <= iv.hi (touching endpoints
// count as overlapping). Each node caches the max hi of its subtree, so a
// subtree whose max hi is < p is pruned; the surviving walk is a pruned
// in-order walk, O(log n + k) when balanced, and results come out sorted.
#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <vector>

class IntervalTree {
public:
    struct Interval { int lo, hi; };

    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) { assert(lo <= hi); root_ = ins(root_, lo, hi); ++size_; }
    bool erase(int lo, int hi) { const bool ok = del(root_, lo, hi); if (ok) --size_; return ok; }
    std::vector<Interval> query(int p) const { std::vector<Interval> out; collect(root_, p, out); return out; }
    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

private:
    struct Node {
        int lo, hi, cnt, mx;                       // cnt = duplicates, mx = max hi below
        Node *l, *r;
        Node(int a, int b) : lo(a), hi(b), cnt(1), mx(b), l(nullptr), r(nullptr) {}
    };
    Node *root_ = nullptr;
    int size_ = 0;

    static int cmp(int a1, int a2, int b1, int b2) {
        if (a1 != b1) return a1 < b1 ? -1 : 1;
        if (a2 != b2) return a2 < b2 ? -1 : 1;
        return 0;
    }
    static int mxOf(const Node* n) { return n ? n->mx : INT_MIN; }
    static void refresh(Node* n) {
        if (n) n->mx = std::max(n->hi, std::max(mxOf(n->l), mxOf(n->r)));
    }
    static Node* ins(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        const int c = cmp(lo, hi, n->lo, n->hi);
        if (c < 0) n->l = ins(n->l, lo, hi);
        else if (c > 0) n->r = ins(n->r, lo, hi);
        else ++n->cnt;
        refresh(n);
        return n;
    }
    static bool del(Node*& n, int lo, int hi) {   // removes one occurrence
        if (!n) return false;
        const int c = cmp(lo, hi, n->lo, n->hi);
        if (c != 0) {
            bool ok = false;
            if (c < 0) ok = del(n->l, lo, hi); else ok = del(n->r, lo, hi);
            refresh(n);
            return ok;
        }
        if (n->cnt > 1) { --n->cnt; refresh(n); return true; }
        Node* dead = n;
        if (!n->l) n = n->r;
        else if (!n->r) n = n->l;
        else {                                    // two children: pull up successor
            Node* s = n->r;
            while (s->l) s = s->l;
            const int slo = s->lo, shi = s->hi, scnt = s->cnt;
            del(n->r, slo, shi);
            n->lo = slo; n->hi = shi; n->cnt = scnt;
        }
        delete dead;
        refresh(n);
        return true;
    }
    static void collect(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->mx < p) return;              // whole subtree ends before p
        if (n->lo > p) { collect(n->l, p, out); return; }
        collect(n->l, p, out);
        if (n->hi >= p) for (int i = 0; i < n->cnt; ++i) out.push_back({n->lo, n->hi});
        collect(n->r, p, out);
    }
    static void destroy(Node* n) { if (n) { destroy(n->l); destroy(n->r); delete n; } }
};

using IV = IntervalTree::Interval;

int main() {
    IntervalTree t;                                       // empty tree
    assert(t.empty() && t.size() == 0);
    assert(t.query(-3).empty() && t.query(42).empty());
    assert(!t.erase(1, 2));

    t.insert(1, 5); t.insert(2, 3); t.insert(6, 8); t.insert(10, 12);
    assert(t.size() == 4);
    assert(t.query(0).empty());
    assert(t.query(9).empty());
    assert(t.query(1) == std::vector<IV>{{1, 5}});
    assert(t.query(3) == (std::vector<IV>{{1, 5}, {2, 3}}));
    assert(t.query(5) == (std::vector<IV>{{1, 5}, {2, 3}}));   // hi endpoint
    assert(t.query(6) == (std::vector<IV>{{6, 8}}));            // lo endpoint
    assert(t.query(12) == std::vector<IV>{{10, 12}});

    t.insert(4, 7);                                       // touching endpoints
    assert(t.query(4) == (std::vector<IV>{{1, 5}, {4, 7}}));
    assert(t.query(7) == (std::vector<IV>{{4, 7}, {6, 8}}));
    assert(t.query(8) == std::vector<IV>{{6, 8}});
    assert(t.query(3) == (std::vector<IV>{{1, 5}, {2, 3}}));

    t.insert(2, 4); t.insert(2, 4);                       // duplicates
    assert(t.size() == 6);
    assert(t.query(3) == (std::vector<IV>{{1, 5}, {2, 3}, {2, 4}, {2, 4}}));

    assert(t.erase(2, 3));                                // erase one copy
    assert(t.query(3) == (std::vector<IV>{{1, 5}, {2, 4}, {2, 4}}));
    assert(!t.erase(2, 3) && !t.erase(5, 5));
    for (IV iv : {IV{1, 5}, IV{2, 4}, IV{2, 4}, IV{4, 7}, IV{6, 8}, IV{10, 12}})
        assert(t.erase(iv.lo, iv.hi));
    assert(t.empty() && t.size() == 0 && t.query(5).empty());

    // Differential test against brute force (deterministic pseudo-random).
    IntervalTree r;
    std::vector<IV> ref;
    unsigned st = 12345u;
    auto nx = [&]() { st = st * 1664525u + 1013904223u; return (st >> 8) % 1000u; };
    for (int i = 0; i < 40; ++i) {
        const int lo = int(nx() % 30u), hi = lo + int(nx() % 8u);
        r.insert(lo, hi); ref.push_back({lo, hi});
    }
    for (int step = 0; step < 80; ++step) {
        const int p = int(nx() % 35u);
        if (nx() % 2u == 0u) {
            if (!ref.empty()) {
                const auto j = nx() % ref.size();
                if (r.erase(ref[j].lo, ref[j].hi))
                    ref.erase(ref.begin() + static_cast<std::ptrdiff_t>(j));
            }
        } else {
            std::vector<IV> want;
            for (const IV& iv : ref) if (iv.lo <= p && p <= iv.hi) want.push_back(iv);
            std::stable_sort(want.begin(), want.end(), [](const IV& a, const IV& b) {
                return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi; });
            assert(r.query(p) == want);
        }
    }
    while (!ref.empty()) { r.erase(ref.back().lo, ref.back().hi); ref.pop_back(); }
    assert(r.empty() && r.query(17).empty());
    return 0;
}
