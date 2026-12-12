#include <algorithm>
#include <cassert>
#include <climits>
#include <utility>
#include <vector>

namespace {

struct Node {
    int lo, hi;        // interval [lo, hi]
    int cnt;           // how many copies of this exact interval
    int maxhi;         // max hi stored in this subtree (augmentation)
    Node *l, *r;
    explicit Node(int l, int h) : lo(l), hi(h), cnt(1), maxhi(h), l(nullptr), r(nullptr) {}
};

inline bool pairLess(int a1, int a2, int b1, int b2) {
    return a1 < b1 || (a1 == b1 && a2 < b2);
}

inline void pull(Node* t) {
    t->maxhi = t->hi;
    if (t->l) t->maxhi = std::max(t->maxhi, t->l->maxhi);
    if (t->r) t->maxhi = std::max(t->maxhi, t->r->maxhi);
}

}  // namespace

// Interval tree over (lo, hi) pairs (multiset semantics: duplicate intervals
// are counted, not stored as separate nodes). All intervals overlapping a
// point p (inclusive: lo <= p <= hi) can be retrieved by query().
class IntervalTree {
public:
    ~IntervalTree() { destroy(root); }
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root = ins(root, lo, hi);
    }

    // Returns true if an occurrence was removed.
    bool erase(int lo, int hi) {
        assert(lo <= hi);
        if (!find(root, lo, hi)) return false;
        root = del(root, lo, hi);
        return true;
    }

    std::vector<std::pair<int, int>> query(int p) const {
        std::vector<std::pair<int, int>> out;
        collect(root, p, out);
        return out;
    }

    bool empty() const { return root == nullptr; }

private:
    Node* root = nullptr;

    static Node* ins(Node* t, int lo, int hi) {
        if (!t) return new Node(lo, hi);
        if (pairLess(lo, hi, t->lo, t->hi)) t->l = ins(t->l, lo, hi);
        else if (pairLess(t->lo, t->hi, lo, hi)) t->r = ins(t->r, lo, hi);
        else ++t->cnt;
        pull(t);
        return t;
    }

    static bool find(const Node* t, int lo, int hi) {
        while (t) {
            if (pairLess(lo, hi, t->lo, t->hi)) t = t->l;
            else if (pairLess(t->lo, t->hi, lo, hi)) t = t->r;
            else return true;
        }
        return false;
    }

    static Node* del(Node* t, int lo, int hi) {
        if (!t) return nullptr;
        if (pairLess(lo, hi, t->lo, t->hi)) {
            t->l = del(t->l, lo, hi);
        } else if (pairLess(t->lo, t->hi, lo, hi)) {
            t->r = del(t->r, lo, hi);
        } else if (t->cnt > 1) {
            --t->cnt;
        } else if (!t->l || !t->r) {
            Node* keep = t->l ? t->l : t->r;
            delete t;
            return keep;
        } else {
            // Replace with in-order predecessor (max of left subtree).
            Node* p = t->l;
            while (p->r) p = p->r;
            const int plo = p->lo, phi = p->hi;
            t->l = del(t->l, plo, phi);
            t->lo = plo; t->hi = phi; t->cnt = 1;
        }
        pull(t);
        return t;
    }

    static void collect(const Node* t, int p, std::vector<std::pair<int, int>>& out) {
        if (!t) return;
        if (t->lo > p) return;            // every lo in subtree is >= t->lo > p
        if (t->maxhi < p) return;         // no interval reaches p
        if (t->l) collect(t->l, p, out);
        if (t->lo <= p && p <= t->hi)
            for (int i = 0; i < t->cnt; ++i) out.emplace_back(t->lo, t->hi);
        if (t->r) collect(t->r, p, out);  // pruned by the guards above
    }

    static void destroy(Node* t) {
        if (!t) return;
        destroy(t->l);
        destroy(t->r);
        delete t;
    }
};

int main() {
    IntervalTree t;
    // Empty tree behaviour.
    assert(t.empty());
    assert(t.query(0).empty());
    assert(t.query(-1000).empty());
    assert(!t.erase(1, 5));

    t.insert(1, 5);
    t.insert(3, 7);
    t.insert(8, 10);
    t.insert(1, 5);   // duplicate
    t.insert(0, 1);
    t.insert(12, 15);

    assert(t.query(5).size() == 2);   // (1,5), (3,7)
    assert(t.query(0).size() == 1);   // (0,1)
    assert(t.query(1).size() == 3);   // (1,5) x2, (0,1)  -- touching at 1
    assert(t.query(7).size() == 1);   // (3,7) only
    assert(t.query(10).size() == 1);  // touching endpoint 10
    assert(t.query(11).empty());      // gap between 10 and 12
    assert(t.query(12).size() == 1);  // touching endpoint 12
    assert(t.query(100).empty());

    // Erase one copy of a duplicated interval, then a unique one.
    assert(t.erase(1, 5));
    assert(t.query(1).size() == 2);
    assert(!t.erase(20, 25));
    assert(!t.erase(2, 4));
    assert(t.erase(12, 15));
    assert(t.query(12).empty());
    assert(t.query(13).empty());

    // Insert after erasures, including a degenerate point interval.
    t.insert(4, 4);
    assert(t.query(4).size() == 3);   // (1,5), (3,7), (4,4)
    assert(t.query(3).size() == 3);   // (1,5), (3,7), (4,4)

    IntervalTree e;
    for (int i = 0; i < 50; ++i) e.insert(i, i + 10);
    assert(e.query(25).size() == 11);
    for (int i = 0; i < 50; i += 2) assert(e.erase(i, i + 10));
    for (int i = 0; i < 50; ++i) {
        if (i % 2 == 0) assert(e.query(i).empty());
        else assert(e.query(i).size() == 1);
    }
    return 0;
}
