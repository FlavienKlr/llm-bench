#include <algorithm>
#include <climits>
#include <cassert>
#include <utility>
#include <vector>
#include <iostream>

// AVL interval tree augmented with the maximum high value in each subtree.
struct Node {
    int lo, hi, mx, h;
    Node *l, *r;
    Node(int a, int b) : lo(a), hi(b), mx(b), h(1), l(nullptr), r(nullptr) {}
};

static int H(Node* n) { return n ? n->h : 0; }
static int MX(Node* n) { return n ? n->mx : INT_MIN; }

static void pull(Node* n) {
    n->h  = 1 + std::max(H(n->l), H(n->r));
    n->mx = std::max({n->hi, MX(n->l), MX(n->r)});
}

static Node* rotR(Node* y) {
    Node* x = y->l;
    y->l = x->r; pull(y); pull(x);
    x->r = y;
    return x;
}

static Node* rotL(Node* x) {
    Node* y = x->r;
    x->r = y->l; pull(x); pull(y);
    y->l = x;
    return y;
}

static Node* rebalance(Node* n) {
    pull(n);
    int bf = H(n->l) - H(n->r);
    if (bf > 1) {
        if (H(n->l->l) < H(n->l->r)) n->l = rotL(n->l);
        return rotR(n);
    }
    if (bf < -1) {
        if (H(n->r->r) < H(n->r->l)) n->r = rotR(n->r);
        return rotL(n);
    }
    return n;
}

class IntervalTree {
public:
    void insert(int lo, int hi) { assert(lo <= hi); root = ins(root, lo, hi); }
    void erase(int lo, int hi)  { root = er(root, lo, hi); } // no-op if absent

    // All intervals [l, h] with l <= p <= h, sorted by (l, h).
    std::vector<std::pair<int,int>> query(int p) const {
        std::vector<std::pair<int,int>> out;
        q(root, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

private:
    Node* root = nullptr;

    static Node* ins(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (std::make_pair(lo, hi) < std::make_pair(n->lo, n->hi)) n->l = ins(n->l, lo, hi);
        else n->r = ins(n->r, lo, hi);
        return rebalance(n);
    }

    static Node* minNode(Node* n) { while (n->l) n = n->l; return n; }

    static Node* er(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        auto key = std::make_pair(lo, hi);
        if (key < std::make_pair(n->lo, n->hi)) n->l = er(n->l, lo, hi);
        else if (std::make_pair(n->lo, n->hi) < key) n->r = er(n->r, lo, hi);
        else {
            if (!n->l || !n->r) {
                Node* c = n->l ? n->l : n->r;
                if (!c) { delete n; return nullptr; }
                n->lo = c->lo; n->hi = c->hi; n->l = c->l; n->r = c->r;
                delete c;
            } else {
                Node* s = minNode(n->r);
                n->lo = s->lo; n->hi = s->hi;
                n->r = er(n->r, s->lo, s->hi);
            }
        }
        return rebalance(n);
    }

    static void q(const Node* n, int p, std::vector<std::pair<int,int>>& out) {
        if (!n || n->mx < p) return;              // subtree ends before p
        q(n->l, p, out);
        if (n->lo <= p && n->hi >= p) out.push_back({n->lo, n->hi});
        if (n->lo <= p) q(n->r, p, out);          // right mins are >= n->lo
    }
};

int main() {
    IntervalTree t;

    // Empty tree
    assert(t.query(0).empty());
    assert(t.query(5).empty());
    t.erase(1, 2);            // erasing from empty tree must be safe
    t.erase(100, 200);        // erasing absent key must be safe

    t.insert(5, 10);
    t.insert(1, 3);
    t.insert(3, 4);
    t.insert(10, 20);
    t.insert(7, 8);

    // Plain overlaps
    auto r = t.query(2);
    assert(r.size() == 1 && r[0] == std::make_pair(1, 3));
    r = t.query(7);
    assert(r.size() == 2 && r[0] == std::make_pair(5, 10)
                        && r[1] == std::make_pair(7, 8));

    // Touching endpoints count as overlap
    r = t.query(3);
    assert(r.size() == 2 && r[0] == std::make_pair(1, 3)
                        && r[1] == std::make_pair(3, 4));
    r = t.query(4);
    assert(r.size() == 1 && r[0] == std::make_pair(3, 4));
    r = t.query(10);
    assert(r.size() == 2 && r[0] == std::make_pair(5, 10)
                        && r[1] == std::make_pair(10, 20));

    // Points outside every interval
    assert(t.query(0).empty());
    assert(t.query(21).empty());

    // Erase and re-query
    t.erase(3, 4);
    r = t.query(3);
    assert(r.size() == 1 && r[0] == std::make_pair(1, 3));
    r = t.query(4);
    assert(r.empty());

    // Empty the tree completely, verify it behaves empty again
    t.erase(1, 3);
    t.erase(10, 20);
    t.erase(7, 8);
    t.erase(5, 10);
    assert(t.query(8).empty());
    assert(t.query(0).empty());

    std::cout << "All tests passed\n";
    return 0;
}
