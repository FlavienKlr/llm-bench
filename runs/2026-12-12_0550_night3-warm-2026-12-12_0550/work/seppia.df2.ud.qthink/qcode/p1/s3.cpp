// Interval tree: a binary search tree keyed by interval start, augmented with
// the maximum 'hi' of each subtree.
// Intervals are closed [lo, hi]; a point p is covered iff lo <= p <= hi, so
// intervals that only touch (e.g. [1,5] and [5,9] at p == 5) both match.
#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <initializer_list>
#include <iostream>
#include <random>
#include <vector>

struct Interval {
    int lo, hi;
};

inline bool operator==(const Interval& a, const Interval& b) { return a.lo == b.lo && a.hi == b.hi; }
inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}
inline std::ostream& operator<<(std::ostream& os, const Interval& iv) {
    return os << '[' << iv.lo << ',' << iv.hi << ']';
}

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;               // largest hi stored in this subtree
        Node* left = nullptr;    // intervals starting earlier
        Node* right = nullptr;   // intervals starting later
        explicit Node(Interval i) : iv(i), maxHi(i.hi) {}
    };

public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { destroy(root_); }

    void insert(Interval iv) { root_ = insertRec(root_, iv); ++size_; }

    bool erase(Interval iv) {  // removes one occurrence; false if not present
        bool gone = false;
        root_ = eraseRec(root_, iv, gone);
        if (gone) --size_;
        return gone;
    }

    // All stored intervals covering p, sorted by (lo, hi).
    std::vector<Interval> queryPoint(int p) const {
        std::vector<Interval> hit;
        gather(root_, p, hit);
        std::sort(hit.begin(), hit.end());
        return hit;
    }

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }

private:
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static int maxHiOf(const Node* n) { return n ? n->maxHi : INT_MIN; }

    static void refresh(Node* n) {
        if (n) n->maxHi = std::max({n->iv.hi, maxHiOf(n->left), maxHiOf(n->right)});
    }

    static Node* insertRec(Node* n, Interval iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->left = insertRec(n->left, iv);
        else n->right = insertRec(n->right, iv);
        refresh(n);
        return n;
    }

    static Node* leftmost(Node* n) { while (n && n->left) n = n->left; return n; }

    static Node* eraseRec(Node* n, const Interval& iv, bool& gone) {
        if (!n) return nullptr;
        if (iv < n->iv) n->left = eraseRec(n->left, iv, gone);
        else if (n->iv < iv) n->right = eraseRec(n->right, iv, gone);
        else {
            gone = true;
            if (!n->left) { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left; delete n; return l; }
            Interval succ = leftmost(n->right)->iv;   // in-order successor
            n->iv = succ;
            bool ignored = false;
            n->right = eraseRec(n->right, succ, ignored);
        }
        refresh(n);   // keep the augmentation valid after every rotation-free fixup
        return n;
    }

    static void gather(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHi < p) return;               // whole subtree ends before p
        gather(n->left, p, out);
        if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
        if (n->iv.lo > p) return;                     // everything on the right starts later
        gather(n->right, p, out);
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
};

static void build(IntervalTree& t, std::initializer_list<Interval> ivs) {
    for (Interval iv : ivs) t.insert(iv);
}
static std::vector<Interval> expect(std::initializer_list<Interval> ivs) {
    return std::vector<Interval>(ivs);
}

int main() {
    // ---- empty tree ----
    {
        IntervalTree t;
        assert(t.empty() && t.size() == 0);
        assert(t.queryPoint(-100).empty());
        assert(t.queryPoint(0).empty());
        assert(t.queryPoint(1000).empty());
        assert(!t.erase({3, 4}));                 // erase from empty tree
        assert(t.empty());
        t.insert({1, 2});
        assert(!t.empty() && t.size() == 1);
        assert(t.erase({1, 2}) && t.empty());
    }

    // ---- overlaps and touching endpoints ----
    {
        IntervalTree t;
        build(t, {{1, 5}, {5, 9}, {10, 20}, {3, 3}, {7, 7}, {1, 1}});
        assert(t.size() == 6);
        assert(t.queryPoint(5) == expect({{1, 5}, {5, 9}}));    // touching endpoints
        assert(t.queryPoint(1) == expect({{1, 1}, {1, 5}}));    // shared left endpoint
        assert(t.queryPoint(3) == expect({{1, 5}, {3, 3}}));
        assert(t.queryPoint(7) == expect({{5, 9}, {7, 7}}));
        assert(t.queryPoint(9) == expect({{5, 9}}));
        assert(t.queryPoint(15) == expect({{10, 20}}));
        assert(t.queryPoint(20) == expect({{10, 20}}));
        assert(t.queryPoint(0).empty() && t.queryPoint(6).empty());
        assert(t.queryPoint(21).empty() && t.queryPoint(-1).empty());

        // ---- erase ----
        assert(t.erase({5, 9}));
        assert(!t.erase({5, 9}));          // already removed
        assert(!t.erase({42, 43}));        // never inserted
        assert(t.size() == 5);
        assert(t.queryPoint(5) == expect({{1, 5}}));
        assert(t.queryPoint(6).empty());
        assert(t.queryPoint(9).empty());
        assert(t.queryPoint(15) == expect({{10, 20}}));
        for (Interval iv : expect({{1, 5}, {1, 1}, {3, 3}, {7, 7}, {10, 20}}))
            assert(t.erase(iv));
        assert(t.empty() && t.size() == 0);
        assert(t.queryPoint(5).empty());
    }

    // ---- duplicates ----
    {
        IntervalTree t;
        build(t, {{2, 4}, {2, 4}, {4, 4}, {2, 2}});
        assert(t.queryPoint(3) == expect({{2, 2}, {2, 4}, {2, 4}}));
        assert(t.queryPoint(4) == expect({{2, 4}, {2, 4}, {4, 4}}));
        assert(t.erase({2, 4}) && t.size() == 3);
        assert(t.queryPoint(3) == expect({{2, 2}, {2, 4}}));
    }

    // ---- randomized cross-check against brute force ----
    {
        std::mt19937 rng(20240607u);
        IntervalTree t;
        std::vector<Interval> all;
        auto brute = [&](int p) {
            std::vector<Interval> hit;
            for (const auto& iv : all)
                if (iv.lo <= p && p <= iv.hi) hit.push_back(iv);
            std::sort(hit.begin(), hit.end());
            return hit;
        };
        for (int i = 0; i < 400; ++i) {
            int lo = static_cast<int>(rng() % 50);
            Interval iv{lo, lo + static_cast<int>(rng() % 20)};
            all.push_back(iv);
            t.insert(iv);
        }
        for (int p = -5; p <= 75; ++p) assert(t.queryPoint(p) == brute(p));
        for (int i = 0; i < 250 && !all.empty(); ++i) {
            Interval iv = all[rng() % all.size()];
            assert(t.erase(iv));
            all.erase(std::find(all.begin(), all.end(), iv));
            assert(t.size() == all.size());
            for (int p = -5; p <= 75; ++p) assert(t.queryPoint(p) == brute(p));
        }
        assert(t.empty() && all.empty());
    }

    std::cout << "all interval tree tests passed\n";
    return 0;
}
