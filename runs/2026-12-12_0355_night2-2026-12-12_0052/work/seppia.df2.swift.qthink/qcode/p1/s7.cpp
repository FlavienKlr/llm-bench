#include <algorithm>
#include <climits>
#include <cassert>
#include <memory>
#include <vector>

struct Interval {
    long long lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

namespace {

struct Node {
    long long center;
    std::vector<Interval> centered; // intervals containing center
    long long maxEnd = LLONG_MIN;   // max hi in subtree
    std::unique_ptr<Node> l, r;
    explicit Node(long long c) : center(c) {}
};

void upd(Node* n) {
    long long m = LLONG_MIN;
    for (const auto& iv : n->centered) m = std::max(m, iv.hi);
    if (n->l) m = std::max(m, n->l->maxEnd);
    if (n->r) m = std::max(m, n->r->maxEnd);
    n->maxEnd = m;
}

void ins(Node*& n, Interval iv) {
    if (!n) { n = new Node(iv.lo); n->centered.push_back(iv); upd(n); return; }
    if (iv.hi < n->center)      ins(n->l, iv);
    else if (iv.lo > n->center) ins(n->r, iv);
    else                        n->centered.push_back(iv);
    upd(n);
}

bool er(Node* n, Interval iv) {
    if (!n) return false;
    if (iv.hi < n->center) { if (er(n->l, iv)) { upd(n); return true; } return false; }
    if (iv.lo > n->center) { if (er(n->r, iv)) { upd(n); return true; } return false; }
    auto it = std::find(n->centered.begin(), n->centered.end(), iv);
    if (it != n->centered.end()) { n->centered.erase(it); upd(n); return true; }
    return false;
}

void qry(Node* n, long long p, std::vector<Interval>& out) {
    if (!n) return;
    for (const auto& iv : n->centered)
        if (iv.lo <= p && p <= iv.hi) out.push_back(iv);
    if (p < n->center && n->l && n->l->maxEnd >= p) qry(n->l, p, out);
    if (p > n->center && n->r && n->r->maxEnd >= p) qry(n->r, p, out);
}

} // namespace

class IntervalTree {
    std::unique_ptr<Node> root;
public:
    void insert(Interval iv) { ins(root, iv); }
    bool erase(Interval iv)  { return er(root.get(), iv); }
    std::vector<Interval> query(long long p) {
        std::vector<Interval> o; qry(root.get(), p, o); return o;
    }
    bool empty() const { return !root; }
};

int main() {
    // empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase({1, 2}));

    // basic overlaps
    t.insert({1, 5});
    t.insert({5, 10});   // touches [1,5] at endpoint 5
    t.insert({6, 12});
    assert(t.query(5).size() == 2);   // [1,5] and [5,10] share point 5
    assert(t.query(6).size() == 2);   // [5,10] and [6,12]
    assert(t.query(3).size() == 1);   // only [1,5]
    assert(t.query(11).size() == 1);  // only [6,12]
    assert(t.query(0).empty());       // before all
    assert(t.query(100).empty());     // after all

    // touching endpoints do not overlap when disjoint
    IntervalTree u;
    u.insert({1, 5});
    u.insert({6, 10});
    assert(u.query(5).size() == 1);
    assert(u.query(6).size() == 1);

    // erase
    assert(t.erase({1, 5}));
    assert(t.query(5).size() == 1);   // [5,10] remains
    assert(!t.erase({100, 200}));     // nonexistent
    assert(t.query(5).size() == 1);

    return 0;
}
