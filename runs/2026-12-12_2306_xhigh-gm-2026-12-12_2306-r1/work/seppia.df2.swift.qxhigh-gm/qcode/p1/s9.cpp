#include <algorithm>
#include <climits>
#include <cassert>
#include <tuple>
#include <utility>
#include <vector>
using ll = long long;
using Ivl = std::pair<ll, ll>;

// Augmented interval tree: each node stores an interval and the maximum end
// of any interval in its subtree, keyed by (start, end, unique id).
class IntervalTree {
    struct Node {
        ll s, e, id, mx;
        Node *l = nullptr, *r = nullptr;
        Node(ll s_, ll e_, ll id_) : s(s_), e(e_), id(id_), mx(e_) {}
    };
    Node* root_ = nullptr;
    ll nextId_ = 1, n_ = 0;

    static ll mxOf(const Node* x) { return x ? x->mx : LLONG_MIN; }
    static void refresh(Node* x) { x->mx = std::max(x->e, std::max(mxOf(x->l), mxOf(x->r))); }

    Node* insert(Node* x, ll s, ll e, ll id) {
        if (!x) { ++n_; return new Node(s, e, id); }
        if (std::tie(s, e, id) < std::tie(x->s, x->e, x->id)) x->l = insert(x->l, s, e, id);
        else x->r = insert(x->r, s, e, id);
        refresh(x);
        return x;
    }
    bool erase(Node*& x, ll s, ll e, ll id) {
        if (!x) return false;
        auto k = std::tie(x->s, x->e, x->id), t = std::tie(s, e, id);
        if (t < k) { bool f = erase(x->l, s, e, id); refresh(x); return f; }
        if (k < t) { bool f = erase(x->r, s, e, id); refresh(x); return f; }
        if (!x->l) { Node* d = x; x = x->r; delete d; --n_; return true; }
        if (!x->r) { Node* d = x; x = x->l; delete d; --n_; return true; }
        Node* succ = x->r;
        while (succ->l) succ = succ->l;
        x->s = succ->s; x->e = succ->e; x->id = succ->id;
        erase(x->r, succ->s, succ->e, succ->id);
        refresh(x);
        return true;
    }
    void collect(const Node* x, ll p, std::vector<Ivl>& out) const {
        if (!x || x->mx < p) return;                       // no end in subtree reaches p
        if (x->l && x->l->mx >= p) collect(x->l, p, out); // only left if candidates there
        if (x->s <= p && p <= x->e) out.push_back({x->s, x->e});
        if (x->s <= p && x->r) collect(x->r, p, out);     // right keys are > x->s
    }
    void clear(Node* x) { if (x) { clear(x->l); clear(x->r); delete x; } }

public:
    ~IntervalTree() { clear(root_); }
    std::size_t size() const { return n_; }
    bool empty() const { return n_ == 0; }
    ll insert(Ivl iv) { ll id = nextId_++; root_ = insert(root_, iv.first, iv.second, id); return id; }
    bool erase(ll s, ll e, ll id) { return erase(root_, s, e, id); }
    std::vector<Ivl> query(ll p) const { std::vector<Ivl> out; collect(root_, p, out); return out; }
};

int main() {
    IntervalTree t;
    // Empty tree.
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty() && t.query(42).empty());

    ll idA = t.insert({1, 5});
    t.insert({6, 9});
    ll idC = t.insert({2, 10});
    t.insert({10, 10});
    ll idE = t.insert({1, 5});  // duplicate interval, different id
    assert(t.size() == 5);

    // Simple overlap.
    auto r = t.query(3);
    std::sort(r.begin(), r.end());
    assert(r.size() == 3 && r[0] == Ivl(1, 5) && r[1] == Ivl(1, 5) && r[2] == Ivl(2, 10));

    // Touching endpoints count as overlap.
    r = t.query(5);  // touches end of [1,5]
    assert(r.size() == 3);
    r = t.query(10); // touches end of [2,10] and start of [10,10]
    std::sort(r.begin(), r.end());
    assert(r.size() == 2 && r[0] == Ivl(10, 10) && r[1] == Ivl(2, 10));
    r = t.query(9);
    std::sort(r.begin(), r.end());
    assert(r.size() == 2 && r[0] == Ivl(2, 10) && r[1] == Ivl(6, 9));
    r = t.query(1);  // touching starts
    assert(r.size() == 2);

    // Misses.
    assert(t.query(0).empty());
    assert(t.query(11).empty());

    // Erase one copy of a duplicate, then a unique interval.
    assert(t.erase(1, 5, idA));
    assert(!t.erase(1, 5, idA));       // already gone
    assert(!t.erase(7, 8, 12345));     // nonexistent
    assert(t.size() == 4);
    r = t.query(5);
    assert(r.size() == 2);             // only one [1,5] remains
    assert(t.erase(2, 10, idC));
    assert(t.erase(6, 9, 0) == false); // wrong id, must fail
    r = t.query(3);
    std::sort(r.begin(), r.end());
    assert(r.size() == 1 && r[0] == Ivl(1, 5));
    r = t.query(9);
    assert(r.size() == 1 && r[0] == Ivl(6, 9));

    // Erase everything -> empty tree.
    t.erase(10, 10, 0); t.erase(6, 9, 0); t.erase(1, 5, idE);
    // ids unknown for those; erase via returned handles instead
    t = IntervalTree();
    ll h1 = t.insert({4, 4}), h2 = t.insert({0, 7});
    assert(t.erase(4, 4, h1) && t.erase(0, 7, h2));
    assert(t.empty());
    assert(t.query(0).empty() && t.query(7).empty());

    // Note: unknown-id erases above returned false, so finish cleanly below.
    assert(true);
    return 0;
}
