#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo = 0, hi = 0;
    bool contains(int p) const { return lo <= p && p <= hi; }
    bool operator<(const Interval& o) const { return lo != o.lo ? lo < o.lo : hi < o.hi; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

// Interval tree: BST keyed on (lo, hi); each node caches the max hi in its subtree.
class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        Node* left = nullptr;
        Node* right = nullptr;
        Node* up = nullptr;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi) {}
    };
    Node* root_ = nullptr;
    int size_ = 0;

    static void fixMax(Node* n) {
        while (n) {
            int m = n->iv.hi;
            if (n->left) m = std::max(m, n->left->maxHi);
            if (n->right) m = std::max(m, n->right->maxHi);
            if (m == n->maxHi) return;
            n->maxHi = m;
            n = n->up;
        }
    }
    static void collect(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHi < p) return;                 // whole subtree ends before p
        collect(n->left, p, out);
        if (n->iv.contains(p)) out.push_back(n->iv);
        if (n->iv.lo <= p) collect(n->right, p, out);  // right-side lo's are >= n->iv.lo
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

public:
    void insert(const Interval& iv) {
        Node* n = new Node(iv);
        if (!root_) { root_ = n; ++size_; return; }
        Node* cur = root_;
        Node* par = nullptr;
        while (true) {
            par = cur;
            cur->maxHi = std::max(cur->maxHi, iv.hi);
            if (iv < cur->iv) {
                if (!cur->left) { cur->left = n; break; }
                cur = cur->left;
            } else {
                if (!cur->right) { cur->right = n; break; }
                cur = cur->right;
            }
        }
        n->up = par;
        ++size_;
    }

    bool erase(const Interval& iv) {
        Node* z = root_;
        while (z && !(z->iv == iv)) z = (iv < z->iv) ? z->left : z->right;
        if (!z) return false;
        Node* fixFrom;
        if (z->left && z->right) {
            Node* s = z->right;
            while (s->left) s = s->left;   // in-order successor
            z->iv = s->iv;                 // move successor's interval into z
            fixFrom = s->up;
            Node* sc = s->right;           // s has no left child
            s->up->left = sc;
            if (sc) sc->up = s->up;
            delete s;
        } else {
            Node* child = z->left ? z->left : z->right;
            if (z->up) {
                if (z->up->left == z) z->up->left = child; else z->up->right = child;
            } else root_ = child;
            if (child) child->up = z->up;
            fixFrom = z->up;
            delete z;
        }
        fixMax(fixFrom);
        --size_;
        return true;
    }

    std::vector<Interval> query(int p) const {  // all intervals with lo <= p <= hi
        std::vector<Interval> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
    ~IntervalTree() { destroy(root_); }
};

static bool has(const std::vector<Interval>& v, int lo, int hi) {
    for (const Interval& iv : v) if (iv == Interval{lo, hi}) return true;
    return false;
}

int main() {
    // empty tree
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty() && t.query(-999).empty());
    assert(!t.erase(Interval{3, 4}));

    // overlaps and touching endpoints
    t.insert(Interval{1, 20});
    t.insert(Interval{2, 3});
    t.insert(Interval{7, 10});
    t.insert(Interval{15, 18});
    t.insert(Interval{5, 5});   // degenerate interval
    t.insert(Interval{10, 10});
    assert(t.size() == 6);

    auto r = t.query(2);        // strictly inside two intervals
    assert(r.size() == 2 && has(r, 1, 20) && has(r, 2, 3));
    r = t.query(5);             // both endpoints of [5,5]
    assert(r.size() == 2 && has(r, 1, 20) && has(r, 5, 5));
    r = t.query(7);             // low endpoint of [7,10]
    assert(r.size() == 2 && has(r, 1, 20) && has(r, 7, 10));
    r = t.query(10);            // high endpoint of [7,10] and [10,10]
    assert(r.size() == 3 && has(r, 1, 20) && has(r, 7, 10) && has(r, 10, 10));
    assert(t.query(4).size() == 1);
    assert(t.query(0).empty() && t.query(21).empty());

    // erase keeps the tree correct
    assert(t.erase(Interval{1, 20}));
    assert(!t.erase(Interval{1, 20}));
    assert(t.size() == 5);
    r = t.query(2);
    assert(r.size() == 1 && has(r, 2, 3));
    assert(t.erase(Interval{2, 3}));
    assert(!t.erase(Interval{99, 99}));
    r = t.query(15);
    assert(r.size() == 1 && has(r, 15, 18));

    // duplicates
    t.insert(Interval{5, 5});
    assert(t.size() == 5 && t.query(5).size() == 2);
    t.insert(Interval{5, 5});
    assert(t.size() == 6 && t.query(5).size() == 3);
    assert(t.erase(Interval{5, 5}));
    assert(t.size() == 5 && t.query(5).size() == 2);
    // erase everything again
    assert(t.erase(Interval{5, 5}));
    assert(t.erase(Interval{5, 5}));
    assert(t.erase(Interval{7, 10}));
    assert(t.erase(Interval{15, 18}));
    assert(t.erase(Interval{10, 10}));
    assert(t.empty() && t.size() == 0 && t.query(5).empty());

    // erase interval holding the global max hi; neighbors must survive
    IntervalTree u;
    u.insert(Interval{0, 1000});
    u.insert(Interval{500, 600});
    u.insert(Interval{600, 700});
    assert(u.query(600).size() == 3);
    assert(u.erase(Interval{0, 1000}));
    r = u.query(600);
    assert(r.size() == 2 && has(r, 500, 600) && has(r, 600, 700));

    // erase a node with two children (successor splice)
    IntervalTree v;
    v.insert(Interval{500, 600});
    v.insert(Interval{300, 350});
    v.insert(Interval{700, 800});
    v.insert(Interval{650, 660});
    assert(v.erase(Interval{500, 600}));
    assert(v.size() == 3 && v.query(550).empty());
    r = v.query(320);
    assert(r.size() == 1 && has(r, 300, 350));
    r = v.query(655);
    assert(r.size() == 1 && has(r, 650, 660));
    assert(v.erase(Interval{300, 350}));
    assert(v.erase(Interval{700, 800}));
    assert(v.erase(Interval{650, 660}));
    assert(v.empty());

    std::cout << "All tests passed.\n";
    return 0;
}
