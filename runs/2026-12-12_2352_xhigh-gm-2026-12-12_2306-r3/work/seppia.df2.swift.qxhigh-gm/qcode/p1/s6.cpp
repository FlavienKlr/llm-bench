// Interval tree: BST keyed by left endpoint, every node caches the maximum
// right endpoint of its subtree.  Supports insert, erase and
// query(p) -> all intervals [l,r] with l <= p <= r (closed intervals).
#include <algorithm>
#include <cassert>
#include <climits>
#include <iostream>
#include <random>
#include <tuple>
#include <vector>

struct Interval {
    int l, r;
};
inline bool operator<(const Interval& a, const Interval& b) {
    return std::tie(a.l, a.r) < std::tie(b.l, b.r);
}
inline bool operator==(const Interval& a, const Interval& b) {
    return a.l == b.l && a.r == b.r;
}

class IntervalTree {
    struct Node {
        Interval iv;
        int maxr;
        Node *left, *right;
        explicit Node(const Interval& v) : iv(v), maxr(v.r), left(nullptr), right(nullptr) {}
    };
    Node* root_ = nullptr;
    int size_ = 0;

    static int mx(Node* x) { return x ? x->maxr : INT_MIN; }
    static void pull(Node* x) {
        x->maxr = std::max(x->iv.r, std::max(mx(x->left), mx(x->right)));
    }
    static void ins(Node*& x, const Interval& iv) {          // set semantics
        if (!x) { x = new Node(iv); return; }
        if (iv < x->iv) ins(x->left, iv);
        else if (x->iv < iv) ins(x->right, iv);
        else return;
        pull(x);
    }
    static Node* del(Node* x, const Interval& iv) {
        if (!x) return nullptr;
        if (iv < x->iv) x->left = del(x->left, iv);
        else if (x->iv < iv) x->right = del(x->right, iv);
        else if (!x->left) { Node* r = x->right; delete x; return r; }
        else if (!x->right) { Node* l = x->left; delete x; return l; }
        else {                                                // two children: use successor
            Node* s = x->right;
            while (s->left) s = s->left;
            x->iv = s->iv;
            x->right = del(x->right, s->iv);
        }
        pull(x);
        return x;
    }
    static void collect(const Node* x, int p, std::vector<Interval>& out) {
        if (!x || x->maxr < p) return;                        // no interval here reaches p
        collect(x->left, p, out);
        if (x->iv.l <= p && x->iv.r >= p) out.push_back(x->iv);
        if (x->iv.l <= p) collect(x->right, p, out);
    }
    static void clear(Node* x) { if (x) { clear(x->left); clear(x->right); delete x; } }

public:
    ~IntervalTree() { clear(root_); }
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool contains(const Interval& iv) const {
        for (const Node* x = root_; x;) {
            if (iv < x->iv) x = x->left;
            else if (x->iv < iv) x = x->right;
            else return true;
        }
        return false;
    }
    bool insert(const Interval& iv) {
        if (contains(iv)) return false;
        ins(root_, iv);
        ++size_;
        return true;
    }
    bool erase(const Interval& iv) {
        if (!contains(iv)) return false;
        root_ = del(root_, iv);
        --size_;
        return true;
    }
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }
    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
};

int main() {
    IntervalTree t;

    // ---- empty tree ----
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty() && t.query(1000).empty());
    assert(!t.erase({5, 5}));
    assert(t.empty());

    // ---- inserts, overlaps and touching endpoints ----
    const Interval ivs[] = {{1, 3}, {2, 6}, {8, 10}, {14, 15}, {1, 1}, {6, 6}};
    for (const Interval& iv : ivs) assert(t.insert(iv));
    assert(!t.insert({2, 6}));                 // duplicate rejected
    assert(t.size() == 6);
    assert(t.query(0).empty());
    assert((t.query(1) == std::vector<Interval>{{1, 1}, {1, 3}}));
    assert((t.query(3) == std::vector<Interval>{{1, 3}, {2, 6}}));
    assert((t.query(5) == std::vector<Interval>{{2, 6}}));
    assert((t.query(6) == std::vector<Interval>{{2, 6}, {6, 6}}));   // right endpoint touches
    assert(t.query(7).empty());                                     // strict gap
    assert((t.query(8) == std::vector<Interval>{{8, 10}}));         // left endpoint touches
    assert((t.query(15) == std::vector<Interval>{{14, 15}}));
    assert(t.query(16).empty());

    // ---- erase ----
    assert(t.erase({2, 6}));
    assert(t.size() == 5);
    assert(t.query(5).empty());
    assert((t.query(6) == std::vector<Interval>{{6, 6}}));
    assert((t.query(3) == std::vector<Interval>{{1, 3}}));
    assert(!t.erase({2, 6}));
    assert(!t.erase({0, 0}));
    assert(t.erase({14, 15}));
    assert(t.query(14).empty());
    assert(t.insert({2, 6}));
    assert((t.query(6) == std::vector<Interval>{{2, 6}, {6, 6}}));

    // ---- randomized cross-check against brute force ----
    std::mt19937 rng(20240607);
    std::vector<Interval> pool, kept;
    for (int i = 0; i < 300; ++i) {
        int a = int(rng() % 50), b = a + int(rng() % 20);
        pool.push_back({a, b});
    }
    IntervalTree t2;
    for (const Interval& iv : pool) if (t2.insert(iv)) kept.push_back(iv);
    assert(t2.size() == int(kept.size()));
    for (int p = -5; p <= 75; ++p) {
        std::vector<Interval> expect;
        for (const Interval& iv : kept) if (iv.l <= p && p <= iv.r) expect.push_back(iv);
        std::sort(expect.begin(), expect.end());
        assert(t2.query(p) == expect);
    }
    for (const Interval& iv : kept) assert(t2.erase(iv));
    assert(t2.empty());
    for (int p = -5; p <= 75; ++p) assert(t2.query(p).empty());

    std::cout << "all tests passed\n";
    return 0;
}
