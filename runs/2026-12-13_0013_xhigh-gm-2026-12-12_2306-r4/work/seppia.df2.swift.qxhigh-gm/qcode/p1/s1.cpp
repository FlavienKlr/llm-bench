#include <algorithm>
#include <cassert>
#include <climits>
#include <iostream>
#include <random>
#include <utility>
#include <vector>

namespace itree {

// Augmented AVL tree keyed by (lo, hi); each node caches the max 'hi'
// of its subtree so queries can prune whole subtrees.
struct Node {
    int lo, hi, maxHi, h;
    Node *lft, *rgt;
    explicit Node(int a, int b) : lo(a), hi(b), maxHi(b), h(1), lft(nullptr), rgt(nullptr) {}
};

static int H(Node* n) { return n ? n->h : 0; }
static int MH(Node* n) { return n ? n->maxHi : INT_MIN; }

static Node* upd(Node* n) {
    n->h = 1 + std::max(H(n->lft), H(n->rgt));
    n->maxHi = std::max({n->hi, MH(n->lft), MH(n->rgt)});
    return n;
}
static Node* rotRight(Node* y) {
    Node* x = y->lft;
    y->lft = x->rgt; x->rgt = y;
    upd(y); upd(x);
    return x;
}
static Node* rotLeft(Node* x) {
    Node* y = x->rgt;
    x->rgt = y->lft; y->lft = x;
    upd(x); upd(y);
    return y;
}
static Node* rebalance(Node* n) {
    int b = H(n->lft) - H(n->rgt);
    if (b > 1) { if (H(n->lft->lft) < H(n->lft->rgt)) n->lft = rotLeft(n->lft); return rotRight(n); }
    if (b < -1) { if (H(n->rgt->rgt) > H(n->rgt->lft)) n->rgt = rotRight(n->rgt); return rotLeft(n); }
    return n;
}

class IntervalTree {
public:
    using IV = std::pair<int, int>;
    ~IntervalTree() { clear(); }

    bool insert(int lo, int hi) {
        assert(lo <= hi);
        if (find(root_, lo, hi)) return false;
        root_ = ins(root_, lo, hi);
        ++size_;
        return true;
    }
    bool erase(int lo, int hi) {
        if (!find(root_, lo, hi)) return false;
        root_ = rem(root_, lo, hi);
        --size_;
        return true;
    }
    std::vector<IV> query(int p) const {  // all closed [lo,hi] with lo <= p <= hi
        std::vector<IV> out;
        collect(root_, p, out);
        return out;
    }
    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }
    void clear() { destroy(root_); root_ = nullptr; size_ = 0; }

private:
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static bool find(Node* n, int lo, int hi) {
        while (n) {
            IV k{lo, hi}, c{n->lo, n->hi};
            if (k < c) n = n->lft; else if (c < k) n = n->rgt; else return true;
        }
        return false;
    }
    static Node* ins(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        IV k{lo, hi}, c{n->lo, n->hi};
        if (k < c) n->lft = ins(n->lft, lo, hi); else n->rgt = ins(n->rgt, lo, hi);
        return rebalance(upd(n));
    }
    static void collect(Node* n, int p, std::vector<IV>& out) {
        if (!n || n->lo > p || n->maxHi < p) return;  // prunes
        collect(n->lft, p, out);
        if (n->hi >= p) out.emplace_back(n->lo, n->hi);
        collect(n->rgt, p, out);
    }
    static Node* rem(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        IV k{lo, hi}, c{n->lo, n->hi};
        if (k < c) n->lft = rem(n->lft, lo, hi);
        else if (c < k) n->rgt = rem(n->rgt, lo, hi);
        else if (!n->lft || !n->rgt) { Node* keep = n->lft ? n->lft : n->rgt; delete n; return keep; }
        else {
            Node* s = n->rgt;
            while (s->lft) s = s->lft;
            n->lo = s->lo; n->hi = s->hi;
            n->rgt = rem(n->rgt, s->lo, s->hi);
        }
        return rebalance(upd(n));
    }
    static void destroy(Node* n) { if (n) { destroy(n->lft); destroy(n->rgt); delete n; } }
};

}  // namespace itree

int main() {
    itree::IntervalTree t;
    // ---- empty tree ----
    assert(t.size() == 0 && t.empty());
    assert(t.query(0).empty() && t.query(-1000).empty() && t.query(1000).empty());
    assert(!t.erase(1, 5));

    for (auto iv : std::vector<std::pair<int,int>>{{1,3},{3,5},{6,9},{10,12},{2,2},{-5,-1}})
        assert(t.insert(iv.first, iv.second));
    assert(!t.insert(1, 3));  // duplicates rejected
    assert(t.size() == 6);

    auto expect = [&](int p, std::vector<std::pair<int,int>> want) {
        auto got = t.query(p);
        std::sort(got.begin(), got.end());
        std::sort(want.begin(), want.end());
        assert(got == want);
    };
    expect(2, {{1,3},{2,2}});    // genuine overlap
    expect(3, {{1,3},{3,5}});    // touching endpoints count
    expect(-1, {{-5,-1}});
    expect(5, {{3,5}});
    expect(9, {{6,9}});
    expect(0, {});               // falls in a gap
    expect(-6, {});
    expect(100, {});

    // ---- erase ----
    assert(t.erase(3, 5) && t.size() == 5);
    expect(3, {{1,3}});
    expect(4, {});
    assert(!t.erase(4, 7));      // absent key
    expect(6, {{6,9}});
    assert(t.erase(2,2) && t.erase(10,12) && t.erase(6,9) && t.erase(1,3) && t.erase(-5,-1));
    assert(t.size() == 0 && t.empty());
    expect(3, {});
    assert(!t.erase(3, 5));

    // ---- randomized cross-check vs brute force ----
    std::mt19937 rng(20240607u);
    itree::IntervalTree r;
    std::vector<std::pair<int,int>> live;
    for (int step = 0; step < 5000; ++step) {
        if (live.empty() || (step % 4 != 0)) {
            int a = std::uniform_int_distribution<int>(-30, 30)(rng);
            int b = a + std::uniform_int_distribution<int>(0, 10)(rng);
            if (r.insert(a, b)) live.push_back({a, b});
        } else {
            std::size_t k = std::uniform_int_distribution<std::size_t>(0, live.size() - 1)(rng);
            if (r.erase(live[k].first, live[k].second)) live.erase(live.begin() + k);
        }
        assert(r.size() == live.size());
        int p = std::uniform_int_distribution<int>(-35, 45)(rng);
        auto got = r.query(p);
        std::vector<std::pair<int,int>> want;
        for (auto& iv : live) if (iv.first <= p && p <= iv.second) want.push_back(iv);
        std::sort(got.begin(), got.end());
        std::sort(want.begin(), want.end());
        assert(got == want);
    }
    std::cout << "all tests passed\n";
    return 0;
}
