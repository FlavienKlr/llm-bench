#include <algorithm>
#include <cassert>
#include <climits>
#include <utility>
#include <vector>

// Interval tree: a BST over (lo, hi) keys augmented with the max hi of each
// subtree. Intervals are closed: [lo, hi]; point p is hit iff lo <= p <= hi.
class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root_ = insert(root_, lo, hi);
    }

    bool erase(int lo, int hi) {
        if (!contains(root_, lo, hi)) return false;
        root_ = erase(root_, lo, hi);
        return true;
    }

    std::vector<std::pair<int, int>> query(int p) const {
        std::vector<std::pair<int, int>> out;
        stab(root_, p, out);
        return out;
    }

private:
    struct Node {
        int lo, hi, maxHi;
        Node *l = nullptr, *r = nullptr;
        Node(int lo_, int hi_) : lo(lo_), hi(hi_), maxHi(hi_) {}
    };
    Node* root_ = nullptr;

    static bool lt(int alo, int ahi, int blo, int bhi) {
        return alo != blo ? alo < blo : ahi < bhi;
    }
    static int mx(const Node* t) { return t ? t->maxHi : INT_MIN; }
    static void destroy(Node* t) {
        if (t) { destroy(t->l); destroy(t->r); delete t; }
    }

    Node* insert(Node* t, int lo, int hi) {
        if (!t) return new Node(lo, hi);
        if (lt(lo, hi, t->lo, t->hi)) t->l = insert(t->l, lo, hi);
        else t->r = insert(t->r, lo, hi);
        t->maxHi = std::max(t->maxHi, hi);
        return t;
    }

    bool contains(const Node* t, int lo, int hi) const {
        while (t) {
            if (t->lo == lo && t->hi == hi) return true;
            if (lt(lo, hi, t->lo, t->hi)) t = t->l; else t = t->r;
        }
        return false;
    }

    Node* erase(Node* t, int lo, int hi) {
        if (!t) return nullptr;
        if (t->lo == lo && t->hi == hi) {
            if (!t->l) { Node* n = t->r; delete t; return n; }
            if (!t->r) { Node* n = t->l; delete t; return n; }
            Node* s = t->r;  // replace with in-order successor
            while (s->l) s = s->l;
            t->lo = s->lo;
            t->hi = s->hi;
            t->r = erase(t->r, s->lo, s->hi);
        } else if (lt(lo, hi, t->lo, t->hi)) {
            t->l = erase(t->l, lo, hi);
        } else {
            t->r = erase(t->r, lo, hi);
        }
        t->maxHi = std::max(t->hi, std::max(mx(t->l), mx(t->r)));
        return t;
    }

    void stab(const Node* t, int p, std::vector<std::pair<int, int>>& out) const {
        if (!t || t->maxHi < p) return;
        if (t->lo <= p) {
            stab(t->l, p, out);
            if (t->hi >= p) out.push_back({t->lo, t->hi});
            stab(t->r, p, out);
        } else {
            stab(t->l, p, out);  // right subtree has lo >= t->lo > p, cannot hit p
        }
    }
};

int main() {
    using Iv = std::pair<int, int>;
    auto has = [](const std::vector<Iv>& v, int lo, int hi) {
        return std::find(v.begin(), v.end(), Iv(lo, hi)) != v.end();
    };
    auto cnt = [](const std::vector<Iv>& v, int lo, int hi) {
        return (int)std::count(v.begin(), v.end(), Iv(lo, hi));
    };

    IntervalTree t;
    assert(t.query(0).empty());   // empty tree
    assert(!t.erase(1, 2));       // erase from empty tree

    t.insert(5, 10);
    t.insert(1, 3);
    t.insert(6, 6);
    t.insert(10, 20);
    t.insert(3, 8);

    std::vector<Iv> r;

    r = t.query(2);               // only [1,3]
    assert(r.size() == 1 && has(r, 1, 3));

    r = t.query(7);               // [5,10], [6,6], [3,8]
    assert(r.size() == 3 && has(r, 5, 10) && has(r, 6, 6) && has(r, 3, 8));

    r = t.query(10);              // touching endpoints: [5,10], [10,20]
    assert(r.size() == 2 && has(r, 5, 10) && has(r, 10, 20));

    r = t.query(3);               // touching endpoints: [1,3], [3,8]
    assert(r.size() == 2 && has(r, 1, 3) && has(r, 3, 8));

    assert(t.query(0).empty() && t.query(100).empty());  // miss everything

    assert(t.erase(6, 6));
    r = t.query(6);
    assert(r.size() == 2 && has(r, 5, 10) && has(r, 3, 8));

    assert(t.erase(10, 20));
    r = t.query(10);
    assert(r.size() == 1 && has(r, 5, 10));

    assert(!t.erase(7, 7));       // nonexistent erase is a no-op
    r = t.query(7);
    assert(r.size() == 2 && has(r, 5, 10) && has(r, 3, 8));

    t.insert(4, 9);               // duplicates
    t.insert(4, 9);
    r = t.query(9);
    assert(r.size() == 3 && cnt(r, 4, 9) == 2 && cnt(r, 5, 10) == 1);
    assert(t.erase(4, 9));
    r = t.query(9);
    assert(cnt(r, 4, 9) == 1);
    assert(t.erase(4, 9));
    assert(!t.erase(4, 9));

    assert(t.erase(5, 10) && t.erase(1, 3) && t.erase(3, 8));
    assert(t.query(5).empty());   // empty again
    assert(!t.erase(5, 10));

    return 0;
}
