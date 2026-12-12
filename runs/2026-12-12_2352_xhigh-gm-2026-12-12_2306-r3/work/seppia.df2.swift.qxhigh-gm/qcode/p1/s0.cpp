#include <algorithm>
#include <cassert>
#include <cstddef>
#include <utility>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

namespace {
std::vector<Interval> sorted(std::vector<Interval> v) {
    std::sort(v.begin(), v.end(), [](const Interval& a, const Interval& b) {
        return std::make_pair(a.lo, a.hi) < std::make_pair(b.lo, b.hi);
    });
    return v;
}
}  // namespace

struct Node {
    int lo, hi, maxHi;  // maxHi: max hi over this subtree (augmented for pruning)
    Node *left, *right;
    Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
};

class IntervalTree {
public:
    ~IntervalTree() { destroy(root_); }

    void insert(int lo, int hi) { insert(root_, lo, hi); }

    bool erase(int lo, int hi) {
        if (!contains(root_, lo, hi)) return false;
        root_ = remove(root_, lo, hi);
        return true;
    }

    // All intervals [l, h] with l <= p <= h (inclusive endpoints).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }

    std::size_t size() const { return count(root_); }

private:
    Node* root_ = nullptr;

    static void insert(Node*& cur, int lo, int hi) {
        if (!cur) { cur = new Node(lo, hi); return; }
        if (std::make_pair(lo, hi) < std::make_pair(cur->lo, cur->hi))
            insert(cur->left, lo, hi);
        else
            insert(cur->right, lo, hi);
        pull(cur);
    }

    static bool contains(const Node* n, int lo, int hi) {
        while (n) {
            auto t = std::make_pair(lo, hi), k = std::make_pair(n->lo, n->hi);
            if (t == k) return true;
            n = (t < k) ? n->left : n->right;
        }
        return false;
    }

    static Node* remove(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        auto t = std::make_pair(lo, hi), k = std::make_pair(n->lo, n->hi);
        if (t < k) n->left = remove(n->left, lo, hi);
        else if (t > k) n->right = remove(n->right, lo, hi);
        else if (!n->left) { Node* r = n->right; delete n; return r; }
        else if (!n->right) { Node* l = n->left; delete n; return l; }
        else {
            Node* s = n->right;
            while (s->left) s = s->left;
            n->lo = s->lo;
            n->hi = s->hi;
            n->right = remove(n->right, s->lo, s->hi);
        }
        pull(n);
        return n;
    }

    static void pull(Node* n) {
        int m = n->hi;
        if (n->left && n->left->maxHi > m) m = n->left->maxHi;
        if (n->right && n->right->maxHi > m) m = n->right->maxHi;
        n->maxHi = m;
    }

    static void collect(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHi < p) return;  // nothing in subtree reaches p
        collect(n->left, p, out);
        if (n->lo <= p) {
            if (n->hi >= p) out.push_back(Interval{n->lo, n->hi});
            collect(n->right, p, out);
        }
    }

    static std::size_t count(const Node* n) {
        return n ? 1 + count(n->left) + count(n->right) : 0;
    }

    static void destroy(Node* n) {
        if (n) { destroy(n->left); destroy(n->right); delete n; }
    }
};

int main() {
    IntervalTree t;
    assert(t.size() == 0);
    assert(t.query(0).empty());  // empty tree

    t.insert(1, 5); t.insert(6, 8); t.insert(10, 12);
    t.insert(13, 15); t.insert(7, 7);
    assert(t.size() == 5);

    // interior overlaps
    assert(sorted(t.query(4)) == std::vector<Interval>{{1, 5}});
    assert(sorted(t.query(7)) == (std::vector<Interval>{{6, 8}, {7, 7}}));
    // gaps and out-of-range queries
    assert(t.query(9).empty());
    assert(t.query(0).empty());
    assert(t.query(16).empty());
    // touching endpoints (inclusive on both ends)
    assert(sorted(t.query(5)) == std::vector<Interval>{{1, 5}});
    assert(sorted(t.query(8)) == std::vector<Interval>{{6, 8}});
    assert(sorted(t.query(10)) == std::vector<Interval>{{10, 12}});
    assert(sorted(t.query(12)) == std::vector<Interval>{{10, 12}});
    assert(sorted(t.query(13)) == std::vector<Interval>{{13, 15}});
    assert(sorted(t.query(15)) == std::vector<Interval>{{13, 15}});

    // erase
    assert(t.erase(13, 15));
    assert(t.size() == 4);
    assert(t.query(15).empty());  // also validates maxHi fixed after erase
    assert(t.query(13).empty());
    assert(!t.erase(13, 15));
    assert(!t.erase(100, 200));

    // duplicates
    t.insert(1, 5);
    assert(t.size() == 5);
    assert(sorted(t.query(5)) == (std::vector<Interval>{{1, 5}, {1, 5}}));
    assert(t.erase(1, 5));
    assert(t.size() == 4);
    assert(sorted(t.query(5)) == std::vector<Interval>{{1, 5}});

    // erase everything -> empty tree again
    t.erase(1, 5); t.erase(6, 8); t.erase(7, 7); t.erase(10, 12);
    assert(t.size() == 0);
    assert(t.query(7).empty());

    // reusable after emptying
    t.insert(-3, 3);
    assert(sorted(t.query(-3)) == std::vector<Interval>{{-3, 3}});
    assert(sorted(t.query(3)) == std::vector<Interval>{{-3, 3}});
    assert(t.query(4).empty());
    return 0;
}
