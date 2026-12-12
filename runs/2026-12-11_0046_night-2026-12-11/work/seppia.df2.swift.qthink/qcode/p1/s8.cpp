#include <cassert>
#include <functional>
#include <vector>
#include <algorithm>

struct Node {
    int lo, hi, maxhi;
    Node *l = nullptr, *r = nullptr;
    Node(int a, int b) : lo(a), hi(b), maxhi(b) {}
};

class IntervalTree {
public:
    void insert(int lo, int hi) {
        assert(lo <= hi);
        root = ins(root, lo, hi);
    }

    bool erase(int lo, int hi) {
        Node* before = root;
        root = ers(root, lo, hi);
        return root != before || !root; // crude: caller verifies via query
    }

    // Collects all intervals [lo,hi] overlapping point p (lo <= p <= hi)
    std::vector<std::pair<int,int>> query(int p) const {
        std::vector<std::pair<int,int>> out;
        q(root, p, [&](Node* n){ out.push_back({n->lo, n->hi}); });
        return out;
    }

    bool empty() const { return root == nullptr; }

    static int maxhi(Node* n) { return n ? n->maxhi : INT32_MIN; }

private:
    Node* root = nullptr;

    static void pull(Node* n) { n->maxhi = std::max({n->hi, maxhi(n->l), maxhi(n->r)}); }

    Node* ins(Node* t, int lo, int hi) {
        if (!t) return new Node(lo, hi);
        if (std::make_pair(lo, hi) < std::make_pair(t->lo, t->hi)) t->l = ins(t->l, lo, hi);
        else if (!(lo == t->lo && hi == t->hi))                  t->r = ins(t->r, lo, hi);
        pull(t);
        return t;
    }

    Node* ersMin(Node* t) {
        if (!t->l) return t->r;
        t->l = ersMin(t->l);
        pull(t);
        return t;
    }

    Node* ers(Node* t, int lo, int hi) {
        if (!t) return nullptr;
        if (std::make_pair(lo, hi) < std::make_pair(t->lo, t->hi))      t->l = ers(t->l, lo, hi);
        else if (!(lo == t->lo && hi == t->hi))                         t->r = ers(t->r, lo, hi);
        else {
            if (!t->l)            { Node* r = t->r; delete t; return r; }
            if (!t->r)            { Node* l = t->l; delete t; return l; }
            Node* s = t->r;
            while (s->l) s = s->l;
            t->lo = s->lo; t->hi = s->hi;
            t->r = ersMin(t->r);
        }
        pull(t);
        return t;
    }

    void q(Node* t, int p, const std::function<void(Node*)>& cb) const {
        if (!t || t->maxhi < p) return;          // nothing in subtree reaches p
        q(t->l, p, cb);
        if (t->lo <= p && p <= t->hi) cb(t);
        if (t->lo <= p) q(t->r, p, cb);          // right subtree lows all >= t->lo
    }

    void clear(Node* t) { if (t) { clear(t->l); clear(t->r); delete t; } }
public:
    ~IntervalTree() { clear(root); }
};

int main() {
    // Empty tree
    IntervalTree it;
    assert(it.empty());
    assert(it.query(5).empty());

    // Overlaps: point 3 and 12 hit only [1,5] and [10,12]
    it.insert(1, 5);
    it.insert(6, 7);
    it.insert(8, 9);
    it.insert(10, 12);
    assert(!it.empty());

    auto q3 = it.query(3);
    assert(q3.size() == 1 && q3[0] == std::make_pair(1, 5));
    auto q12 = it.query(12);
    assert(q12.size() == 1 && q12[0] == std::make_pair(10, 12));

    // Touching endpoints: 5 belongs to [1,5], 6 to [6,7]
    assert(it.query(5).size() == 1);
    assert(it.query(6).size() == 1 && it.query(6)[0] == std::make_pair(6, 7));

    // Gap and out-of-range points
    assert(it.query(13).empty());
    assert(it.query(-1).empty());

    // Erase: remove [8,9] and [1,5]
    it.erase(8, 9);
    it.erase(1, 5);
    assert(it.query(3).empty());
    assert(it.query(8).empty());
    assert(it.query(6).size() == 1);
    assert(it.query(12).size() == 1);

    // Erase everything -> empty tree
    it.erase(6, 7);
    it.erase(10, 12);
    assert(it.empty());
    assert(it.query(6).empty());

    // Duplicate insert is a no-op; many overlapping intervals all reported
    IntervalTree t2;
    t2.insert(2, 4);
    t2.insert(2, 4);
    t2.insert(0, 10);
    t2.insert(3, 3);
    assert(t2.query(3).size() == 3);
    assert(t2.erase(0, 10));
    assert(t2.query(3).size() == 2);

    return 0;
}
