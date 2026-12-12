#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <random>
#include <vector>

struct Interval {
    int lo, hi;
    Interval(int l = 0, int h = 0) : lo(l), hi(h) {}
    bool contains(int p) const { return lo <= p && p <= hi; }
    bool operator<(const Interval& o) const { return lo != o.lo ? lo < o.lo : hi < o.hi; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

// Closed-interval tree: every node stores the max 'hi' in its subtree.
class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        Node* left;
        Node* right;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };
public:
    IntervalTree() : root_(nullptr), size_(0) {}
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insert(root_, iv); ++size_; }
    bool erase(const Interval& iv) { return erase(root_, iv); }
    std::vector<Interval> query(int point) const {          // all intervals containing point
        std::vector<Interval> out;
        query(root_, point, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }
    void clear() { destroy(root_); root_ = nullptr; size_ = 0; }

private:
    Node* root_;
    std::size_t size_;

    static void refresh(Node* n) {
        n->maxHi = n->iv.hi;
        if (n->left) n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left); destroy(n->right); delete n;
    }
    Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->left = insert(n->left, iv);
        else n->right = insert(n->right, iv);
        refresh(n);
        return n;
    }
    bool erase(Node*& n, const Interval& iv) {
        if (!n) return false;
        if (iv < n->iv) { if (erase(n->left, iv)) { refresh(n); return true; } return false; }
        if (n->iv < iv) { if (erase(n->right, iv)) { refresh(n); return true; } return false; }
        Node* victim = n;                                   // n->iv == iv
        if (!n->left) n = n->right;
        else if (!n->right) n = n->left;
        else {
            Node* succ = n->right;
            while (succ->left) succ = succ->left;
            n->iv = succ->iv;                               // pull successor into this node
            if (!erase(n->right, succ->iv)) return false;   // unreachable in practice
            refresh(n);
            --size_;
            return true;
        }
        delete victim;
        --size_;
        return true;
    }
    void query(const Node* n, int p, std::vector<Interval>& out) const {
        if (!n || n->maxHi < p) return;
        query(n->left, p, out);
        if (n->iv.contains(p)) out.push_back(n->iv);
        if (n->iv.lo <= p) query(n->right, p, out);         // right los are >= n->iv.lo
    }
};

static std::vector<Interval> S(std::vector<Interval> v) { std::sort(v.begin(), v.end()); return v; }

int main() {
    // 1) empty tree
    IntervalTree e;
    assert(e.empty() && e.size() == 0);
    assert(e.query(0).empty() && e.query(-1000).empty() && e.query(1000).empty());
    assert(!e.erase(Interval(1, 2)));
    e.insert(Interval(5, 5));
    assert(e.size() == 1 && !e.empty());
    e.clear();
    assert(e.empty() && e.query(5).empty() && !e.erase(Interval(5, 5)));

    // 2) overlaps and touching endpoints (closed intervals: [3,8] and [8,9] share 8)
    IntervalTree t;
    std::vector<Interval> data = {{1, 5}, {3, 8}, {10, 12}, {12, 20},
                                  {6, 6}, {0, 0}, {-5, -1}, {8, 9}};
    for (const Interval& iv : data) t.insert(iv);
    assert(t.size() == data.size());
    assert(t.query(4) == S({{1, 5}, {3, 8}}));
    assert(t.query(2) == S({{1, 5}}));
    assert(t.query(6) == S({{3, 8}, {6, 6}}));
    assert(t.query(8) == S({{3, 8}, {8, 9}}));              // touching endpoints both match
    assert(t.query(10) == S({{10, 12}}));
    assert(t.query(12) == S({{10, 12}, {12, 20}}));         // touching endpoints both match
    assert(t.query(-3) == S({{-5, -1}}));
    assert(t.query(-10).empty() && t.query(21).empty());

    // 3) erase
    assert(t.erase(Interval(3, 8)));
    assert(t.query(4) == S({{1, 5}}) && t.query(8) == S({{8, 9}}));
    assert(!t.erase(Interval(3, 8)) && !t.erase(Interval(100, 200)));
    assert(t.size() == data.size() - 1);
    assert(t.erase(Interval(0, 0)) && t.erase(Interval(-5, -1)));
    assert(t.query(-3).empty() && t.query(0) == S({{1, 5}}));
    assert(t.erase(Interval(10, 12)));
    assert(t.query(11).empty() && t.query(12) == S({{12, 20}}));

    // 4) erasing the subtree that owned the root's maxHi must not break pruning
    IntervalTree u;
    u.insert(Interval(0, 100)); u.insert(Interval(40, 60)); u.insert(Interval(70, 80));
    assert(u.query(50) == S({{0, 100}, {40, 60}}));
    assert(u.erase(Interval(0, 100)));
    assert(u.query(50) == S({{40, 60}}));
    assert(u.query(75) == S({{70, 80}}));
    assert(u.query(90).empty() && u.query(0).empty());

    // 5) duplicates and emptying the tree
    IntervalTree d;
    for (int i = 0; i < 3; ++i) d.insert(Interval(2, 4));
    assert(d.query(3).size() == 3 && d.size() == 3);
    assert(d.erase(Interval(2, 4)) && d.query(3).size() == 2 && d.size() == 2);
    while (!d.empty()) assert(d.erase(Interval(2, 4)));
    assert(d.empty() && d.query(3).empty());

    // 6) randomized cross-check against brute force
    std::mt19937 rng(20240607);
    IntervalTree rt;
    std::vector<Interval> live;
    for (int i = 0; i < 500; ++i) {
        int a = (int)(rng() % 50);
        Interval iv(a, a + (int)(rng() % 10));
        rt.insert(iv); live.push_back(iv);
        assert(rt.size() == live.size());
        int p = (int)(rng() % 70) - 10;
        std::vector<Interval> want;
        for (const Interval& x : live) if (x.contains(p)) want.push_back(x);
        assert(rt.query(p) == S(want));
        if (i % 3 == 2 && !live.empty()) {
            std::size_t k = (std::size_t)rng() % live.size();
            assert(rt.erase(live[k]));
            live.erase(live.begin() + (long)k);
            assert(rt.size() == live.size());
            int q = (int)(rng() % 70) - 10;
            std::vector<Interval> want2;
            for (const Interval& x : live) if (x.contains(q)) want2.push_back(x);
            assert(rt.query(q) == S(want2));
        }
    }
    for (const Interval& iv : live) assert(rt.erase(iv));
    assert(rt.empty() && rt.query(0).empty() && !rt.erase(Interval(0, 0)));

    std::cout << "all interval tree tests passed\n";
    return 0;
}
