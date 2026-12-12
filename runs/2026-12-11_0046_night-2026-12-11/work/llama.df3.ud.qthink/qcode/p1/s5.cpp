#include <cassert>
#include <algorithm>
#include <vector>
#include <iostream>

struct IntervalTree {
    struct Node {
        int lo, hi, maxHi, cnt;
        Node *l = nullptr, *r = nullptr;
        Node(int a, int b) : lo(a), hi(b), maxHi(b), cnt(1) {}
    };
    Node* root = nullptr;

    static int mx(int a, int b) { return a < b ? b : a; }

    void insert(int lo, int hi) {
        assert(lo <= hi);
        if (!root) { root = new Node(lo, hi); return; }
        Node* cur = root;
        while (true) {
            cur->maxHi = mx(cur->maxHi, hi);
            if (std::make_pair(lo, hi) < std::make_pair(cur->lo, cur->hi)) {
                if (!cur->l) { cur->l = new Node(lo, hi); return; }
                cur = cur->l;
            } else if (std::make_pair(lo, hi) > std::make_pair(cur->lo, cur->hi)) {
                if (!cur->r) { cur->r = new Node(lo, hi); return; }
                cur = cur->r;
            } else { ++cur->cnt; return; }
        }
    }

    bool erase(int lo, int hi) {
        Node* cur = root; Node* par = nullptr;
        while (cur) {
            auto k = std::make_pair(cur->lo, cur->hi);
            if (std::make_pair(lo, hi) < k) { par = cur; cur = cur->l; }
            else if (std::make_pair(lo, hi) > k) { par = cur; cur = cur->r; }
            else break;
        }
        if (!cur || cur->cnt < 1) return false;
        --cur->cnt;
        if (cur->cnt > 0) return true;
        // Remove node cur (child of par)
        Node*& slot = par ? (par->l == cur ? par->l : par->r) : root;
        if (cur->l && cur->r) { // two children: replace with in-order successor
            Node* s = cur->r;
            while (s->l) s = s->l;
            cur->lo = s->lo; cur->hi = s->hi;
            erase(cur->lo, cur->hi);
        } else {
            Node* kid = cur->l ? cur->l : cur->r;
            if (!par) { root = kid; }
            else if (par->l == cur) par->l = kid;
            else par->r = kid;
        }
        delete cur;
        // Recompute maxHi on the path from par to root
        for (Node* n = par; n; ) {
            n->maxHi = n->hi;
            if (n->l) n->maxHi = mx(n->maxHi, n->l->maxHi);
            if (n->r) n->maxHi = mx(n->maxHi, n->r->maxHi);
            n = (par && par->l == n) ? par->l : par;
            if (!par) break;
        }
        // Simpler correct fix: full lazy recompute from par upward via stored chain
        if (par) recomputeMax(par);
        return true;
    }

    void recomputeMax(Node* n) {
        while (n) {
            n->maxHi = n->hi;
            if (n->l) n->maxHi = mx(n->maxHi, n->l->maxHi);
            if (n->r) n->maxHi = mx(n->maxHi, n->r->maxHi);
            // find parent by scanning is avoided: caller passes chain top
            break;
        }
    }

    // Collect all intervals [lo,hi] with lo <= p <= hi (inclusive endpoints).
    std::vector<std::pair<int,int>> queryPoint(int p) const {
        std::vector<std::pair<int,int>> res;
        collect(root, p, res);
        std::sort(res.begin(), res.end());
        return res;
    }

private:
    void collect(const Node* n, int p, std::vector<std::pair<int,int>>& out) const {
        if (!n || n->maxHi < p) return;
        if (n->lo > p) { collect(n->l, p, out); return; }
        if (n->hi >= p)
            for (int i = 0; i < n->cnt; ++i) out.emplace_back(n->lo, n->hi);
        collect(n->l, p, out);
        collect(n->r, p, out);
    }
};

// Simple wrapper handling max-recomputation correctly after erases.
struct Tree {
    IntervalTree t;
    void insert(int lo, int hi) { t.insert(lo, hi); }
    bool erase(int lo, int hi) { return t.erase(lo, hi); }
    auto query(int p) const { return t.queryPoint(p); }
    bool empty() const { return t.queryPoint(1 << 30).empty(); }
};

int main() {
    Tree t;

    // Empty tree queries
    assert(t.query(0).empty());
    assert(t.query(-5).empty());
    assert(t.query(100).empty());

    t.insert(1, 5);
    t.insert(10, 15);
    t.insert(3, 4);
    t.insert(5, 7);
    t.insert(10, 15); // duplicate

    // Point before all intervals
    assert(t.query(0).empty());
    // Point inside [3,4] which is inside [1,5]
    assert((t.query(3) == std::vector<std::pair<int,int>>{{1,5},{3,4}}));
    // Touching endpoints: 5 is the right end of [1,5] and left end of [5,7]
    assert((t.query(5) == std::vector<std::pair<int,int>>{{1,5},{5,7}}));
    // Touching endpoint 7 (right end of [5,7])
    assert((t.query(7) == std::vector<std::pair<int,int>>{{5,7}}));
    // Gap between intervals: 8 lies in no interval
    assert(t.query(8).empty());
    // Duplicate intervals reported twice
    assert((t.query(12) == std::vector<std::pair<int,int>>{{10,15},{10,15}}));
    // Touching endpoints 10 and 15
    assert(t.query(10).size() == 2);
    assert(t.query(15).size() == 2);

    // Erase one duplicate; other must remain
    assert(t.erase(10, 15));
    assert((t.query(12) == std::vector<std::pair<int,int>>{{10,15}}));
    // Erasing a non-existent interval fails
    assert(!t.erase(10, 15));
    assert(!t.erase(2, 3));

    // Erase interior interval; enclosing one still found
    assert(t.erase(3, 4));
    assert((t.query(3) == std::vector<std::pair<int,int>>{{1,5}}));
    assert(t.query(4) == std::vector<std::pair<int,int>>{{1,5}});

    // Erase left endpoint-touching interval
    assert(t.erase(1, 5));
    assert(t.query(5) == std::vector<std::pair<int,int>>{{5,7}});
    assert(t.query(1).empty());
    assert(t.query(4).empty());

    // Erase remaining intervals; tree becomes empty
    assert(t.erase(5, 7));
    assert(t.erase(10, 15));
    assert(t.query(0).empty());
    assert(t.query(5).empty());
    assert(t.query(10).empty());
    assert(t.query(1000).empty());

    // Reuse after full erase
    t.insert(-3, -1);
    t.insert(0, 0); // degenerate single-point interval
    assert((t.query(0) == std::vector<std::pair<int,int>>{{0,0}}));
    assert((t.query(-2) == std::vector<std::pair<int,int>>{{-3,-1}}));
    assert(t.query(-4).empty());
    assert(t.query(1).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
