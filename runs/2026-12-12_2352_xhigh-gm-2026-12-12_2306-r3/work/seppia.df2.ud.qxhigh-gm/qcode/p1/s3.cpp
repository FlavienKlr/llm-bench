#include <cassert>
#include <climits>
#include <algorithm>
#include <vector>

// A closed interval [lo, hi]. Overlap means sharing at least one point, so
// intervals touching at an endpoint (e.g. [8,10] and [10,12] at 10) overlap.
struct Interval {
    int lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

namespace {

struct Node {
    Interval iv;
    int maxHi;            // max hi over the whole subtree rooted here
    Node* left;
    Node* right;
    explicit Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

int subMax(const Node* n) { return n ? n->maxHi : INT_MIN; }

void pull(Node* n) {
    n->maxHi = std::max(n->iv.hi, std::max(subMax(n->left), subMax(n->right)));
}

Node* insertRec(Node* n, const Interval& iv) {
    if (!n) return new Node(iv);
    if (iv.lo < n->iv.lo) n->left = insertRec(n->left, iv);
    else                  n->right = insertRec(n->right, iv);
    pull(n);
    return n;
}

bool eraseRec(Node*& n, const Interval& iv) {
    if (!n) return false;
    if (iv.lo < n->iv.lo) {
        if (eraseRec(n->left, iv)) { pull(n); return true; }
        return false;
    }
    if (n->iv.lo == iv.lo && n->iv.hi == iv.hi) {
        Node* dead = n;
        if (!n->left)       n = n->right;
        else if (!n->right) n = n->left;
        else {
            Node* s = n->right;                 // in-order successor
            while (s->left) s = s->left;
            n->iv = s->iv;                      // move successor's data into this node
            assert(eraseRec(n->right, s->iv));  // remove the successor node
        }
        delete dead;
        if (n) pull(n);
        return true;
    }
    if (eraseRec(n->right, iv)) { pull(n); return true; }
    return false;
}

void collect(const Node* n, int p, std::vector<Interval>& out) {
    if (!n || n->maxHi < p) return;             // nothing in this subtree reaches p
    if (n->iv.lo <= p && n->iv.hi >= p) out.push_back(n->iv);
    collect(n->left, p, out);
    if (n->iv.lo <= p)                         // all right-subtree keys are >= n->iv.lo
        collect(n->right, p, out);
}

void clearRec(Node* n) {
    if (!n) return;
    clearRec(n->left);
    clearRec(n->right);
    delete n;
}

}  // namespace

class IntervalTree {
public:
    void insert(const Interval& iv) { root_ = insertRec(root_, iv); }

    // Removes one interval equal to iv; returns true if one was removed.
    bool erase(const Interval& iv) { return eraseRec(root_, iv); }

    // All inserted intervals containing p, sorted by (lo, hi).
    std::vector<Interval> queryPoint(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end(), [](const Interval& a, const Interval& b) {
            return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
        });
        return out;
    }

    bool empty() const { return root_ == nullptr; }

    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { clearRec(root_); }

private:
    Node* root_ = nullptr;
};

static bool has(const std::vector<Interval>& v, int lo, int hi) {
    for (const Interval& i : v) if (i == Interval{lo, hi}) return true;
    return false;
}

int main() {
    IntervalTree t;

    // --- empty tree ---
    assert(t.empty());
    assert(t.queryPoint(0).empty());
    assert(t.queryPoint(42).empty());
    assert(!t.erase({7, 9}));
    assert(t.empty());

    // --- build a tree ---
    t.insert({1, 4});
    t.insert({3, 7});
    t.insert({8, 10});
    t.insert({10, 12});
    t.insert({5, 9});
    t.insert({20, 25});
    t.insert({2, 2});
    assert(!t.empty());

    // --- overlaps ---
    auto v = t.queryPoint(5);                       // [3,7] and [5,9]
    assert(v.size() == 2 && has(v, 3, 7) && has(v, 5, 9));
    assert(t.queryPoint(1).size() == 1 && has(t.queryPoint(1), 1, 4));
    v = t.queryPoint(6);                            // [3,7] and [5,9]
    assert(v.size() == 2 && has(v, 3, 7) && has(v, 5, 9));
    v = t.queryPoint(2);                            // [1,4] and [2,2]
    assert(v.size() == 2 && has(v, 1, 4) && has(v, 2, 2));
    assert(t.queryPoint(20).size() == 1 && has(t.queryPoint(20), 20, 25));
    // gaps: points covered by no interval
    assert(t.queryPoint(0).empty());
    assert(t.queryPoint(13).empty());
    assert(t.queryPoint(100).empty());

    // --- touching endpoints: [8,10] and [10,12] share the point 10 ---
    v = t.queryPoint(10);
    assert(v.size() == 2 && has(v, 8, 10) && has(v, 10, 12));

    // --- erase ---
    assert(!t.erase({99, 100}));                    // not present
    assert(t.erase({20, 25}));
    assert(!t.erase({20, 25}));
    assert(t.queryPoint(20).empty());
    assert(t.erase({3, 7}));                        // two-children node (successor copy)
    v = t.queryPoint(5);
    assert(v.size() == 1 && has(v, 5, 9));          // [5,9] survived via successor
    assert(t.erase({5, 9}));
    assert(t.queryPoint(5).empty());
    assert(t.erase({1, 4}));
    assert(t.erase({8, 10}));
    assert(t.erase({10, 12}));
    assert(t.erase({2, 2}));
    assert(t.empty());

    // --- duplicates: erase removes exactly one copy ---
    IntervalTree d;
    d.insert({4, 6});
    d.insert({4, 6});
    assert(d.queryPoint(5).size() == 2);
    assert(d.erase({4, 6}));
    assert(d.queryPoint(5).size() == 1);
    assert(d.erase({4, 6}));
    assert(d.queryPoint(5).empty());
    assert(d.empty());

    // --- pruning stress: disjoint point-intervals, exact hits and misses ---
    IntervalTree big;
    for (int i = 0; i < 50; ++i) big.insert({i * 10, i * 10 + 5});
    for (int i = 0; i < 50; ++i) {
        auto r = big.queryPoint(i * 10 + 3);
        assert(r.size() == 1 && r[0] == Interval{i * 10, i * 10 + 5});
        assert(big.queryPoint(i * 10 + 7).empty());
    }

    return 0;
}
