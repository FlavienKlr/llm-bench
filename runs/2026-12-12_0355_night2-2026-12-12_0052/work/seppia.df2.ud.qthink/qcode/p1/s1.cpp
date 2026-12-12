#include <cassert>
#include <algorithm>
#include <vector>
#include <random>
#include <tuple>
#include <utility>
#include <climits>

struct Interval {
    int lo = 0, hi = 0;
    bool contains(int p) const { return lo <= p && p <= hi; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxEnd;
        Node *left, *right;
        explicit Node(const Interval& i) : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
    };
    Node* root_ = nullptr;
    size_t size_ = 0;

    static int maxOf(Node* n) { return n ? n->maxEnd : INT_MIN; }
    void fix(Node* n) { n->maxEnd = std::max({n->iv.hi, maxOf(n->left), maxOf(n->right)}); }

    Node* insertNode(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv.lo < n->iv.lo) n->left = insertNode(n->left, iv);
        else n->right = insertNode(n->right, iv);
        n->maxEnd = std::max(n->maxEnd, iv.hi);
        ++size_;
        return n;
    }

    Node* eraseNode(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (n->iv == iv) {
            if (!n->left)  { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left;  delete n; return l; }
            Node* s = n->right;                      // in-order successor
            while (s->left) s = s->left;
            n->iv = s->iv;
            n->right = eraseNode(n->right, s->iv);   // removes one s->iv occurrence
            --size_;
            fix(n);
            return n;
        }
        if (iv.lo < n->iv.lo) n->left  = eraseNode(n->left,  iv);
        else                  n->right = eraseNode(n->right, iv);
        --size_;
        fix(n);
        return n;
    }

    void collect(Node* n, int p, std::vector<Interval>& out) const {
        if (!n || n->maxEnd < p) return;
        collect(n->left, p, out);
        if (n->iv.contains(p)) out.push_back(n->iv);
        if (n->iv.lo <= p) collect(n->right, p, out);
    }

    bool find(const Interval& iv) const {
        Node* n = root_;
        while (n) {
            if (n->iv == iv) return true;
            n = (iv.lo < n->iv.lo) ? n->left : n->right;
        }
        return false;
    }

    void freeAll(Node* n) { if (n) { freeAll(n->left); freeAll(n->right); delete n; } }

public:
    ~IntervalTree() { freeAll(root_); }
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insertNode(root_, iv); }
    bool erase(const Interval& iv) {
        if (!find(iv)) return false;
        root_ = eraseNode(root_, iv);
        return true;
    }
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }
    bool empty() const { return size_ == 0; }
    size_t size() const { return size_; }
};

static std::vector<Interval> sorted(std::vector<Interval> v) {
    std::sort(v.begin(), v.end(), [](const Interval& a, const Interval& b) {
        return std::tie(a.lo, a.hi) < std::tie(b.lo, b.hi);
    });
    return v;
}

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());            // empty tree queries
    assert(t.query(-5).empty());
    assert(!t.erase({0, 0}));              // erase from empty tree

    t.insert({1, 4});
    t.insert({3, 8});
    t.insert({10, 12});
    t.insert({1, 2});
    t.insert({8, 8});
    assert(t.size() == 5);

    auto check = [&t](int p, std::vector<Interval> expect) {
        assert(sorted(t.query(p)) == sorted(expect));
    };
    check(3,  {{1, 2}, {1, 4}, {3, 8}});
    check(5,  {{3, 8}});
    check(0,  {});
    check(9,  {});
    check(12, {{10, 12}});
    check(1,  {{1, 2}, {1, 4}});
    check(4,  {{1, 4}, {3, 8}});           // point touches hi of {1,4}
    check(8,  {{3, 8}, {8, 8}});           // touching endpoints both reported

    assert(t.erase({3, 8}));
    assert(t.size() == 4);
    check(8, {{8, 8}});
    check(3, {{1, 2}, {1, 4}});
    assert(t.erase({8, 8}));
    check(8, {});
    assert(!t.erase({3, 8}));              // already gone
    assert(!t.erase({100, 200}));          // never present

    t.insert({2, 2});
    t.insert({2, 2});                      // duplicates supported
    check(2, {{1, 2}, {2, 2}, {2, 2}});
    assert(t.erase({2, 2}));
    check(2, {{1, 2}, {2, 2}});

    // Randomized stress test against a naive scan.
    std::mt19937 rng(12345);
    std::uniform_int_distribution<int> coord(0, 50);
    auto norm = [&coord](Interval a, Interval b) {
        Interval iv{coord(rng), coord(rng)};
        if (iv.lo > iv.hi) std::swap(iv.lo, iv.hi);
        (void)a; (void)b;
        return iv;
    };
    IntervalTree big;
    std::vector<Interval> all;
    for (int i = 0; i < 500; ++i) {
        Interval iv = norm(iv, iv);
        big.insert(iv);
        all.push_back(iv);
    }
    assert(big.size() == all.size());
    std::uniform_int_distribution<int> pcoord(-5, 55);
    auto verify = [&big, &all](std::mt19937& g) {
        std::uniform_int_distribution<int> pd(-5, 55);
        for (int i = 0; i < 200; ++i) {
            int p = pd(g);
            std::vector<Interval> expect;
            for (const auto& iv : all) if (iv.contains(p)) expect.push_back(iv);
            assert(sorted(big.query(p)) == sorted(expect));
        }
    };
    verify(rng);

    for (int i = 0; i < 250; ++i) {        // erase half of the intervals
        size_t idx = std::uniform_int_distribution<size_t>(0, all.size() - 1)(rng);
        Interval iv = all[idx];
        all.erase(all.begin() + idx);
        assert(big.erase(iv));
    }
    verify(rng);
    for (const auto& iv : all) assert(big.erase(iv));
    assert(big.empty());
    verify(rng);

    return 0;
}
