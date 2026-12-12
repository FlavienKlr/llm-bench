#include <algorithm>
#include <cassert>
#include <climits>
#include <utility>
#include <vector>

// Augmented BST interval tree: each node stores [lo, hi] and the maximum
// hi in its subtree, giving O(log n)-style pruning for point queries.
struct IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node *l, *r;
        Node(int l_, int h_) : lo(l_), hi(h_), maxHi(h_), l(nullptr), r(nullptr) {}
    };
    Node *root = nullptr;

    static int mx(Node *n) { return n ? n->maxHi : INT_MIN; }
    static void freeNodes(Node *n) {
        if (!n) return;
        freeNodes(n->l); freeNodes(n->r); delete n;
    }
    ~IntervalTree() { freeNodes(root); }

    Node *insert(Node *n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (std::make_pair(lo, hi) < std::make_pair(n->lo, n->hi))
            n->l = insert(n->l, lo, hi);
        else
            n->r = insert(n->r, lo, hi);
        n->maxHi = std::max({hi, mx(n->l), mx(n->r)});
        return n;
    }
    void insert(int lo, int hi) { assert(lo <= hi); root = insert(root, lo, hi); }

    Node *erase(Node *n, int lo, int hi) {
        if (!n) return nullptr;
        if (lo < n->lo || (lo == n->lo && hi < n->hi)) n->l = erase(n->l, lo, hi);
        else if (lo > n->lo || (lo == n->lo && hi > n->hi)) n->r = erase(n->r, lo, hi);
        else {
            if (!n->l) { Node *r = n->r; delete n; return r; }
            if (!n->r) { Node *l = n->l; delete n; return l; }
            Node *s = n->r;
            while (s->l) s = s->l;
            n->lo = s->lo; n->hi = s->hi;
            n->r = erase(n->r, s->lo, s->hi);
        }
        n->maxHi = std::max({n->hi, mx(n->l), mx(n->r)});
        return n;
    }
    void erase(int lo, int hi) { root = erase(root, lo, hi); }

    void query(Node *n, int p, std::vector<std::pair<int, int>> &out) const {
        if (!n || n->maxHi < p) return;
        query(n->l, p, out);
        if (n->lo <= p && p <= n->hi) out.push_back({n->lo, n->hi});
        if (n->lo <= p) query(n->r, p, out);  // only if some right-lo <= p
    }
    std::vector<std::pair<int, int>> query(int p) const {
        std::vector<std::pair<int, int>> out;
        query(root, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    bool contains(int p) const { return !query(p).empty(); }
};

static bool has(const std::vector<std::pair<int, int>> &v, int lo, int hi) {
    return std::binary_search(v.begin(), v.end(), std::make_pair(lo, hi));
}

int main() {
    // Empty tree.
    IntervalTree t;
    assert(t.query(0).empty());
    assert(!t.contains(0));

    t.insert(1, 3); t.insert(2, 6); t.insert(8, 10); t.insert(15, 18);

    // Overlaps.
    auto q = t.query(5);
    assert((q.size() == 2) && has(q, 1, 3) && has(q, 2, 6));

    // Touching endpoints (intervals are closed).
    assert(t.contains(1) && t.contains(3));
    q = t.query(6);
    assert((q.size() == 1) && has(q, 2, 6));

    // Gaps.
    assert(t.query(0).empty());
    assert(t.query(7).empty());
    assert(t.query(20).empty());

    // Erase.
    t.erase(2, 6);
    assert(t.query(5).size() == 1 && has(t.query(5), 1, 3));
    t.erase(1, 3);
    assert(t.query(1).empty());
    t.erase(8, 10); t.erase(15, 18);
    assert(t.query(9).empty());

    // Nonexistent erase is a no-op.
    t.insert(4, 4);
    t.erase(5, 5);
    assert(t.contains(4));
    assert(t.query(4).size() == 1 && has(t.query(4), 4, 4));

    // Point interval.
    t.erase(4, 4);
    t.insert(7, 7);
    assert(!t.contains(6) && t.contains(7) && !t.contains(8));
    return 0;
}
