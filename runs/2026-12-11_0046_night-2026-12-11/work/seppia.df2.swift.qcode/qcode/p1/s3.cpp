#include <algorithm>
#include <cassert>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo != o.lo ? lo < o.lo : hi < o.hi; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    int lo, hi, mx;
    std::vector<Node*> ch;
    Node(int l, int h) : lo(l), hi(h), mx(h) {}
};

class IntervalTree {
    Node* root_ = nullptr;
    static void upd(Node* n) { for (auto* c : n->ch) n->mx = std::max(n->mx, c->mx); }
    static Node* clone(Node* n) {
        auto* c = new Node(*n);
        for (auto* ch : n->ch) c->ch.push_back(clone(ch));
        return c;
    }
    static Node* insert(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (hi < n->lo) std::swap(n->ch[0], n->ch[1]);
        if (lo <= n->hi && hi >= n->lo) return n;
        n->ch[hi < n->lo ? 0 : 1] = insert(n->ch[hi < n->lo ? 0 : 1], lo, hi);
        upd(n);
        return n;
    }
    static Node* erase(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        if (lo <= n->hi && hi >= n->lo) return n;
        n->ch[hi < n->lo ? 0 : 1] = erase(n->ch[hi < n->lo ? 0 : 1], lo, hi);
        upd(n);
        if (!n->ch[0] && !n->ch[1]) { delete n; return nullptr; }
        if (n->ch[0] && !n->ch[1]) { auto* s = n->ch[0]; delete n; return s; }
        if (!n->ch[0] && n->ch[1]) { auto* s = n->ch[1]; delete n; return s; }
        Node* p = n->ch[1];
        while (p->ch[0]) p = p->ch[0];
        n->lo = p->lo;
        n->hi = p->hi;
        n->ch[1] = erase(n->ch[1], n->lo, n->hi);
        upd(n);
        return n;
    }
    void collect(Node* n, int pt, std::vector<Interval>& out) {
        if (!n || n->mx < pt) return;
        if (n->lo <= pt && pt <= n->hi) out.push_back({n->lo, n->hi});
        collect(n->ch[0], pt, out);
        collect(n->ch[1], pt, out);
    }
    static void del(Node* n) {
        if (!n) return;
        del(n->ch[0]);
        del(n->ch[1]);
        delete n;
    }

public:
    IntervalTree() = default;
    IntervalTree(IntervalTree&& o) noexcept : root_(o.root_) { o.root_ = nullptr; }
    ~IntervalTree() { del(root_); }
    void insert(int lo, int hi) { root_ = insert(root_, lo, hi); }
    bool erase(int lo, int hi) {
        auto* old = clone(root_);
        auto* nr = erase(root_, lo, hi);
        if (nr == old) return false;
        del(root_);
        root_ = nr;
        return true;
    }
    std::vector<Interval> query(int pt) {
        std::vector<Interval> out;
        collect(root_, pt, out);
        return out;
    }
};

static bool contains(std::vector<Interval>& v, Interval i) {
    return std::find(v.begin(), v.end(), i) != v.end();
}

int main() {
    // Overlaps and empty tree
    {
        IntervalTree t;
        assert(t.query(0).empty());
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 12);
        auto r = t.query(4);
        assert(contains(r, {1, 5}) && contains(r, {3, 8}));
        assert(!contains(r, {10, 12}));
    }
    // Touching endpoints
    {
        IntervalTree t;
        t.insert(1, 3);
        t.insert(5, 7);
        assert(t.query(3).size() == 1);
        assert(t.query(4).empty());
        assert(t.query(5).size() == 1);
    }
    // Erase
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(6, 10);
        assert(!t.erase(2, 4));
        assert(t.erase(3, 8));
        auto r = t.query(7);
        assert(r.size() == 2);
        assert(!contains(r, {3, 8}));
        assert(t.erase(6, 10));
        auto r2 = t.query(7);
        assert(r2.size() == 1 && contains(r2, {1, 5}));
    }
    return 0;
}
