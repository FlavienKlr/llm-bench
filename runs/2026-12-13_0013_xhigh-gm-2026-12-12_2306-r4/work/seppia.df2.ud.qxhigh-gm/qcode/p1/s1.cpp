#include <algorithm>
#include <cassert>
#include <initializer_list>
#include <utility>
#include <vector>

struct Interval {
    int lo, hi;
};

bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}

bool operator<(const Interval& a, const Interval& b) {
    return std::make_pair(a.lo, a.hi) < std::make_pair(b.lo, b.hi);
}

// Interval tree: BST keyed by (lo, hi), augmented with the maximum hi in each
// subtree so point queries can prune. Supports duplicate intervals.
class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        Node *left, *right;
        explicit Node(const Interval& v) : iv(v), maxHi(v.hi), left(nullptr), right(nullptr) {}
    };
public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& v) { root = insertRec(root, v); }

    bool erase(const Interval& v) {  // removes one copy of v; true if found
        bool removed = false;
        root = eraseRec(root, v, removed);
        return removed;
    }

    // All intervals [lo, hi] with lo <= point <= hi (endpoints inclusive).
    std::vector<Interval> query(int point) const {
        std::vector<Interval> out;
        collect(root, point, out);
        return out;
    }

    bool empty() const { return root == nullptr; }

private:
    Node* root = nullptr;

    static int pull(Node* x) {  // recompute x->maxHi from children
        int m = x->iv.hi;
        if (x->left && x->left->maxHi > m) m = x->left->maxHi;
        if (x->right && x->right->maxHi > m) m = x->right->maxHi;
        return m;
    }

    static Node* insertRec(Node* x, const Interval& v) {
        if (!x) return new Node(v);
        if (v < x->iv) x->left = insertRec(x->left, v);
        else x->right = insertRec(x->right, v);  // ties go right: multiset
        x->maxHi = pull(x);
        return x;
    }

    static Node* eraseRec(Node* x, const Interval& v, bool& removed) {
        if (!x) return nullptr;
        if (v < x->iv) x->left = eraseRec(x->left, v, removed);
        else if (x->iv < v) x->right = eraseRec(x->right, v, removed);
        else {
            removed = true;
            if (!x->left)  { Node* r = x->right; delete x; return r; }
            if (!x->right) { Node* l = x->left;  delete x; return l; }
            Node* s = x->right;             // in-order successor takes over
            while (s->left) s = s->left;
            x->iv = s->iv;
            x->right = removeMin(x->right);
        }
        x->maxHi = pull(x);
        return x;
    }

    static Node* removeMin(Node* x) {
        if (!x->left) return x->right;
        x->left = removeMin(x->left);
        x->maxHi = pull(x);
        return x;
    }

    static void collect(Node* x, int p, std::vector<Interval>& out) {
        if (!x || x->maxHi < p) return;     // subtree cannot reach p
        collect(x->left, p, out);
        if (x->iv.lo <= p && p <= x->iv.hi) out.push_back(x->iv);
        if (x->iv.lo <= p) collect(x->right, p, out);  // right's lo >= this lo
    }

    static void destroy(Node* x) {
        if (!x) return;
        destroy(x->left);
        destroy(x->right);
        delete x;
    }
};

static std::vector<Interval> sorted(std::vector<Interval> v) {
    std::sort(v.begin(), v.end());
    return v;
}

// Assert that query(point) on t equals want, ignoring order.
static void check(const IntervalTree& t, int point, std::initializer_list<Interval> want) {
    std::vector<Interval> w(want);
    assert(sorted(t.query(point)) == sorted(w));
}

int main() {
    IntervalTree t;

    // Empty tree: queries find nothing, erase is a no-op.
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase({4, 7}));

    t.insert({1, 10});
    t.insert({2, 3});
    t.insert({4, 5});
    t.insert({6, 6});
    t.insert({1, 10});                       // duplicate interval
    t.insert({5, 6});
    assert(!t.empty());

    check(t, 3,   {{1, 10}, {1, 10}, {2, 3}});         // 3 = right endpoint
    check(t, 5,   {{1, 10}, {1, 10}, {4, 5}, {5, 6}}); // touching endpoints
    check(t, 6,   {{1, 10}, {1, 10}, {5, 6}, {6, 6}});
    check(t, 7,   {{1, 10}, {1, 10}});                 // falls in a gap
    check(t, 0,   {});                                 // before everything
    check(t, 100, {});                                 // after everything

    // Erase: hits, misses, and duplicate handling.
    assert(t.erase({4, 5}));
    assert(!t.erase({4, 5}));             // only one copy existed
    check(t, 4, {{1, 10}, {1, 10}});
    assert(t.erase({1, 10}));             // one copy remains
    check(t, 10, {{1, 10}});
    check(t, 1,  {{1, 10}});
    assert(t.erase({1, 10}));
    assert(!t.erase({1, 10}));
    check(t, 10, {});
    check(t, 1,  {});

    // Erasing a node with two children keeps maxima consistent.
    IntervalTree s;
    s.insert({2, 8});
    s.insert({1, 5});
    s.insert({3, 4});
    assert(s.erase({2, 8}));
    check(s, 8, {});
    check(s, 5, {{1, 5}});
    check(s, 3, {{1, 5}, {3, 4}});
    assert(s.erase({1, 5}));
    assert(s.erase({3, 4}));
    assert(s.empty());
    assert(s.query(3).empty());

    // Fresh tree: intervals touching at shared endpoints.
    IntervalTree u;
    u.insert({1, 2});
    u.insert({2, 3});
    u.insert({3, 4});
    check(u, 1, {{1, 2}});
    check(u, 2, {{1, 2}, {2, 3}});
    check(u, 3, {{2, 3}, {3, 4}});
    check(u, 4, {{3, 4}});

    // Larger pattern [i, i+4], i in 0..99, checked against brute force.
    IntervalTree big;
    for (int i = 0; i < 100; ++i) big.insert({i, i + 4});
    for (int round = 0; round < 2; ++round) {
        for (int p = -1; p <= 106; ++p) {
            std::vector<Interval> want;
            for (int i = round * 2; i < 100; i += 2)
                if (i <= p && p <= i + 4) want.push_back({i, i + 4});
            assert(sorted(big.query(p)) == want);
        }
        for (int i = round * 2; i < 100; i += 2) assert(big.erase({i, i + 4}));
    }
    assert(big.empty());

    return 0;
}
