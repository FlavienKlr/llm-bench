#include <algorithm>
#include <cassert>
#include <vector>
#include <utility>
using namespace std;

struct Node {
    int lo, hi, mx;
    Node *l, *r;
    Node(int a, int b) : lo(a), hi(b), mx(b), l(nullptr), r(nullptr) {}
};

static inline void pull(Node* n) {
    n->mx = n->hi;
    if (n->l) n->mx = max(n->mx, n->l->mx);
    if (n->r) n->mx = max(n->mx, n->r->mx);
}

Node* insert(Node* n, int lo, int hi) {
    if (!n) return new Node(lo, hi);
    if (make_tuple(lo, hi) < make_tuple(n->lo, n->hi)) n->l = insert(n->l, lo, hi);
    else if (make_tuple(lo, hi) > make_tuple(n->lo, n->hi)) n->r = insert(n->r, lo, hi);
    else n->hi = max(n->hi, hi);  // duplicate key: just extend
    pull(n);
    return n;
}

static Node* minimum(Node* n) { while (n->l) n = n->l; return n; }

Node* eraseNode(Node* n, int lo, int hi) {
    if (!n) return nullptr;
    if (make_tuple(lo, hi) < make_tuple(n->lo, n->hi)) n->l = eraseNode(n->l, lo, hi);
    else if (make_tuple(lo, hi) > make_tuple(n->lo, n->hi)) n->r = eraseNode(n->r, lo, hi);
    else {
        if (!n->l) { Node* r = n->r; delete n; return r; }
        if (!n->r) { Node* l = n->l; delete n; return l; }
        Node* s = minimum(n->r);
        n->lo = s->lo; n->hi = s->hi; n->mx = s->mx;
        n->r = eraseNode(n->r, s->lo, s->hi);
    }
    pull(n);
    return n;
}

void query(Node* n, int p, vector<pair<int,int>>& out) {
    if (!n) return;
    if (n->l && n->l->mx >= p) query(n->l, p, out);          // left may contain hits
    if (n->lo <= p && p <= n->hi) out.push_back({n->lo, n->hi});
    if (n->lo <= p && n->r) query(n->r, p, out);             // right needs lo <= p
}

void clearTree(Node* n) { if (!n) return; clearTree(n->l); clearTree(n->r); delete n; }

int main() {
    Node* t = nullptr;

    // Empty tree
    {
        vector<pair<int,int>> r;
        query(t, 5, r);
        assert(r.empty());
        assert(eraseNode(t, 1, 2) == nullptr);
    }

    // Build a tree
    t = insert(t, 15, 20);
    t = insert(t, 10, 30);
    t = insert(t, 17, 19);
    t = insert(t, 5, 5);
    t = insert(t, 12, 14);
    t = insert(t, 16, 21);

    // Overlaps with interior point
    {
        vector<pair<int,int>> r;
        query(t, 17, r);
        sort(r.begin(), r.end());
        vector<pair<int,int>> expect = {{10,30},{12,14}==make_pair(12,14)?make_pair(12,14):make_pair(12,14)};
        // explicit expectation:
        vector<pair<int,int>> exp2 = {{10,30},{15,20},{16,21},{17,19}};
        sort(exp2.begin(), exp2.end());
        assert(r == exp2);
    }

    // Point beyond all intervals
    {
        vector<pair<int,int>> r;
        query(t, 100, r);
        assert(r.empty());
    }

    // Touching endpoints: point 30 touches [10,30]; point 5 touches [5,5]
    {
        vector<pair<int,int>> r;
        query(t, 30, r);
        assert(r == vector<pair<int,int>>{{10,30}});
        query(t, 5, r);
        assert(r == vector<pair<int,int>>{{5,5}});
    }

    // Gap point: 14.5 -> use integer 14? [12,14] ends at 14, [15,20] starts 15.
    // Query at 21: [15,20] no, [16,21] yes, [10,30] yes.
    {
        vector<pair<int,int>> r;
        query(t, 21, r);
        sort(r.begin(), r.end());
        vector<pair<int,int>> exp2 = {{10,30},{16,21}};
        sort(exp2.begin(), exp2.end());
        assert(r == exp2);
    }

    // Erase an interior interval and re-check
    t = eraseNode(t, 17, 19);
    {
        vector<pair<int,int>> r;
        query(t, 17, r);
        vector<pair<int,int>> exp2 = {{10,30},{15,20},{16,21}};
        sort(exp2.begin(), exp2.end());
        assert(r == exp2);
    }

    // Erase nonexistent interval is a no-op
    t = eraseNode(t, 99, 99);
    {
        vector<pair<int,int>> r;
        query(t, 17, r);
        assert(r.size() == 3);
    }

    // Erase root-ish node, tree still works
    t = eraseNode(t, 10, 30);
    {
        vector<pair<int,int>> r;
        query(t, 30, r);
        assert(r.empty());  // [10,30] gone; no other interval reaches 30
        query(t, 18, r);
        sort(r.begin(), r.end());
        vector<pair<int,int>> exp2 = {{15,20},{16,21}};
        sort(exp2.begin(), exp2.end());
        assert(r == exp2);
    }

    // Erase everything -> empty again
    t = eraseNode(t, 15, 20);
    t = eraseNode(t, 16, 21);
    t = eraseNode(t, 5, 5);
    t = eraseNode(t, 12, 14);
    {
        vector<pair<int,int>> r;
        query(t, 12, r);
        assert(r.empty());
        assert(t == nullptr);
    }

    clearTree(t);
    return 0;
}
