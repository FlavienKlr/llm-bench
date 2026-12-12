#include <cassert>
#include <algorithm>
#include <climits>
#include <vector>
#include <utility>
using namespace std;

using Interval = pair<int, int>;

struct Node {
    Interval iv; int maxHi, h; Node *l, *r;
    explicit Node(const Interval& i) : iv(i), maxHi(i.second), h(1), l(nullptr), r(nullptr) {}
};

static int hgt(Node* n) { return n ? n->h : 0; }
static int mhi(Node* n) { return n ? n->maxHi : INT_MIN; }
static void upd(Node* n) {
    n->h = 1 + max(hgt(n->l), hgt(n->r));
    n->maxHi = max(n->iv.second, max(mhi(n->l), mhi(n->r)));
}
static Node* rotR(Node* y) { Node* x = y->l; y->l = x->r; x->r = y; upd(y); upd(x); return x; }
static Node* rotL(Node* x) { Node* y = x->r; x->r = y->l; y->l = x; upd(x); upd(y); return y; }
static Node* balance(Node* n) {
    upd(n);
    int b = hgt(n->l) - hgt(n->r);
    if (b > 1)  { if (hgt(n->l->l) < hgt(n->l->r)) n->l = rotL(n->l); return rotR(n); }
    if (b < -1) { if (hgt(n->r->r) < hgt(n->r->l)) n->r = rotR(n->r); return rotL(n); }
    return n;
}

class IntervalTree {
    Node* root_ = nullptr;
    int size_ = 0;
    static Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->l = insert(n->l, iv); else n->r = insert(n->r, iv);
        return balance(n);
    }
    static Node* eraseNode(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (iv < n->iv) n->l = eraseNode(n->l, iv);
        else if (n->iv < iv) n->r = eraseNode(n->r, iv);
        else if (!n->l) { Node* r = n->r; delete n; return r; }
        else if (!n->r) { Node* l = n->l; delete n; return l; }
        else {
            Node* m = n->r;
            while (m->l) m = m->l;
            n->iv = m->iv;
            n->r = eraseNode(n->r, m->iv);
        }
        return balance(n);
    }
    bool contains(const Interval& iv) const {
        for (Node* n = root_; n;) {
            if (iv == n->iv) return true;
            n = (iv < n->iv) ? n->l : n->r;
        }
        return false;
    }
    void collect(Node* n, int p, vector<Interval>& out) const {
        if (!n || n->maxHi < p) return;
        if (n->iv.first > p) { collect(n->l, p, out); return; }
        if (n->iv.second >= p) out.push_back(n->iv);
        collect(n->l, p, out);
        collect(n->r, p, out);
    }
    void freeAll(Node* n) { if (n) { freeAll(n->l); freeAll(n->r); delete n; } }
public:
    ~IntervalTree() { freeAll(root_); }
    void insert(const Interval& iv) { root_ = insert(root_, iv); ++size_; }
    bool erase(const Interval& iv) {
        if (!contains(iv)) return false;
        root_ = eraseNode(root_, iv); --size_; return true;
    }
    vector<Interval> query(int p) const {
        vector<Interval> out;
        collect(root_, p, out);
        sort(out.begin(), out.end());
        return out;
    }
    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
};

int main() {
    IntervalTree t;
    // Empty tree.
    assert(t.empty() && t.size() == 0);
    assert(t.query(-5).empty() && t.query(100).empty());

    vector<Interval> ivs = {{1, 4}, {5, 7}, {2, 6}, {8, 10}, {-3, -1}};
    for (const auto& iv : ivs) t.insert(iv);
    assert(t.size() == 5 && !t.empty());

    // Interior overlap.
    assert(t.query(3) == vector<Interval>{{1, 4}, {2, 6}});
    // Touching an endpoint counts as overlap.
    assert(t.query(4) == vector<Interval>{{1, 4}, {2, 6}});
    assert(t.query(7) == vector<Interval>{{5, 7}});
    assert(t.query(-1) == vector<Interval>{{-3, -1}});
    assert(t.query(-3) == vector<Interval>{{-3, -1}});
    assert(t.query(10) == vector<Interval>{{8, 10}});
    // No overlap.
    assert(t.query(0).empty());
    assert(t.query(100).empty() && t.query(-100).empty());

    // Erase an existing interval.
    assert(t.erase({5, 7}));
    assert(t.size() == 4);
    assert(t.query(7).empty());
    assert(t.query(6) == vector<Interval>{{2, 6}});
    // Erasing a missing interval is a no-op and reports false.
    assert(!t.erase({5, 7}) && t.size() == 4);

    // Shrink to one interval, then to empty.
    assert(t.erase({-3, -1}) && t.erase({1, 4}) && t.erase({2, 6}));
    assert(t.size() == 1);
    assert(t.query(9) == vector<Interval>{{8, 10}});
    assert(t.query(0).empty());
    assert(t.erase({8, 10}));
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty() && t.query(9).empty());

    // Re-insert after clearing; multiset duplicates and degenerate interval.
    t.insert({3, 3});
    t.insert({3, 3});
    assert(t.size() == 2);
    assert(t.query(3) == vector<Interval>{{3, 3}, {3, 3}});
    assert(t.query(2).empty() && t.query(4).empty());
    assert(t.erase({3, 3}) && t.size() == 1);
    assert(t.query(3) == vector<Interval>{{3, 3}});

    return 0;
}
