#include <cassert>
#include <algorithm>
#include <utility>
#include <vector>

using ll = long long;
using Interval = std::pair<ll, ll>; // [lo, hi], both endpoints inclusive

class IntervalTree {
    struct Node {
        ll lo, hi, maxHigh;
        int cnt = 1;
        Node *l = nullptr, *r = nullptr;
        Node(ll a, ll b) : lo(a), hi(b), maxHigh(b) {}
    };
    static void pull(Node* n) {
        n->maxHigh = n->hi;
        if (n->l) n->maxHigh = std::max(n->maxHigh, n->l->maxHigh);
        if (n->r) n->maxHigh = std::max(n->maxHigh, n->r->maxHigh);
    }
    static Node* insertRec(Node* n, ll lo, ll hi) {
        if (!n) return new Node(lo, hi);
        if (lo < n->lo)      n->l = insertRec(n->l, lo, hi);
        else if (lo > n->lo) n->r = insertRec(n->r, lo, hi);
        else if (hi < n->hi) n->l = insertRec(n->l, lo, hi);
        else if (hi > n->hi) n->r = insertRec(n->r, lo, hi);
        else ++n->cnt;
        pull(n);
        return n;
    }
    static Node* eraseRec(Node* n, ll lo, ll hi) {
        if (!n) return nullptr;
        if (lo < n->lo)      n->l = eraseRec(n->l, lo, hi);
        else if (lo > n->lo) n->r = eraseRec(n->r, lo, hi);
        else {
            if (n->cnt > 1) { --n->cnt; pull(n); return n; }
            if (!n->l) { Node* s = n->r; delete n; return s; }
            if (!n->r) { Node* s = n->l; delete n; return s; }
            Node* s = n->r;
            while (s->l) s = s->l;
            n->lo = s->lo; n->hi = s->hi;
            n->r = eraseRec(n->r, s->lo, s->hi);
        }
        pull(n);
        return n;
    }
    static void queryRec(const Node* n, ll p, std::vector<Interval>& out) {
        if (!n || n->maxHigh < p) return;               // nothing here reaches p
        queryRec(n->l, p, out);
        if (n->lo <= p) {                              // overlapping intervals with lo <= p
            if (n->hi >= p)
                for (int i = 0; i < n->cnt; ++i) out.push_back({n->lo, n->hi});
            queryRec(n->r, p, out);
        }
        // if n->lo > p, whole right subtree (and node) starts after p -> prune
    }
    static void clear(Node* n) {
        if (!n) return;
        clear(n->l); clear(n->r); delete n;
    }

    Node* root = nullptr;
public:
    ~IntervalTree() { clear(root); }
    void insert(ll lo, ll hi) { assert(lo <= hi); root = insertRec(root, lo, hi); }
    bool erase(ll lo, ll hi) {
        assert(lo <= hi);
        Node* before = root;
        // presence check: descend to the key
        Node* n = root; bool found = false;
        while (n) {
            Interval k{lo, hi}, cur{n->lo, n->hi};
            if (k == cur) { found = true; break; }
            n = (k < cur) ? n->l : n->r;
        }
        if (!found) return false;
        root = eraseRec(root, lo, hi);
        return true;
    }
    std::vector<Interval> query(ll p) const {
        std::vector<Interval> out;
        queryRec(root, p, out);
        return out;
    }
    bool empty() const { return root == nullptr; }
};

int main() {
    IntervalTree t;

    // empty tree
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase(1, 2));

    t.insert(1, 5);
    t.insert(3, 10);
    t.insert(8, 8);

    // plain overlap
    auto v = t.query(4);
    assert(v.size() == 2);
    assert((v == std::vector<Interval>{{1,5},{3,10}}));

    // touching endpoint: p == hi counts as overlap; p == lo counts too
    v = t.query(10);
    assert(v.size() == 1 && v[0] == Interval{3,10});
    v = t.query(3);
    assert(v.size() == 2);
    v = t.query(8);
    assert(v.size() == 2); // [3,10] and [8,8]
    v = t.query(1);
    assert(v.size() == 1 && v[0] == Interval{1,5});

    // no overlap
    assert(t.query(0).empty());
    assert(t.query(11).empty());

    // duplicates
    t.insert(2, 4);
    t.insert(2, 4);
    v = t.query(3);
    assert(v.size() == 3); // [1,5],[3,10],[2,4]x2

    // erase existing
    assert(t.erase(1, 5));
    v = t.query(3);
    assert(v.size() == 2);
    assert(t.erase(2, 4));
    v = t.query(3);
    assert(v.size() == 1 && v[0] == Interval{3,10});
    assert(!t.erase(1, 5)); // already gone

    // erase down to empty tree
    assert(t.erase(3, 10));
    assert(t.erase(8, 8));
    assert(t.empty());
    assert(t.query(5).empty());

    // rebuild and query a point covered by every interval
    t.insert(-100, 100);
    t.insert(0, 5);
    t.insert(7, 9);
    assert(t.query(8).size() == 2);
    assert(t.query(-100).size() == 1);

    return 0;
}
