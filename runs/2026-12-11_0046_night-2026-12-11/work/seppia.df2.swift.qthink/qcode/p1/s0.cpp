#include <cassert>
#include <algorithm>
#include <climits>
#include <utility>
#include <vector>

// Augmented AVL interval tree: nodes keyed by (lo, hi); subtree augmented
// with max hi. Query = all intervals [lo,hi] with lo <= p <= hi (endpoints touch).
struct Node {
    int lo, hi, max_hi, h;
    Node *l, *r;
    Node(int lo_, int hi_) : lo(lo_), hi(hi_), max_hi(hi_), h(1), l(nullptr), r(nullptr) {}
};

static int H(Node* n) { return n ? n->h : 0; }
static int M(Node* n) { return n ? n->max_hi : INT_MIN; }
static void upd(Node* n) {
    n->h = 1 + std::max(H(n->l), H(n->r));
    n->max_hi = std::max({n->hi, M(n->l), M(n->r)});
}
static Node* rotR(Node* y) {
    Node* x = y->l; y->l = x->r; x->r = y; upd(y); upd(x); return x;
}
static Node* rotL(Node* x) {
    Node* y = x->r; x->r = y->l; y->l = x; upd(x); upd(y); return y;
}
static Node* rebalance(Node* n) {
    int bf = H(n->l) - H(n->r);
    if (bf > 1) { n->l = rotL(n->l); return rotR(n); }
    if (bf < -1) { n->r = rotR(n->r); return rotL(n); }
    return n;
}

class IntervalTree {
public:
    void insert(int lo, int hi) { root_ = insert(root_, lo, hi); }
    bool erase(int lo, int hi) {
        bool found = false;
        root_ = erase(root_, lo, hi, found);
        return found;
    }
    std::vector<std::pair<int,int>> query(int p) const {
        std::vector<std::pair<int,int>> out;
        query(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    ~IntervalTree() { clear(root_); }

private:
    Node* root_ = nullptr;

    static Node* insert(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (lo < n->lo) n->l = insert(n->l, lo, hi);
        else n->r = insert(n->r, lo, hi);
        upd(n);
        int bf = H(n->l) - H(n->r);
        if (bf > 1) {
            if (lo < n->l->lo) return rotR(n);
            n->l = rotL(n->l); return rotR(n);
        }
        if (bf < -1) {
            if (lo > n->r->lo) return rotL(n);
            n->r = rotR(n->r); return rotL(n);
        }
        return n;
    }

    static Node* erase(Node* n, int lo, int hi, bool& found) {
        if (!n) return nullptr;
        auto a = std::make_pair(lo, hi), b = std::make_pair(n->lo, n->hi);
        if (a < b) n->l = erase(n->l, lo, hi, found);
        else if (a > b) n->r = erase(n->r, lo, hi, found);
        else {
            found = true;
            if (!n->l) { Node* r = n->r; delete n; return r; }
            if (!n->r) { Node* l = n->l; delete n; return l; }
            Node* s = n->r; while (s->l) s = s->l;
            n->lo = s->lo; n->hi = s->hi;
            n->r = erase(n->r, s->lo, s->hi, found);
        }
        upd(n);
        int bf = H(n->l) - H(n->r);
        if (bf > 1) return rebalance(n);
        if (bf < -1) return rebalance(n);
        return n;
    }

    static void query(Node* n, int p, std::vector<std::pair<int,int>>& out) {
        if (!n || n->max_hi < p) return;
        if (n->l && n->l->max_hi >= p) query(n->l, p, out);
        if (n->lo <= p && p <= n->hi) out.push_back({n->lo, n->hi});
        if (n->lo <= p) query(n->r, p, out);
    }

    static void clear(Node* n) {
        if (!n) return;
        clear(n->l); clear(n->r); delete n;
    }
};

int main() {
    IntervalTree t;
    // empty tree
    assert(t.query(0).empty());
    assert(!t.erase(1, 5));

    t.insert(1, 5); t.insert(10, 15); t.insert(3, 20); t.insert(7, 7);
    // overlaps
    assert((t.query(4) == std::vector<std::pair<int,int>>({{1,5},{3,20}})));
    assert((t.query(10) == std::vector<std::pair<int,int>>({{10,15}})));
    assert((t.query(7) == std::vector<std::pair<int,int>>({{3,20},{7,7}})));
    // touching endpoints
    assert((t.query(5) == std::vector<std::pair<int,int>>({{1,5},{3,20}})));
    assert((t.query(15) == std::vector<std::pair<int,int>>({{10,15}})));
    assert((t.query(20) == std::vector<std::pair<int,int>>({{3,20}})));
    // outside
    assert(t.query(0).empty());
    assert(t.query(25).empty());

    // erase existing
    assert(t.erase(3, 20));
    assert(t.query(20) == std::vector<std::pair<int,int>>{{10,15}});
    assert((t.query(4) == std::vector<std::pair<int,int>>({{1,5}})));
    // erase missing, then query still correct
    assert(!t.erase(3, 20));
    assert(t.query(12) == std::vector<std::pair<int,int>>({{10,15}}));

    // duplicates + sorted insertion (AVL stress)
    t.insert(1, 5);
    assert((t.query(2) == std::vector<std::pair<int,int>>({{1,5},{1,5}})));
    for (int i = 0; i < 50; ++i) t.insert(i, i + 10);
    for (int i = 0; i < 50; ++i) assert(!t.query(i).empty());
    assert(t.query(100).empty());
    assert(!t.query(-1).empty() == false);

    // erase everything, tree ends empty
    for (int i = 0; i < 50; ++i) assert(t.erase(i, i + 10));
    assert(t.query(25).empty());
    assert(!t.erase(0, 10));
    return 0;
}
