#include <cassert>
#include <utility>
#include <vector>
#include <random>
#include <algorithm>

namespace {
std::mt19937& rng() { static std::mt19937 g{std::random_device{}()}; return g; }

struct Node {
    long long l, r, mx;          // mx = max right endpoint in subtree
    unsigned pri;
    Node *lft, *rgt;
    explicit Node(long long L, long long R)
        : l(L), r(R), mx(R), pri(rng()), lft(nullptr), rgt(nullptr) {}
};

void pull(Node* t) {
    t->mx = t->r;
    if (t->lft) t->mx = std::max(t->mx, t->lft->mx);
    if (t->rgt) t->mx = std::max(t->mx, t->rgt->mx);
}

std::pair<Node*, Node*> split(Node* t, std::pair<long long, long long> key) {
    if (!t) return {nullptr, nullptr};
    if (std::make_pair(t->l, t->r) < key) {
        auto [a, b] = split(t->rgt, key);
        t->rgt = a; pull(t);
        return {t, b};
    }
    auto [a, b] = split(t->lft, key);
    t->lft = b; pull(t);
    return {a, t};
}

Node* merge(Node* a, Node* b) {
    if (!a) return b;
    if (!b) return a;
    if (a->pri > b->pri) { a->rgt = merge(a->rgt, b); pull(a); return a; }
    b->lft = merge(a, b->lft); pull(b); return b;
}

void freeAll(Node* t) {
    if (!t) return;
    freeAll(t->lft); freeAll(t->rgt);
    delete t;
}

void collect(Node* t, long long p, std::vector<std::pair<long long, long long>>& out) {
    if (!t || t->mx < p) return;                 // subtree cannot overlap p
    collect(t->lft, p, out);
    if (t->l <= p && p <= t->r) out.push_back({t->l, t->r});
    collect(t->rgt, p, out);
}
} // namespace

class IntervalTree {
public:
    ~IntervalTree() { freeAll(root_); }
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(long long l, long long r) {
        assert(l <= r);
        auto key = std::make_pair(l, r);
        auto [a, b] = split(root_, key);
        Node* n = new Node(l, r);
        root_ = merge(merge(a, n), b);
    }

    bool erase(long long l, long long r) {
        auto [a, b] = split(root_, std::make_pair(l, r));
        auto [m, c] = split(b, std::make_pair(l, r + 1));
        if (!m) { root_ = merge(a, c); return false; }
        freeAll(m);
        root_ = merge(a, c);
        return true;
    }

    std::vector<std::pair<long long, long long>> query(long long p) const {
        std::vector<std::pair<long long, long long>> out;
        collect(root_, p, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }

private:
    Node* root_ = nullptr;
};

int main() {
    {   // empty tree
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(t.query(-100).empty());
        assert(t.query(100).empty());
    }
    IntervalTree t;
    t.insert(1, 5);
    t.insert(3, 4);
    t.insert(6, 10);
    assert(!t.empty());

    // overlap inside
    {
        auto v = t.query(3);
        assert(v.size() == 2);
        assert((v == std::vector<std::pair<long long, long long>>{{1, 5}, {3, 4}}));
    }
    // touching endpoints (closed intervals)
    {
        auto v = t.query(5);
        assert(v.size() == 1 && v[0] == std::make_pair(1LL, 5LL));
        auto v2 = t.query(1);
        assert(v2.size() == 1 && v2[0] == std::make_pair(1LL, 5LL));
        auto v3 = t.query(10);
        assert(v3.size() == 1 && v3[0] == std::make_pair(6LL, 10LL));
    }
    // gap: nothing overlaps
    assert(t.query(0).empty());
    // covered interval does not reach the other
    assert(t.query(4).size() == 2);

    // erase existing
    assert(t.erase(3, 4));
    assert(t.query(3).size() == 1);
    assert(t.query(3)[0] == std::make_pair(1LL, 5LL));

    // erase missing
    assert(!t.erase(3, 4));
    assert(!t.erase(7, 8));
    assert(t.query(3).size() == 1);

    // erase rest -> empty again
    assert(t.erase(1, 5));
    assert(t.erase(6, 10));
    assert(t.empty());
    assert(t.query(5).empty());

    // erase from empty tree is safe
    IntervalTree e;
    assert(!e.erase(1, 2));
    assert(e.query(1).empty());

    return 0;
}
