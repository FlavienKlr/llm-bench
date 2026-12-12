#include <algorithm>
#include <cassert>
#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <tuple>
#include <vector>

struct Interval {
    long long l = 0, r = 0;
    std::string name;
    bool operator<(const Interval& o) const {
        return std::tie(l, r, name) < std::tie(o.l, o.r, o.name);
    }
    bool contains(long long p) const { return l <= p && p <= r; }
};

// BST keyed by left endpoint, augmented with the max right endpoint per subtree.
// Stabbing query (all intervals containing point p) runs in O(log n + k).
class IntervalTree {
public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { destroy(root_); }

    void insert(const Interval& iv) { root_ = insertRec(root_, iv); }
    bool erase(const Interval& iv) { return eraseRec(root_, iv); }

    // All stored intervals overlapping point p (closed intervals: touching counts).
    std::vector<Interval> query(long long p) const {
        std::vector<Interval> out;
        queryRec(root_, p, out);
        return out;
    }

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }

private:
    struct Node {
        Interval iv;
        long long maxR;  // max right endpoint in subtree
        Node* left = nullptr;
        Node* right = nullptr;
        explicit Node(const Interval& i) : iv(i), maxR(i.r) {}
    };

    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static long long maxOf(const Node* n) {
        return n ? n->maxR : std::numeric_limits<long long>::min();
    }
    static void pull(Node* n) {
        n->maxR = std::max({n->iv.r, maxOf(n->left), maxOf(n->right)});
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
    Node* insertRec(Node* n, const Interval& iv) {
        if (!n) { ++size_; return new Node(iv); }
        if (iv < n->iv) n->left = insertRec(n->left, iv);
        else n->right = insertRec(n->right, iv);
        pull(n);
        return n;
    }
    bool eraseRec(Node*& n, const Interval& iv) {
        if (!n) return false;
        if (iv < n->iv) { bool d = eraseRec(n->left, iv); if (d) pull(n); return d; }
        if (n->iv < iv) { bool d = eraseRec(n->right, iv); if (d) pull(n); return d; }
        if (!n->left) { Node* dead = n; n = n->right; delete dead; --size_; return true; }
        if (!n->right) { Node* dead = n; n = n->left; delete dead; --size_; return true; }
        Node* succ = n->right;              // copy-replace with in-order successor
        while (succ->left) succ = succ->left;
        n->iv = succ->iv;
        eraseRec(n->right, succ->iv);       // removes successor node, updates size_
        pull(n);
        return true;
    }
    void queryRec(const Node* n, long long p, std::vector<Interval>& out) const {
        if (!n || n->maxR < p) return;      // no interval in subtree reaches p
        queryRec(n->left, p, out);
        if (n->iv.contains(p)) out.push_back(n->iv);
        if (n->iv.l <= p) queryRec(n->right, p, out); // right subtree has all l' > p
    }
};

static std::vector<std::string> names(const std::vector<Interval>& v) {
    std::vector<std::string> out;
    for (const auto& iv : v) out.push_back(iv.name);
    return out;
}
using Names = std::vector<std::string>;

int main() {
    // Empty tree.
    {
        IntervalTree t;
        assert(t.empty() && t.size() == 0);
        assert(t.query(0).empty());
        assert(t.query(-1000000).empty());
        assert(!t.erase({4, 4, "x"}));
    }

    // Basic overlaps.
    {
        IntervalTree t;
        t.insert({1, 10, "a"});
        t.insert({5, 15, "b"});
        t.insert({12, 12, "c"});
        t.insert({20, 30, "d"});
        assert(t.size() == 4 && !t.empty());
        assert(names(t.query(0)).empty());
        assert(names(t.query(1)) == Names{"a"});
        assert(names(t.query(7)) == Names{"a", "b"});
        assert(names(t.query(12)) == Names{"b", "c"});
        assert(names(t.query(15)) == Names{"b"});
        assert(names(t.query(25)) == Names{"d"});
        assert(names(t.query(31)).empty());
    }

    // Touching endpoints (closed intervals overlap at endpoints).
    {
        IntervalTree t;
        t.insert({3, 5, "x"});
        t.insert({5, 8, "y"});
        t.insert({8, 8, "z"});
        assert(names(t.query(4)) == Names{"x"});
        assert(names(t.query(5)) == Names{"x", "y"});
        assert(names(t.query(8)) == Names{"y", "z"});
        assert(names(t.query(6)) == Names{"y"});
        assert(names(t.query(2)).empty() && names(t.query(9)).empty());
    }

    // Erase, and maxR maintenance so pruning stays correct.
    {
        IntervalTree t;
        t.insert({1, 100, "big"});
        t.insert({2, 3, "lo1"});
        t.insert({4, 5, "lo2"});
        assert(names(t.query(4)) == Names{"big", "lo2"});
        assert(t.erase({1, 100, "big"}));
        assert(!t.erase({1, 100, "big"}));  // second erase fails
        assert(t.size() == 2);
        assert(names(t.query(50)).empty()); // stale maxR would wrongly descend
        assert(names(t.query(4)) == Names{"lo2"});
        assert(t.erase({2, 3, "lo1"}));
        assert(t.erase({4, 5, "lo2"}));
        assert(t.empty());
        assert(t.query(3).empty());
    }

    // Randomized stress test vs. brute force.
    {
        std::mt19937 rng(42);
        std::vector<Interval> live;
        IntervalTree t;
        for (int i = 0; i < 500; ++i) {
            long long l = static_cast<long long>(rng() % 50);
            Interval iv{l, l + static_cast<long long>(rng() % 20), std::to_string(i)};
            t.insert(iv);
            live.push_back(iv);
        }
        assert(t.size() == live.size());
        for (int p = 0; p <= 80; ++p) {
            auto got = names(t.query(p));
            Names want;
            for (const auto& iv : live) if (iv.contains(p)) want.push_back(iv.name);
            std::sort(got.begin(), got.end());
            std::sort(want.begin(), want.end());
            assert(got == want);
        }
        std::vector<Interval> keep;         // erase every other interval, re-verify
        for (size_t i = 0; i < live.size(); ++i) {
            if (i % 2) assert(t.erase(live[i]));
            else keep.push_back(live[i]);
        }
        assert(t.size() == keep.size());
        for (int p = 0; p <= 80; p += 7) {
            auto got = names(t.query(p));
            Names want;
            for (const auto& iv : keep) if (iv.contains(p)) want.push_back(iv.name);
            std::sort(got.begin(), got.end());
            std::sort(want.begin(), want.end());
            assert(got == want);
        }
    }

    std::cout << "All tests passed.\n";
    return 0;
}
