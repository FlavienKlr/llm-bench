#include <cassert>
#include <algorithm>
#include <tuple>
#include <vector>
#include <utility>
using namespace std;

// Interval tree: augmented BST keyed by (lo, hi), each node stores the
// maximum 'hi' in its subtree. Intervals are closed [lo, hi]; a point p
// overlaps an interval iff lo <= p <= hi (touching endpoints count).
class IntervalTree {
    struct Node {
        long long lo, hi, maxHi;
        Node *l, *r;
        Node(long long a, long long b) : lo(a), hi(b), maxHi(b), l(nullptr), r(nullptr) {}
    };
    Node* root = nullptr;

    static void fix(Node* n) {
        n->maxHi = n->hi;
        if (n->l) n->maxHi = max(n->maxHi, n->l->maxHi);
        if (n->r) n->maxHi = max(n->maxHi, n->r->maxHi);
    }
    static bool less(long long l1, long long h1, long long l2, long long h2) {
        return tie(l1, h1) < tie(l2, h2);
    }
    static bool equal(long long l1, long long h1, long long l2, long long h2) {
        return l1 == l2 && h1 == h2;
    }

    Node* insertRec(Node* n, long long lo, long long hi) {
        if (!n) return new Node(lo, hi);
        if (less(lo, hi, n->lo, n->hi)) n->l = insertRec(n->l, lo, hi);
        else n->r = insertRec(n->r, lo, hi);
        fix(n);
        return n;
    }

    Node* eraseRec(Node* n, long long lo, long long hi) {
        if (!n) return nullptr;
        if (less(lo, hi, n->lo, n->hi)) {
            n->l = eraseRec(n->l, lo, hi);
        } else if (less(n->lo, n->hi, lo, hi)) {
            n->r = eraseRec(n->r, lo, hi);
        } else {
            if (!n->l) { Node* r = n->r; delete n; return r; }
            if (!n->r) { Node* l = n->l; delete n; return l; }
            Node* s = n->r;                      // in-order successor
            while (s->l) s = s->l;
            n->lo = s->lo; n->hi = s->hi; n->maxHi = s->maxHi;
            n->r = eraseRec(n->r, s->lo, s->hi);
        }
        fix(n);
        return n;
    }

    void queryRec(const Node* n, long long p,
                  vector<pair<long long,long long>>& out) const {
        if (!n || n->maxHi < p) return;         // subtree can't overlap
        queryRec(n->l, p, out);
        if (n->lo <= p && n->hi >= p) out.emplace_back(n->lo, n->hi);
        if (n->lo <= p) queryRec(n->r, p, out); // right keys are all >= n->lo
    }

    void clearRec(Node* n) {
        if (!n) return;
        clearRec(n->l); clearRec(n->r); delete n;
    }

public:
    ~IntervalTree() { clearRec(root); }
    void insert(long long lo, long long hi) { assert(lo <= hi); root = insertRec(root, lo, hi); }
    void erase(long long lo, long long hi)  { root = eraseRec(root, lo, hi); } // no-op if absent

    // All intervals overlapping the closed point p (order unspecified).
    vector<pair<long long,long long>> queryPoint(long long p) const {
        vector<pair<long long,long long>> out;
        queryRec(root, p, out);
        return out;
    }
    bool contains(const vector<pair<long long,long long>>& v,
                  long long lo, long long hi) const {
        return any_of(v.begin(), v.end(), [&](auto& e){ return e.first == lo && e.second == hi; });
    }
};

int main() {
    IntervalTree t;

    // Empty tree: queries return nothing, erase is a harmless no-op.
    assert(t.queryPoint(0).empty());
    assert(t.queryPoint(-1000).empty());
    t.erase(1, 2);
    assert(t.queryPoint(2).empty());

    // Build:      10
    //            /  \
    //           5    17
    //                 \
    //                 (25,25)
    t.insert(10, 20);
    t.insert(5, 15);
    t.insert(17, 30);
    t.insert(25, 25);

    auto q = t.queryPoint(10);
    assert(q.size() == 2);
    assert(t.contains(q, 5, 15) && t.contains(q, 10, 20));

    // Touching endpoints (closed intervals): p == hi and p == lo overlap.
    q = t.queryPoint(15);
    assert(q.size() == 2 && t.contains(q, 5, 15) && t.contains(q, 10, 20));
    q = t.queryPoint(17);
    assert(q.size() == 2 && t.contains(q, 17, 30) && t.contains(q, 10, 20));
    q = t.queryPoint(25);
    assert(q.size() == 2 && t.contains(q, 17, 30) && t.contains(q, 25, 25));
    q = t.queryPoint(30);
    assert(q.size() == 1 && t.contains(q, 17, 30));

    // Gaps / outside ranges return nothing.
    assert(t.queryPoint(4).empty());
    assert(t.queryPoint(16).size() == 1); // only [10,20]
    assert(t.queryPoint(31).empty());

    // Erase a leaf-ish node, then a node with a right child (successor splice).
    t.erase(10, 20);
    q = t.queryPoint(10);
    assert(q.size() == 1 && t.contains(q, 5, 15));
    assert(!t.contains(t.queryPoint(20), 10, 20));

    t.erase(17, 30); // replaces itself with successor (25,25), then deletes leaf
    assert(t.queryPoint(25).size() == 1 && t.contains(t.queryPoint(25), 25, 25));
    assert(t.queryPoint(20).empty());

    // Erasing a missing interval changes nothing.
    t.erase(100, 100);
    t.erase(5, 30);

    // Empty the rest; tree must be empty and queries safe again.
    t.erase(5, 15);
    t.erase(25, 25);
    assert(t.queryPoint(0).empty());
    assert(t.queryPoint(1000000).empty());

    // Sanity: a long chain with duplicate keys works.
    for (long long i = 0; i < 50; ++i) t.insert(i, i + 10);
    t.insert(3, 3); t.insert(3, 3);
    q = t.queryPoint(5);
    assert(q.size() >= 8); // [0,10]..[5,15] plus point intervals [3,3] x2
    assert(t.contains(q, 3, 3) && t.contains(q, 5, 15));

    return 0;
}
