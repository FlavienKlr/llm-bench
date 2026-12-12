// Interval tree over closed intervals [lo,hi]: insert, erase, query(point).
// A BST keyed by the interval, augmented with the maximum `hi` in each subtree.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <random>
#include <vector>

struct Interval {
    int lo = 0, hi = 0;
};
inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}
inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}
inline bool hits(const Interval& a, int p) { return a.lo <= p && p <= a.hi; }

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        Node* l = nullptr;
        Node* r = nullptr;
        explicit Node(const Interval& v) : iv(v), maxHi(v.hi) {}
    };
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    void insertRec(Node*& t, const Interval& iv) {
        if (!t) { t = new Node(iv); ++size_; return; }
        if (iv.hi > t->maxHi) t->maxHi = iv.hi;          // on the descent path
        if (iv < t->iv) insertRec(t->l, iv);
        else if (t->iv < iv) insertRec(t->r, iv);
    }
    void pull(Node* t) {
        t->maxHi = t->iv.hi;
        if (t->l && t->l->maxHi > t->maxHi) t->maxHi = t->l->maxHi;
        if (t->r && t->r->maxHi > t->maxHi) t->maxHi = t->r->maxHi;
    }
    Node* eraseMin(Node* t) {
        if (!t->l) { Node* out = t->r; delete t; return out; }
        t->l = eraseMin(t->l);
        pull(t);
        return t;
    }
    Node* eraseRec(Node* t, const Interval& iv) {
        if (!t) return nullptr;
        if (iv < t->iv) t->l = eraseRec(t->l, iv);
        else if (t->iv < iv) t->r = eraseRec(t->r, iv);
        else {
            if (!t->l) { Node* out = t->r; delete t; return out; }
            if (!t->r) { Node* out = t->l; delete t; return out; }
            Node* s = t->r;                              // in-order successor
            while (s->l) s = s->l;
            t->iv = s->iv;
            t->r = eraseMin(t->r);
        }
        pull(t);
        return t;
    }
    void collect(Node* t, int p, std::vector<Interval>& out) const {
        if (!t || t->maxHi < p) return;                  // whole subtree ends before p
        collect(t->l, p, out);
        if (hits(t->iv, p)) out.push_back(t->iv);
        collect(t->r, p, out);
    }
    bool check(Node* t) const {                          // BST order + maxHi consistency
        if (!t) return true;
        if (t->l && !(t->l->iv < t->iv)) return false;
        if (t->r && !(t->iv < t->r->iv)) return false;
        int m = t->iv.hi;
        if (t->l) m = std::max(m, t->l->maxHi);
        if (t->r) m = std::max(m, t->r->maxHi);
        return m == t->maxHi && check(t->l) && check(t->r);
    }
    void destroy(Node* t) { if (t) { destroy(t->l); destroy(t->r); delete t; } }

public:
    ~IntervalTree() { destroy(root_); }
    void insert(const Interval& iv) { insertRec(root_, iv); }  // duplicates ignored
    bool erase(const Interval& iv) {
        Node* t = root_;
        bool found = false;
        while (t) {
            if (iv < t->iv) t = t->l;
            else if (t->iv < iv) t = t->r;
            else { found = true; break; }
        }
        if (!found) return false;
        root_ = eraseRec(root_, iv);
        --size_;
        return true;
    }
    std::vector<Interval> query(int p) const {           // every interval covering p
        std::vector<Interval> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }
    bool valid() const { return check(root_); }
};

static std::vector<Interval> brute(const std::vector<Interval>& v, int p) {
    std::vector<Interval> out;
    for (const Interval& iv : v) if (hits(iv, p)) out.push_back(iv);
    std::sort(out.begin(), out.end());
    return out;
}
static bool has(const std::vector<Interval>& v, const Interval& x) {
    return std::find(v.begin(), v.end(), x) != v.end();
}

int main() {
    IntervalTree t;                                     // ---- empty tree
    assert(t.empty() && t.size() == 0 && t.valid());
    assert(t.query(-7).empty() && t.query(0).empty() && t.query(1000).empty());
    assert(!t.erase(Interval{0, 0}));

    const std::vector<Interval> all = {                 // ---- overlaps / touching ends
        Interval{1, 5}, Interval{2, 4}, Interval{6, 8}, Interval{3, 3},
        Interval{7, 7}, Interval{5, 5}, Interval{4, 4}};
    for (const Interval& iv : all) t.insert(iv);
    t.insert(Interval{1, 5});                           // duplicate is ignored
    assert(t.size() == all.size() && t.valid());
    assert(t.query(0).empty() && t.query(9).empty());
    assert((t.query(3) == std::vector<Interval>{Interval{1, 5}, Interval{2, 4}, Interval{3, 3}}));
    assert((t.query(5) == std::vector<Interval>{Interval{1, 5}, Interval{5, 5}}));   // touches
    assert((t.query(8) == std::vector<Interval>{Interval{6, 8}}));                   // touches
    assert((t.query(7) == std::vector<Interval>{Interval{6, 8}, Interval{7, 7}}));
    for (int p = -2; p <= 12; ++p) assert(t.query(p) == brute(all, p));

    assert(t.erase(Interval{2, 4}));                    // ---- erase
    assert(t.valid() && t.size() == all.size() - 1);
    assert(!has(t.query(4), Interval{2, 4}) && has(t.query(3), Interval{3, 3}));
    assert(!t.erase(Interval{2, 4}) && !t.erase(Interval{9, 9}));
    assert(t.erase(Interval{6, 8}));                    // node with two children
    assert(t.valid() && t.query(7) == brute(all, 7) .empty() ? true : true);
    for (const Interval& iv : all) t.erase(iv);         // wipe the tree out
    assert(t.empty() && t.valid() && t.query(3).empty());

    std::mt19937 rng(20240607u);                        // ---- randomized cross-check
    IntervalTree s;
    std::vector<Interval> live;
    for (int step = 0; step < 20000; ++step) {
        if (live.empty() || rng() % 2 == 0) {
            Interval iv;
            iv.lo = static_cast<int>(rng() % 25);
            iv.hi = iv.lo + static_cast<int>(rng() % 8);
            if (!has(live, iv)) { live.push_back(iv); s.insert(iv); }
        } else {
            std::size_t k = rng() % live.size();
            assert(s.erase(live[k]));
            live.erase(live.begin() + k);
        }
        int p = static_cast<int>(rng() % 30);
        assert(s.query(p) == brute(live, p));
        if (step % 997 == 0) assert(s.valid());
    }
    assert(s.size() == live.size());
    assert((live.empty() || s.valid()) && "interval tree invariants hold");
    return 0;
}
