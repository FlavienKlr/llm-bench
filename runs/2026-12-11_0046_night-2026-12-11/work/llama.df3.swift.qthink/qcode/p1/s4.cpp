#include <cassert>
#include <climits>
#include <random>
#include <utility>
#include <vector>
#include <algorithm>

struct Node {
    int lo, hi, mx, pri;
    Node *l = nullptr, *r = nullptr;
    Node(int a, int b, int p) : lo(a), hi(b), mx(b), pri(p) {}
};

static int mxOf(const Node* t) { return t ? t->mx : INT_MIN; }
static void upd(Node* t) { t->mx = std::max(t->hi, std::max(mxOf(t->l), mxOf(t->r))); }

static void rotR(Node*& t) { Node* l = t->l; t->l = l->r; l->r = t; upd(t); t = l; }
static void rotL(Node*& t) { Node* r = t->r; t->r = r->l; r->l = t; upd(t); t = r; }

static Node* merge(Node* a, Node* b) {
    if (!a) return b;
    if (!b) return a;
    if (a->pri > b->pri) { a->r = merge(a->r, b); upd(a); return a; }
    b->l = merge(a, b->l); upd(b); return b;
}

class IntervalTree {
    Node* root_ = nullptr;
    int cnt_ = 0;
    std::mt19937 rng_{12345};

    void insert(Node*& t, Node* n) {
        if (!t) { t = n; ++cnt_; return; }
        if (n->pri > t->pri) {                     // push n down past t
            if (std::pair(n->lo, n->hi) < std::pair(t->lo, t->hi)) rotR(t);
            else rotL(t);
            insert(t, n);
        } else {
            if (std::pair(n->lo, n->hi) < std::pair(t->lo, t->hi)) insert(t->l, n);
            else insert(t->r, n);
            upd(t);
        }
    }

    void eraseRec(Node*& t, int lo, int hi, bool& done) {
        if (!t || done) return;
        if (t->lo > lo) { eraseRec(t->l, lo, hi, done); upd(t); return; }
        if (t->lo == lo) {
            if (t->hi == hi && !done) {            // found one matching instance
                done = true; --cnt_;
                t = merge(t->l, t->r);
                return;
            }
            eraseRec(t->l, lo, hi, done);
            if (!done) eraseRec(t->r, lo, hi, done);
            if (t) upd(t);
        }
    }

    void collect(Node* t, int p, std::vector<std::pair<int,int>>& out) const {
        if (!t) return;
        if (t->l && t->l->mx >= p) collect(t->l, p, out);
        if (t->lo <= p && t->hi >= p) out.push_back({t->lo, t->hi});
        if (t->r && t->lo <= p && t->r->mx >= p) collect(t->r, p, out);
    }

public:
    ~IntervalTree() {
        // free nodes
        struct F { static void go(Node* t) { if (t) { go(t->l); go(t->r); delete t; } } };
        F::go(root_);
    }

    void insert(int lo, int hi) { assert(lo <= hi); insert(root_, new Node(lo, hi, rng_())); }

    bool erase(int lo, int hi) {
        bool done = false;
        eraseRec(root_, lo, hi, done);
        return done;
    }

    std::vector<std::pair<int,int>> queryPoint(int p) const {
        std::vector<std::pair<int,int>> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    int size() const { return cnt_; }
    bool empty() const { return cnt_ == 0; }
};

int main() {
    IntervalTree t;

    // empty tree
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.queryPoint(0).empty());
    assert(t.queryPoint(42).empty());
    assert(!t.erase(1, 2));                       // erase on empty is a no-op
    assert(t.empty());

    t.insert(1, 5);
    t.insert(2, 3);
    t.insert(6, 10);
    t.insert(10, 10);                             // single point interval
    t.insert(-3, 0);
    t.insert(5, 5);                               // duplicate-friendly / touching
    assert(t.size() == 6);

    // interior overlap
    auto a = t.queryPoint(3);
    assert((a == std::vector<std::pair<int,int>>{{1,5},{2,3}}));

    // touching endpoints count as overlap
    auto b = t.queryPoint(5);
    assert((b == std::vector<std::pair<int,int>>{{1,5},{5,5}}));
    auto c = t.queryPoint(0);
    assert((c == std::vector<std::pair<int,int>>{{-3,0}}));
    auto d = t.queryPoint(10);
    assert((d == std::vector<std::pair<int,int>>{{6,10},{10,10}}));

    // just past an endpoint: no overlap
    assert(t.queryPoint(-4).empty());
    assert(t.queryPoint(1).size() == 1);
    assert(t.queryPoint(4).size() == 1);          // only [1,5] covers 4
    assert(t.queryPoint(11).empty());

    // erase reduces results
    assert(t.erase(2, 3));
    assert(t.size() == 5);
    assert(t.queryPoint(3) == std::vector<std::pair<int,int>>{{1,5}});
    assert(!t.erase(2, 3));                       // second erase fails
    assert(t.size() == 5);

    // erase everything, including the point intervals
    assert(t.erase(1, 5));
    assert(t.erase(5, 5));
    assert(t.erase(6, 10));
    assert(t.erase(10, 10));
    assert(t.erase(-3, 0));
    assert(t.empty());
    assert(t.queryPoint(5).empty());

    return 0;
}
