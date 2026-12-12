// Interval tree: an augmented BST supporting insert, erase and point-overlap queries.
// C++17, self-contained.  Intervals are inclusive: [lo, hi] contains p iff lo <= p <= hi.
#include <algorithm>
#include <cassert>
#include <iostream>
#include <random>
#include <string>
#include <vector>

struct Interval {
    int lo = 0, hi = -1;
    Interval() = default;
    Interval(int l, int h) : lo(l), hi(h) {}
    bool valid() const { return lo <= hi; }
    bool contains(int p) const { return lo <= p && p <= hi; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    std::string str() const { return "[" + std::to_string(lo) + "," + std::to_string(hi) + "]"; }
};

static bool ivLess(const Interval& a, const Interval& b) {
    return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;                    // greatest hi stored in this subtree
        int size;                     // number of intervals in this subtree
        Node *left = nullptr, *right = nullptr;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi), size(1) {}
    };
    Node* root_ = nullptr;

    static int cmp(const Interval& a, const Interval& b) {  // key = (lo, hi)
        if (a.lo != b.lo) return a.lo < b.lo ? -1 : 1;
        if (a.hi != b.hi) return a.hi < b.hi ? -1 : 1;
        return 0;
    }
    static void pull(Node* n) {
        n->maxHi = n->iv.hi;
        n->size = 1;
        for (Node* c : {n->left, n->right})
            if (c) { n->maxHi = std::max(n->maxHi, c->maxHi); n->size += c->size; }
    }
    static Node* find(Node* n, const Interval& iv) {
        while (n) {
            int c = cmp(iv, n->iv);
            if (c == 0) return n;
            n = (c < 0) ? n->left : n->right;
        }
        return nullptr;
    }
    Node* ins(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        int c = cmp(iv, n->iv);
        if (c < 0)      n->left  = ins(n->left, iv);
        else if (c > 0) n->right = ins(n->right, iv);
        pull(n);
        return n;
    }
    Node* del(Node* n, const Interval& iv) {
        int c = cmp(iv, n->iv);
        if (c < 0)      n->left  = del(n->left, iv);
        else if (c > 0) n->right = del(n->right, iv);
        else {
            if (!n->left)  { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left;  delete n; return l; }
            Node* s = n->right;
            while (s->left) s = s->left;   // in-order successor replaces n
            n->iv = s->iv;
            n->right = del(n->right, s->iv);
        }
        pull(n);
        return n;
    }
    void collect(const Node* n, int p, std::vector<Interval>& out) const {
        if (!n || n->maxHi < p) return;    // nothing in this subtree can reach p
        if (n->iv.contains(p)) out.push_back(n->iv);
        if (n->left) collect(n->left, p, out);
        if (n->iv.lo <= p && n->right) collect(n->right, p, out);  // keys only grow
    }
    static void destroy(Node* n) { if (n) { destroy(n->left); destroy(n->right); delete n; } }

public:
    IntervalTree() = default;
    ~IntervalTree() { clear(); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool insert(const Interval& iv) {
        if (!iv.valid() || find(root_, iv)) return false;
        root_ = ins(root_, iv);
        return true;
    }
    bool erase(const Interval& iv) {
        if (!find(root_, iv)) return false;
        root_ = del(root_, iv);
        return true;
    }
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end(), ivLess);
        return out;
    }
    int size() const { return root_ ? root_->size : 0; }
    bool empty() const { return size() == 0; }
    void clear() { destroy(root_); root_ = nullptr; }
};

int main() {
    // --- empty tree ---
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(-1000).empty() && t.query(1000).empty());
    assert(!t.erase(Interval(1, 1)));
    assert(!t.insert(Interval(4, 2)));          // lo > hi is rejected
    assert(t.empty());

    // --- overlaps, including intervals that only touch a point as an endpoint ---
    assert(t.insert(Interval(1, 3)));
    assert(t.insert(Interval(3, 5)));
    assert(t.insert(Interval(-4, -1)));
    assert(t.insert(Interval(0, 0)));
    assert(!t.insert(Interval(1, 3)));          // exact duplicate refused
    assert(t.size() == 4);

    std::vector<Interval> got = t.query(3);
    assert(got.size() == 2 && got[0] == Interval(1, 3) && got[1] == Interval(3, 5));
    assert(got[0].str() == "[1,3]" && got[1].str() == "[3,5]");
    assert(t.query(-4) == std::vector<Interval>({Interval(-4, -1)}));
    assert(t.query(0)  == std::vector<Interval>({Interval(0, 0)}));
    assert(t.query(2)  == std::vector<Interval>({Interval(1, 3)}));
    assert(t.query(4)  == std::vector<Interval>({Interval(3, 5)}));
    assert(t.query(-5).empty() && t.query(6).empty());

    // --- erase ---
    assert(t.erase(Interval(3, 5)));
    assert(t.size() == 3);
    assert(t.query(3) == std::vector<Interval>({Interval(1, 3)}));
    assert(!t.erase(Interval(3, 5)));           // already gone
    assert(!t.erase(Interval(7, 9)));           // never inserted
    for (Interval iv : {Interval(1, 3), Interval(-4, -1), Interval(0, 0)})
        assert(t.erase(iv));
    assert(t.empty() && t.query(3).empty());

    // --- randomized stress test against brute force ---
    std::vector<Interval> live;
    std::mt19937 rng(2024);
    for (const Interval& iv : {Interval(0, 10), Interval(5, 6), Interval(1, 2), Interval(8, 20),
                               Interval(7, 7),  Interval(2, 12), Interval(15, 16), Interval(20, 30)}) {
        assert(t.insert(iv));
        live.push_back(iv);
    }
    for (int step = 0; step < 300; ++step) {
        if (!live.empty() && step % 2 == 0) {
            size_t k = std::uniform_int_distribution<size_t>(0, live.size() - 1)(rng);
            assert(t.erase(live[k]));
            live.erase(live.begin() + static_cast<long>(k));
        } else {
            int lo = static_cast<int>(rng() % 25) - 10;
            Interval cand(lo, lo + static_cast<int>(rng() % 8));
            if (std::find(live.begin(), live.end(), cand) != live.end()) {
                assert(!t.insert(cand));
            } else {
                assert(t.insert(cand));
                live.push_back(cand);
            }
        }
        int p = static_cast<int>(rng() % 35) - 12;
        std::vector<Interval> want;
        for (const Interval& x : live) if (x.contains(p)) want.push_back(x);
        std::sort(want.begin(), want.end(), ivLess);
        assert(t.query(p) == want);
        assert(t.size() == static_cast<int>(live.size()));
    }

    t.clear();
    assert(t.empty() && t.query(0).empty());
    std::cout << "All tests passed.\n";
    return 0;
}
