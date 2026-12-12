#include <algorithm>
#include <cassert>
#include <limits>
#include <vector>

struct Interval {
    int low, high;
    Interval(int l = 0, int h = 0) : low(l), high(h) {}
    bool operator==(const Interval& o) const { return low == o.low && high == o.high; }
};

namespace {
struct Node {
    Interval iv;
    int maxEnd;          // max high in this subtree (augmented key)
    Node* left;
    Node* right;
    explicit Node(const Interval& i)
        : iv(i), maxEnd(i.high), left(nullptr), right(nullptr) {}
};

// Order by (low, high) so equal intervals stay distinct-but-comparable.
inline bool less(const Interval& a, const Interval& b) {
    return a.low < b.low || (a.low == b.low && a.high < b.high);
}
inline int safeMaxEnd(const Node* n) {
    return n ? n->maxEnd : std::numeric_limits<int>::min();
}
}

class IntervalTree {
public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { destroy(root_); }

    void insert(const Interval& iv) { root_ = insert(root_, iv); }

    bool erase(const Interval& iv) {
        bool removed = false;
        root_ = erase(root_, iv, removed);
        return removed;
    }

    // Every interval with low <= p <= high (touching endpoints included).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        query(root_, p, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }

private:
    Node* root_;

    static void pull(Node* n) {
        int m = n->iv.high;
        m = std::max(m, safeMaxEnd(n->left));
        m = std::max(m, safeMaxEnd(n->right));
        n->maxEnd = m;
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    static Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (less(iv, n->iv)) n->left = insert(n->left, iv);
        else                 n->right = insert(n->right, iv);
        pull(n);
        return n;
    }

    static Node* eraseMin(Node* n) {
        if (!n->left) { Node* r = n->right; delete n; return r; }
        n->left = eraseMin(n->left);
        pull(n);
        return n;
    }

    static Node* erase(Node* n, const Interval& iv, bool& removed) {
        if (!n) return nullptr;
        if (less(iv, n->iv)) {
            n->left = erase(n->left, iv, removed);
        } else if (less(n->iv, iv)) {
            n->right = erase(n->right, iv, removed);
        } else { // found an equal interval
            removed = true;
            if (!n->left)  { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left;  delete n; return l; }
            Node* succ = n->right;                 // in-order successor
            while (succ->left) succ = succ->left;
            n->iv = succ->iv;
            n->right = eraseMin(n->right);
        }
        pull(n);
        return n;
    }

    static void query(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxEnd < p) return;   // prune: nothing here reaches p
        query(n->left, p, out);
        if (n->iv.low <= p && n->iv.high >= p) out.push_back(n->iv);
        if (n->iv.low <= p) query(n->right, p, out); // right subtree lows >= n->low
    }
};

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());

    t.insert({2, 6});
    t.insert({1, 3});
    t.insert({8, 10});
    t.insert({15, 18});
    t.insert({17, 20});

    // 5 lies inside [2,6] only.
    auto r = t.query(5);
    assert(r.size() == 1 && r[0] == Interval(2, 6));

    // Touching endpoints count: 2 is low of [2,6] and inside [1,3].
    r = t.query(2);
    assert(r.size() == 2);

    // 3 is high of [1,3] and inside [2,6].
    r = t.query(3);
    assert(r.size() == 2);

    // 18 is high of [15,18] (touch) and inside [17,20].
    r = t.query(18);
    assert(r.size() == 2);

    // Outside everything.
    assert(t.query(0).empty());

    // Erase an existing interval; augmented maxes must stay correct.
    assert(t.erase({8, 10}));
    assert(!t.erase({8, 10}));            // already gone
    assert(t.query(8).empty());
    assert(t.query(9).empty());

    // Erase the root interval and re-check coverage.
    assert(t.erase({2, 6}));
    assert(t.query(5).empty());           // [1,3] ends before 5
    r = t.query(2);
    assert(r.size() == 1 && r[0] == Interval(1, 3));

    assert(t.erase({1, 3}));
    assert(t.query(1).empty());

    // Only [15,18] and [17,20] remain.
    assert(!t.empty());
    r = t.query(19);
    assert(r.size() == 1 && r[0] == Interval(17, 20));

    // Drain the tree down to empty.
    assert(t.erase({17, 20}));
    assert(t.erase({15, 18}));
    assert(t.empty());
    assert(t.query(16).empty());

    return 0;
}
