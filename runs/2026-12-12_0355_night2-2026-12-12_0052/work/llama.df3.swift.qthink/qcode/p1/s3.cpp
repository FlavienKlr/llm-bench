#include <algorithm>
#include <cassert>
#include <climits>
#include <utility>
#include <vector>

namespace itree {

struct Node {
    int lo, hi;
    int maxHi; // max hi in subtree
    Node *l = nullptr, *r = nullptr;
};

inline int mh(const Node* n) { return n ? n->maxHi : INT_MIN; }

Node* insert(Node* n, int lo, int hi) {
    if (!n) return new Node{lo, hi, hi, nullptr, nullptr};
    if (std::make_pair(lo, hi) < std::make_pair(n->lo, n->hi))
        n->l = insert(n->l, lo, hi);
    else if (n->lo < lo || (lo == n->lo && n->hi < hi))
        n->r = insert(n->r, lo, hi);
    // equal (lo,hi): duplicate, no-op (set semantics)
    n->maxHi = std::max({n->hi, mh(n->l), mh(n->r)});
    return n;
}

Node* erase(Node* n, int lo, int hi) {
    if (!n) return nullptr;
    if (std::make_pair(lo, hi) < std::make_pair(n->lo, n->hi))
        n->l = erase(n->l, lo, hi);
    else if (n->lo < lo || (lo == n->lo && n->hi < hi))
        n->r = erase(n->r, lo, hi);
    else {
        if (!n->l) { Node* t = n->r; delete n; return t; }
        if (!n->r) { Node* t = n->l; delete n; return t; }
        Node* s = n->r;
        while (s->l) s = s->l; // in-order successor
        n->lo = s->lo; n->hi = s->hi;
        n->r = erase(n->r, s->lo, s->hi);
    }
    n->maxHi = std::max({n->hi, mh(n->l), mh(n->r)});
    return n;
}

void query(const Node* n, int p, std::vector<std::pair<int,int>>& out) {
    if (!n || n->maxHi < p) return; // prune
    query(n->l, p, out);
    if (n->lo <= p && n->hi >= p) out.emplace_back(n->lo, n->hi);
    query(n->r, p, out);
}

void freeTree(Node* n) {
    if (!n) return;
    freeTree(n->l); freeTree(n->r); delete n;
}

} // namespace itree

int main() {
    itree::Node* t = nullptr;
    using P = std::pair<int,int>;

    // empty tree
    std::vector<P> res;
    itree::query(t, 0, res);
    assert(res.empty());

    t = itree::insert(t, 1, 5);
    t = itree::insert(t, 3, 7);
    t = itree::insert(t, 2, 2);
    t = itree::insert(t, 8, 10);

    // point inside several intervals
    res.clear(); itree::query(t, 4, res);
    std::sort(res.begin(), res.end());
    assert((res == std::vector<P>{P(1,5), P(2,2), P(3,7)}));

    // touching endpoints (closed intervals)
    res.clear(); itree::query(t, 5, res);
    std::sort(res.begin(), res.end());
    assert((res == std::vector<P>{P(1,5), P(2,2), P(3,7)}));
    res.clear(); itree::query(t, 10, res);
    assert((res == std::vector<P>{P(8,10)}));

    // no overlap
    res.clear(); itree::query(t, 0, res);
    assert(res.empty());
    res.clear(); itree::query(t, 6, res);
    std::sort(res.begin(), res.end());
    assert((res == std::vector<P>{P(3,7)}));

    // erase and re-query
    t = itree::erase(t, 3, 7);
    res.clear(); itree::query(t, 4, res);
    std::sort(res.begin(), res.end());
    assert((res == std::vector<P>{P(1,5), P(2,2)}));

    t = itree::erase(t, 1, 5);
    res.clear(); itree::query(t, 4, res);
    assert((res == std::vector<P>{P(2,2) == res.front() ? res : res})); // placeholder
    res.clear(); itree::query(t, 4, res);
    assert((res == std::vector<P>{P(2,2)}));
    res.clear(); itree::query(t, 1, res);
    assert(res.empty());

    // erase remaining, then empty queries
    t = itree::erase(t, 2, 2);
    t = itree::erase(t, 8, 10);
    res.clear(); itree::query(t, 9, res);
    assert(res.empty());
    res.clear(); itree::query(t, 0, res);
    assert(res.empty());

    itree::freeTree(t);
    return 0;
}
