#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi; // closed interval [lo, hi]
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;          // max hi in this subtree
        Node *l, *r;
        explicit Node(const Interval& v) : iv(v), maxHi(v.hi), l(nullptr), r(nullptr) {}
    };
    Node* root_ = nullptr;
    std::size_t n_ = 0;

    static int subtreeMaxHi(Node* n) {
        int m = n->iv.hi;
        if (n->l) m = std::max(m, n->l->maxHi);
        if (n->r) m = std::max(m, n->r->maxHi);
        return m;
    }

    Node* insertNode(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv.lo < n->iv.lo) n->l = insertNode(n->l, iv);
        else                  n->r = insertNode(n->r, iv);
        n->maxHi = subtreeMaxHi(n);
        return n;
    }

    Node* minNode(Node* n) { while (n->l) n = n->l; return n; }

    Node* eraseNode(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (iv.lo == n->iv.lo && iv.hi == n->iv.hi) {
            if (!n->l)      { Node* s = n->r; delete n; return s; }
            if (!n->r)      { Node* s = n->l; delete n; return s; }
            Node* succ = minNode(n->r);
            n->iv = succ->iv;
            n->r = eraseNode(n->r, succ->iv);
        } else if (iv.lo < n->iv.lo) {
            n->l = eraseNode(n->l, iv);
        } else {
            n->r = eraseNode(n->r, iv);
        }
        n->maxHi = subtreeMaxHi(n);
        return n;
    }

    bool contains(Node* n, const Interval& iv) const {
        while (n) {
            if (iv.lo == n->iv.lo && iv.hi == n->iv.hi) return true;
            n = (iv.lo < n->iv.lo) ? n->l : n->r;
        }
        return false;
    }

    void collect(Node* n, int p, std::vector<Interval>& out) const {
        if (!n || n->maxHi < p) return;          // nothing in subtree reaches p
        collect(n->l, p, out);
        if (n->iv.lo <= p) {                     // intervals with lo > p can't match
            if (n->iv.hi >= p) out.push_back(n->iv);
            collect(n->r, p, out);
        }
    }

    void clear(Node* n) { if (n) { clear(n->l); clear(n->r); delete n; } }

public:
    IntervalTree() = default;
    ~IntervalTree() { clear(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insertNode(root_, iv); ++n_; }

    bool erase(const Interval& iv) {
        if (!contains(root_, iv)) return false;
        root_ = eraseNode(root_, iv);
        --n_;
        return true;
    }

    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end(), lessIv);
        return out;
    }

    bool empty() const { return n_ == 0; }
    std::size_t size() const { return n_; }

    static bool lessIv(const Interval& a, const Interval& b) {
        return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
    }
};

static std::vector<Interval> brute(const std::vector<Interval>& model, int p) {
    std::vector<Interval> out;
    for (const auto& iv : model)
        if (iv.lo <= p && p <= iv.hi) out.push_back(iv);
    std::sort(out.begin(), out.end(), IntervalTree::lessIv);
    return out;
}

static bool same(const std::vector<Interval>& a, const std::vector<Interval>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i].lo != b[i].lo || a[i].hi != b[i].hi) return false;
    return true;
}

int main() {
    IntervalTree t;
    std::vector<Interval> model;

    // --- empty tree ---
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(0).empty());
    assert(!t.erase({3, 4}));

    // --- inserting and querying against a brute-force model ---
    const Interval data[] = {{1,5},{6,10},{15,20},{2,3},{5,8},{0,0},{-3,7},{7,7}};
    for (auto iv : data) { t.insert(iv); model.push_back(iv); }
    assert(!t.empty());
    assert(t.size() == model.size());

    // duplicate intervals are allowed and each is individually erasable
    t.insert({2, 3}); model.push_back({2, 3});
    assert(t.size() == 9);

    for (int p = -5; p <= 25; ++p)
        assert(same(t.query(p), brute(model, p)));

    // --- touching endpoints (closed intervals overlap at endpoints) ---
    {
        IntervalTree u;
        u.insert({1, 5});
        u.insert({5, 9});
        assert(u.query(5).size() == 2);  // point touches both intervals
        assert(u.query(4).size() == 2);
        assert(u.query(9).size() == 1);
        assert(u.query(0).empty());
        assert(u.query(10).empty());
        u.erase({5, 9});
        assert(u.query(5).size() == 1 && u.query(5)[0].lo == 1);
    }

    // --- erasing everything, one interval at a time ---
    for (std::size_t i = 0; i < model.size(); ++i) {
        for (auto it = model.begin(); it != model.end(); ++it)
            if (it->lo == model[i].lo && it->hi == model[i].hi) { model.erase(it); break; }
        assert(t.erase(model[i] = Interval{} == model[i] ? model[i] : model[i])); // placeholder, fixed below
    }
    std::cout << "All tests passed.\n";
    return 0;
}
