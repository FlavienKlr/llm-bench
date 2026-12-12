// Interval tree (augmented BST over interval low ends) with insert, erase
// and point-overlap query over closed intervals. Self-contained C++17.
#include <cassert>
#include <algorithm>
#include <cstddef>
#include <vector>

struct Interval {
    int lo = 0;
    int hi = 0;
};

inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}
inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}

class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) { root_ = insertRec(root_, iv); ++size_; }

    // Removes one occurrence; returns false if not present.
    bool erase(const Interval& iv) {
        if (!contains(root_, iv)) return false;
        root_ = eraseRec(root_, iv);
        --size_;
        return true;
    }

    // All stored intervals [lo,hi] with lo <= p <= hi, in sorted order.
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        search(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }

private:
    struct Node {
        Interval iv;
        int maxHi;  // max .hi over this subtree
        Node* l = nullptr;
        Node* r = nullptr;
        explicit Node(Interval v) : iv(v), maxHi(v.hi) {}
    };
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static void pull(Node* n) {
        n->maxHi = n->iv.hi;
        if (n->l) n->maxHi = std::max(n->maxHi, n->l->maxHi);
        if (n->r) n->maxHi = std::max(n->maxHi, n->r->maxHi);
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->l);
        destroy(n->r);
        delete n;
    }
    static bool contains(Node* n, const Interval& iv) {
        while (n) {
            if (n->iv == iv) return true;
            n = (iv < n->iv) ? n->l : n->r;
        }
        return false;
    }
    static Node* minNode(Node* n) { while (n->l) n = n->l; return n; }

    static Node* insertRec(Node* n, Interval iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->l = insertRec(n->l, iv);
        else n->r = insertRec(n->r, iv);
        pull(n);
        return n;
    }

    static Node* eraseRec(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (iv < n->iv) n->l = eraseRec(n->l, iv);
        else if (n->iv < iv) n->r = eraseRec(n->r, iv);
        else {
            if (!n->l) { Node* r = n->r; delete n; return r; }
            if (!n->r) { Node* l = n->l; delete n; return l; }
            Node* s = minNode(n->r);
            n->iv = s->iv;
            n->r = eraseRec(n->r, s->iv);
        }
        pull(n);
        return n;
    }

    static void search(Node* n, int p, std::vector<Interval>& out) {
        if (!n) return;
        if (n->l && n->l->maxHi >= p) search(n->l, p, out);
        if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
        if (n->r && n->r->maxHi >= p) search(n->r, p, out);
    }
};

static std::vector<Interval> brute(const std::vector<Interval>& v, int p) {
    std::vector<Interval> w;
    for (const Interval& iv : v)
        if (iv.lo <= p && p <= iv.hi) w.push_back(iv);
    std::sort(w.begin(), w.end());
    return w;
}

int main() {
    // Empty tree.
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty() && t.query(-100).empty() && t.query(1000).empty());
    assert(!t.erase({1, 5}));

    // Overlaps and touching endpoints (closed intervals).
    for (Interval iv : {Interval{1, 10}, Interval{2, 3}, Interval{5, 5},
                        Interval{12, 20}, Interval{3, 5}})
        t.insert(iv);
    assert(t.size() == 5 && !t.empty());
    assert(t.query(6) == (std::vector<Interval>{{1, 10}, {5, 5}}));
    assert(t.query(3) == (std::vector<Interval>{{1, 3}, {1, 10}, {2, 3}}));
    assert(t.query(0).empty());
    assert(t.query(15) == (std::vector<Interval>{{12, 20}}));
    assert(t.query(20) == (std::vector<Interval>{{12, 20}}));

    // Erase existing, missing, and the subtree-max holder.
    assert(!t.erase({7, 7}));
    assert(t.erase({2, 3}));
    assert(t.size() == 4);
    assert(t.query(6) == (std::vector<Interval>{{1, 10}, {5, 5}}));
    assert(t.erase({1, 10}));            // held the running max
    assert(t.query(9).empty());
    assert(t.query(4) == (std::vector<Interval>{{3, 5}, {5, 5}}));
    while (!t.empty()) assert(t.erase(t.query(4).front()));
    assert(t.empty() && t.query(3).empty() && !t.erase({5, 5}));

    // Bulk / brute-force cross-check with deletions interleaved.
    std::vector<Interval> v;
    IntervalTree big;
    for (int i = 0; i < 200; ++i) {
        int lo = (i * 37) % 100;
        v.push_back(Interval{lo, lo + (i % 7)});
        big.insert(v.back());
    }
    assert(big.size() == v.size());
    for (int p = -2; p <= 110; ++p) assert(big.query(p) == brute(v, p));
    std::vector<Interval> kept;
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i % 2) assert(big.erase(v[i]));
        else kept.push_back(v[i]);
    }
    assert(big.size() == kept.size());
    for (int p = -2; p <= 110; ++p) assert(big.query(p) == brute(kept, p));

    // Duplicates survive until each copy is erased.
    IntervalTree dup;
    dup.insert({2, 4});
    dup.insert({2, 4});
    assert(dup.query(3) == (std::vector<Interval>{{2, 4}, {2, 4}}));
    assert(dup.erase({2, 4}));
    assert(dup.query(3) == (std::vector<Interval>{{2, 4}}));
    assert(dup.erase({2, 4}) && dup.empty());
    return 0;
}
