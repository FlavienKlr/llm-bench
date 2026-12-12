#include <algorithm>
#include <cassert>
#include <utility>
#include <vector>
using namespace std;

struct Node {
    int lo, hi, maxHi;
    Node *l, *r;
    Node(int a, int b) : lo(a), hi(b), maxHi(b), l(nullptr), r(nullptr) {}
};

class IntervalTree {
public:
    ~IntervalTree() { clear(root_); }
    void insert(int lo, int hi) { assert(lo <= hi); root_ = ins(root_, lo, hi); }
    void erase(int lo, int hi) { root_ = er(root_, lo, hi); }
    bool empty() const { return root_ == nullptr; }

    // All stored intervals [lo,hi] with lo <= p <= hi (touching endpoints count).
    vector<pair<int, int>> queryPoint(int p) const {
        vector<pair<int, int>> out;
        collect(root_, p, out);
        sort(out.begin(), out.end());
        return out;
    }

private:
    Node* root_ = nullptr;

    static void pull(Node* t) {
        t->maxHi = t->hi;
        if (t->l) t->maxHi = max(t->maxHi, t->l->maxHi);
        if (t->r) t->maxHi = max(t->maxHi, t->r->maxHi);
    }

    static Node* ins(Node* t, int lo, int hi) {
        if (!t) return new Node(lo, hi);
        if (lo < t->lo) t->l = ins(t->l, lo, hi);
        else if (lo > t->lo) t->r = ins(t->r, lo, hi);
        else t->hi = max(t->hi, hi);  // same start: keep widest
        pull(t);
        return t;
    }

    static Node* er(Node* t, int lo, int hi) {
        if (!t) return nullptr;
        if (lo < t->lo) { t->l = er(t->l, lo, hi); pull(t); return t; }
        if (lo > t->lo) { t->r = er(t->r, lo, hi); pull(t); return t; }
        if (hi < t->hi) return t;              // exact interval not stored
        if (!t->l) { Node* rc = t->r; delete t; return rc; }
        if (!t->r) { Node* lc = t->l; delete t; return lc; }
        Node* s = t->r;                        // two children: splice successor
        while (s->l) s = s->l;
        t->lo = s->lo;
        t->hi = s->hi;
        t->r = er(t->r, s->lo, s->hi);
        pull(t);
        return t;
    }

    static void collect(const Node* t, int p, vector<pair<int, int>>& out) {
        if (!t || t->maxHi < p) return;
        collect(t->l, p, out);
        if (t->lo <= p && t->hi >= p) out.push_back({t->lo, t->hi});
        if (t->lo <= p) collect(t->r, p, out);  // right subtree only if reachable
    }

    static void clear(Node* t) {
        if (!t) return;
        clear(t->l);
        clear(t->r);
        delete t;
    }
};

int main() {
    // Empty tree.
    IntervalTree t;
    assert(t.empty());
    assert(t.queryPoint(0).empty());
    assert(t.queryPoint(5).empty());
    t.erase(1, 2);  // erase on empty tree must be safe
    assert(t.empty());

    // Basic overlaps.
    t.insert(1, 5);
    t.insert(2, 3);
    t.insert(6, 9);
    t.insert(8, 10);
    t.insert(12, 15);
    assert(!t.empty());
    assert(t.queryPoint(4) == vector<pair<int, int>>({{1, 5}, {2, 3}}));
    assert(t.queryPoint(7) == vector<pair<int, int>>({{6, 9}}));
    assert(t.queryPoint(1) == vector<pair<int, int>>({{1, 5}}));   // endpoint
    assert(t.queryPoint(5) == vector<pair<int, int>>({{1, 5}}));   // endpoint
    assert(t.queryPoint(9) == vector<pair<int, int>>({{6, 9}, {8, 10}}));
    assert(t.queryPoint(0).empty());
    assert(t.queryPoint(11).empty());
    assert(t.queryPoint(20).empty());

    // Touching endpoints count as overlap.
    t.insert(3, 6);
    t.insert(9, 9);
    assert(t.queryPoint(3) == vector<pair<int, int>>({{1, 5}, {2, 3}, {3, 6}}));
    assert(t.queryPoint(6) == vector<pair<int, int>>({{3, 6}, {6, 9}}));
    assert(t.queryPoint(9) == vector<pair<int, int>>({{6, 9}, {8, 10}, {9, 9}}));
    t.erase(9, 9);  // erase a point interval (two-children case path)
    assert(t.queryPoint(9) == vector<pair<int, int>>({{6, 9}, {8, 10}}));

    // Erase leaf / non-existent interval / node with two children.
    t.erase(12, 15);  // leaf
    t.erase(100, 200);  // non-existent: must not change tree
    assert(t.queryPoint(13).empty());
    t.erase(1, 5);  // internal node, then tree must still be correct
    assert(t.queryPoint(4) == vector<pair<int, int>>({{2, 3}}));
    assert(t.queryPoint(7) == vector<pair<int, int>>({{3, 6}, {6, 9}}));
    assert(t.queryPoint(10) == vector<pair<int, int>>({{8, 10}}));
    assert(t.queryPoint(2).empty());

    // Erase everything; tree must end up empty.
    t.erase(2, 3);
    t.erase(3, 6);
    t.erase(6, 9);
    t.erase(8, 10);
    assert(t.empty());
    assert(t.queryPoint(0).empty());

    // Duplicate starts are merged into the widest interval.
    t.insert(5, 7);
    t.insert(5, 12);
    assert(t.queryPoint(10) == vector<pair<int, int>>({{5, 12}}));
    t.erase(5, 7);  // narrower duplicate not stored; tree unchanged
    assert(t.queryPoint(10) == vector<pair<int, int>>({{5, 12}}));

    return 0;
}
