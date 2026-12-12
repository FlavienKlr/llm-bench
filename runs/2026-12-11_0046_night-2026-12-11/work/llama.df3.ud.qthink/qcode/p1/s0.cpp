// Interval tree = augmented BST over closed intervals [lo, hi].
//   insert(iv)     store an interval (duplicates allowed)
//   erase(iv)      remove one occurrence; false if not stored
//   query(p, out)  append every stored interval with lo <= p <= hi (sorted)
// Every node caches the maximum hi of its subtree, which prunes queries that
// cannot match.  Nodes are keyed lexicographically by (lo, hi); height is
// O(log n) on average, O(n) worst case (no rebalancing).

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <random>
#include <vector>

struct Interval {
    long long lo = 0, hi = 0;
    bool contains(long long p) const { return lo <= p && p <= hi; }
    bool operator<(const Interval& o) const { return lo != o.lo ? lo < o.lo : hi < o.hi; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    struct Node {
        Interval iv;
        long long maxHi;                  // max hi inside this subtree
        Node* left = nullptr;
        Node* right = nullptr;
        explicit Node(const Interval& v) : iv(v), maxHi(v.hi) {}
    };
    Node* root_ = nullptr;
    int size_ = 0;

    static void pull(Node* n) {
        n->maxHi = n->iv.hi;
        if (n->left && n->left->maxHi > n->maxHi) n->maxHi = n->left->maxHi;
        if (n->right && n->right->maxHi > n->maxHi) n->maxHi = n->right->maxHi;
    }
    Node* insert(Node* n, const Interval& iv) {
        if (!n) { ++size_; return new Node(iv); }
        if (iv < n->iv) n->left = insert(n->left, iv);
        else n->right = insert(n->right, iv);
        pull(n);
        return n;
    }
    bool erase(Node*& n, const Interval& iv) {   // removes one equal interval
        if (!n) return false;
        if (iv < n->iv) return erase(n->left, iv);
        if (n->iv < iv) return erase(n->right, iv);
        Node* dead = n;
        if (!n->left) n = n->right;
        else if (!n->right) n = n->left;
        else {
            Node* s = n->left;
            while (s->right) s = s->right;      // in-order successor
            n->iv = s->iv;
            erase(n->left, s->iv);              // unlink the successor
        }
        --size_;
        if (n) pull(n);                         // n may now be nullptr
        delete dead;
        return true;
    }
    void collect(const Node* n, long long p, std::vector<Interval>& out) const {
        if (!n || n->maxHi < p) return;                       // nothing can reach p
        collect(n->left, p, out);
        if (n->iv.contains(p)) out.push_back(n->iv);
        if (n->iv.lo <= p) collect(n->right, p, out);         // right keys have lo >= n->iv.lo
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { destroy(root_); }

    void insert(const Interval& iv) { root_ = insert(root_, iv); }
    bool erase(const Interval& iv) { return erase(root_, iv); }
    void query(long long p, std::vector<Interval>& out) const {
        out.clear();
        collect(root_, p, out);
        std::sort(out.begin(), out.end());
    }
    bool empty() const { return root_ == nullptr; }
    int size() const { return size_; }
};

static std::vector<Interval> at(const IntervalTree& t, long long p) {
    std::vector<Interval> v;
    t.query(p, v);
    return v;
}
static std::vector<Interval> brute(const std::vector<Interval>& v, long long p) {
    std::vector<Interval> r;
    for (const Interval& i : v) if (i.contains(p)) r.push_back(i);
    std::sort(r.begin(), r.end());
    return r;
}
static bool same(const std::vector<Interval>& a, const std::vector<Interval>& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin());
}
static void sweep(const IntervalTree& t, const std::vector<Interval>& ref, long long lo, long long hi) {
    for (long long p = lo; p <= hi; ++p) assert(same(at(t, p), brute(ref, p)));
}

int main() {
    // ---- empty tree ----
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(at(t, 0).empty());
    assert(!t.erase(Interval{0, 0}));
    t.insert(Interval{7, 7});
    assert(!t.empty() && t.size() == 1);
    assert(at(t, 7).size() == 1 && at(t, 7)[0] == Interval{7, 7});
    assert(at(t, 6).empty() && at(t, 8).empty());
    assert(t.erase(Interval{7, 7}));
    assert(t.empty() && t.size() == 0);
    assert(!t.erase(Interval{7, 7}));
    assert(at(t, 7).empty());

    // ---- overlaps, touching endpoints, duplicates ----
    const Interval data[] = {{1,10},{2,5},{10,20},{-3,-1},{5,5},{5,5},
                             {10,10},{0,0},{7,9},{-10,-5},{5,7}};
    std::vector<Interval> ref(data, data + sizeof(data) / sizeof(data[0]));
    IntervalTree m;
    for (const Interval& iv : ref) m.insert(iv);
    assert(m.size() == static_cast<int>(ref.size()));
    assert(at(m, 3).size() == 2);                        // [1,10] and [2,5]
    assert(at(m, 7).size() == 3);                        // [5,7] touches [7,9]
    assert(at(m, 10).size() == 3);                       // [1,10],[10,10],[10,20]
    assert(at(m, 11).size() == 1 && at(m, 11)[0] == Interval{10, 20});  // no touch
    assert(at(m, -4).empty());                           // between negative clusters
    sweep(m, ref, -15, 25);

    // ---- erase ----
    assert(m.erase(Interval{2, 5}));
    ref.erase(std::find(ref.begin(), ref.end(), Interval{2, 5}));
    assert(m.size() == static_cast<int>(ref.size()));
    assert(!m.erase(Interval{2, 5}));                    // already removed
    assert(!m.erase(Interval{3, 4}));                    // never stored
    sweep(m, ref, -15, 25);
    assert(m.erase(Interval{1, 10}));                    // node with two children
    ref.erase(std::find(ref.begin(), ref.end(), Interval{1, 10}));
    assert(m.erase(Interval{5, 5}) && m.erase(Interval{5, 5}));  // duplicates
    ref.erase(std::find(ref.begin(), ref.end(), Interval{5, 5}));
    ref.erase(std::find(ref.begin(), ref.end(), Interval{5, 5}));
    assert(m.size() == static_cast<int>(ref.size()));
    sweep(m, ref, -15, 25);

    // ---- randomised stress against brute force ----
    std::mt19937 rng(20240607u);
    for (int round = 0; round < 200; ++round) {
        IntervalTree tr;
        std::vector<Interval> live;
        for (int k = 0; k < 60; ++k) {
            long long a = static_cast<long long>(rng() % 41) - 20;
            live.push_back(Interval{a, a + static_cast<long long>(rng() % 8)});
        }
        for (const Interval& iv : live) tr.insert(iv);
        assert(tr.size() == static_cast<int>(live.size()));
        for (int k = 0; k < 50; ++k) {
            long long p = static_cast<long long>(rng() % 51) - 25;
            assert(same(at(tr, p), brute(live, p)));
        }
        for (int k = 0; k < 40 && !live.empty(); ++k) {
            std::size_t i = rng() % live.size();
            assert(tr.erase(live[i]));
            live.erase(live.begin() + static_cast<std::ptrdiff_t>(i));
            assert(tr.size() == static_cast<int>(live.size()));
        }
        sweep(tr, live, -25, 30);
    }

    std::cout << "all tests passed\n";
    return 0;
}
