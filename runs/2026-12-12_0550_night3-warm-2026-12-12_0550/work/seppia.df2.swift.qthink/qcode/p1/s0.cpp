#include <cassert>
#include <algorithm>
#include <iostream>
#include <utility>
#include <vector>

struct Node {
    int lo, hi, maxHi;
    Node *l = nullptr, *r = nullptr;
    Node(int a, int b) : lo(a), hi(b), maxHi(b) {}
};

class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { clear(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) { assert(lo <= hi); root = insert(root, lo, hi); }

    // true if an identical interval [lo,hi] was removed
    bool erase(int lo, int hi) {
        bool found = contains(root, lo, hi);
        if (found) root = erase(root, lo, hi);
        return found;
    }

    std::vector<std::pair<int,int>> query(int x) const {
        std::vector<std::pair<int,int>> out;
        collect(root, x, out);
        return out;
    }

    bool contains(int x) const { return contains(root, x); }
    int size() const { return n; }
    bool empty() const { return n == 0; }

private:
    Node *root = nullptr;
    int n = 0;

    static Node* pull(Node* p) {
        p->maxHi = p->hi;
        if (p->l) p->maxHi = std::max(p->maxHi, p->l->maxHi);
        if (p->r) p->maxHi = std::max(p->maxHi, p->r->maxHi);
        return p;
    }

    static Node* insert(Node* p, int lo, int hi) {
        if (!p) return new Node(lo, hi);
        if (std::make_pair(lo, hi) <= std::make_pair(p->lo, p->hi)) p->l = insert(p->l, lo, hi);
        else p->r = insert(p->r, lo, hi);
        return pull(p);
    }

    static bool contains(Node* p, int lo, int hi) {
        while (p) {
            auto key = std::make_pair(lo, hi), k = std::make_pair(p->lo, p->hi);
            if (key == k) return true;
            p = (key < k) ? p->l : p->r;
        }
        return false;
    }

    bool contains(Node* p, int x) const {
        while (p) {
            if (x < p->lo) p = p->l;
            else if (x > p->maxHi) return false;
            else p = p->r;   // p->lo <= x <= p->maxHi : may overlap
        }
        return false;
    }

    Node* erase(Node* p, int lo, int hi) {
        if (!p) return nullptr;
        bool goLeft = std::make_pair(lo, hi) < std::make_pair(p->lo, p->hi);
        bool goRight = !goLeft;
        if (p->lo == lo && p->hi == hi) {
            if (!p->l) { Node* r = p->r; delete p; --n; return r; }
            if (!p->r) { Node* l = p->l; delete p; --n; return l; }
            Node* s = p->r;
            while (s->l) s = s->l;
            p->lo = s->lo; p->hi = s->hi;
            p->r = erase(p->r, s->lo, s->hi);
        } else {
            Node*& nxt = goLeft ? p->l : p->r;
            nxt = erase(nxt, lo, hi);
            (void)goRight;
        }
        return pull(p);
    }

    void collect(Node* p, int x, std::vector<std::pair<int,int>>& out) const {
        if (!p) return;
        if (p->lo > x) return;                  // nothing to the right overlaps x
        if (p->hi >= x) out.push_back({p->lo, p->hi});
        collect(p->l, x, out);
        if (p->r && p->r->maxHi >= x) collect(p->r, x, out);
        else if (!p->r) { /* nothing */ }
    }

    static void clear(Node* p) {
        if (!p) return;
        clear(p->l); clear(p->r); delete p;
    }
};

int main() {
    IntervalTree t;

    // empty tree
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(0).empty());
    assert(t.contains(5) == false);
    assert(t.erase(1, 2) == false);

    t.insert(1, 5);
    t.insert(2, 3);
    t.insert(6, 9);
    t.insert(10, 12);
    t.insert(11, 11);
    assert(t.size() == 5);

    // point inside exactly one interval
    auto q = t.query(4);
    assert(q.size() == 1);
    assert(q[0] == std::make_pair(1, 5));

    // point inside two intervals
    q = t.query(2);
    assert(q.size() == 2);

    // touching endpoints (inclusive semantics)
    assert(t.query(1).size() == 1);   // left endpoint of [1,5]
    assert(t.query(5).size() == 1);   // right endpoint of [1,5]
    assert(t.query(3).size() == 1);   // right endpoint of [2,3]
    assert(t.query(6).size() == 1);   // left endpoint of [6,9]
    assert(t.query(12).size() == 1);  // right endpoint of [10,12]
    assert(t.query(11).size() == 2);  // [10,12] and degenerate [11,11]

    // gaps and out of range
    assert(t.query(0).empty());
    assert(t.query(13).empty());
    assert(t.query(9).size() == 1);
    assert(t.query(7).size() == 1);
    assert(t.contains(11) == true);
    assert(t.contains(0) == false);

    // erase existing intervals
    assert(t.erase(2, 3) == true);
    assert(t.size() == 4);
    assert(t.query(2).size() == 1);
    assert(t.query(3).size() == 1);

    assert(t.erase(11, 11) == true);
    assert(t.query(11).size() == 1);

    // erase non-existent
    assert(t.erase(2, 3) == false);
    assert(t.erase(0, 0) == false);

    // erase from internal / root positions, then re-check everything
    assert(t.erase(1, 5) == true);
    assert(t.erase(6, 9) == true);
    assert(t.query(4).empty());
    assert(t.query(7).empty());
    assert(t.query(10).size() == 1);
    assert(t.query(12).size() == 1);
    assert(t.size() == 2);

    // erase everything, tree becomes empty again
    assert(t.erase(10, 12) == true);
    assert(t.erase(10, 12) == false);
    assert(t.empty());
    assert(t.query(11).empty());
    assert(!t.contains(11));

    // duplicates and re-use after full erase
    IntervalTree u;
    u.insert(3, 3);
    u.insert(3, 3);
    u.insert(3, 3);
    assert(u.size() == 3);
    assert(u.query(3).size() == 3);
    assert(u.erase(3, 3) == true);
    assert(u.size() == 2);
    assert(u.query(3).size() == 2);
    assert(u.erase(3, 3) && u.erase(3, 3));
    assert(u.empty());
    assert(u.query(3).empty());

    // larger stress: alternating overlaps
    IntervalTree s;
    for (int i = 0; i < 50; ++i) s.insert(i * 2, i * 2 + 5);
    for (int x = -1; x < 105; ++x) {
        std::size_t expect = 0;
        for (int i = 0; i < 50; ++i)
            if (i * 2 <= x && x <= i * 2 + 5) ++expect;
        assert(s.query(x).size() == expect);
    }
    for (int i = 49; i >= 0; --i) assert(s.erase(i * 2, i * 2 + 5));
    assert(s.empty());

    std::cout << "all tests passed\n";
    return 0;
}
