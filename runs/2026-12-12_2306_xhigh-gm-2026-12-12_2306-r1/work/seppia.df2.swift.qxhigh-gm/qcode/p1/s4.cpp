#include <cassert>
#include <climits>
#include <algorithm>
#include <utility>
#include <vector>

using Interval = std::pair<int, int>;  // inclusive [l, r]

struct IntervalTree {
    struct Node {
        int l, r, mx;
        Node *left, *right;
        Node(int a, int b) : l(a), r(b), mx(b), left(nullptr), right(nullptr) {}
    };
    Node* root = nullptr;

    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { destroy(root); }

    void insert(int l, int r) { assert(l <= r); root = insert(root, l, r); }
    void erase(int l, int r) { root = erase(root, l, r); }
    std::vector<Interval> query(int p) const {  // all intervals with l <= p <= r
        std::vector<Interval> out;
        collect(root, p, out);
        return out;
    }

private:
    static int mxOf(const Node* n) { return n ? n->mx : INT_MIN; }

    static Node* insert(Node* n, int l, int r) {
        if (!n) return new Node(l, r);
        if (Interval(l, r) < Interval(n->l, n->r)) n->left = insert(n->left, l, r);
        else if (Interval(l, r) > Interval(n->l, n->r)) n->right = insert(n->right, l, r);
        n->mx = std::max({n->r, mxOf(n->left), mxOf(n->right)});
        return n;
    }

    static Node* erase(Node* n, int l, int r) {  // removes one occurrence if present
        if (!n) return nullptr;
        if (Interval(l, r) < Interval(n->l, n->r)) n->left = erase(n->left, l, r);
        else if (Interval(l, r) > Interval(n->l, n->r)) n->right = erase(n->right, l, r);
        else if (!n->left)  { Node* x = n->right; delete n; return x; }
        else if (!n->right) { Node* x = n->left;  delete n; return x; }
        else {
            Node* s = n->right;
            while (s->left) s = s->left;
            n->l = s->l; n->r = s->r;
            n->right = erase(n->right, s->l, s->r);
        }
        n->mx = std::max({n->r, mxOf(n->left), mxOf(n->right)});
        return n;
    }

    static void collect(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || mxOf(n) < p) return;           // subtree ends before p
        collect(n->left, p, out);
        if (n->l <= p && p <= n->r) out.push_back({n->l, n->r});
        if (n->l <= p) collect(n->right, p, out); // right subtree starts after p
    }

    static void destroy(Node* n) {
        if (n) { destroy(n->left); destroy(n->right); delete n; }
    }
};

static std::vector<Interval> sorted(std::vector<Interval> v) {
    std::sort(v.begin(), v.end());
    return v;
}

int main() {
    IntervalTree t;
    // Empty tree: queries empty, erase is a no-op.
    assert(t.query(0).empty());
    t.erase(1, 2);
    assert(t.query(0).empty());

    for (auto iv : {Interval(1, 5), Interval(3, 8), Interval(6, 6),
                    Interval(10, 12), Interval(10, 10)})
        t.insert(iv.first, iv.second);

    assert(t.query(0).empty());  // before everything
    assert(sorted(t.query(2)) == std::vector<Interval>{{1, 5}});
    assert(sorted(t.query(4)) == std::vector<Interval>{{1, 5}, {3, 8}});
    // Touching endpoints count as overlap.
    assert(sorted(t.query(5)) == std::vector<Interval>{{1, 5}, {3, 8}});
    assert(sorted(t.query(6)) == std::vector<Interval>{{3, 8}, {6, 6}});
    assert(t.query(9).empty());  // gap between clusters
    assert(sorted(t.query(10)) == std::vector<Interval>{{10, 10}, {10, 12}});

    // Duplicates: erase removes only one copy.
    t.insert(4, 7);
    assert(sorted(t.query(6)) == std::vector<Interval>{{3, 8}, {4, 7}, {6, 6}});

    // Erase interior interval; maxima must stay correct.
    t.erase(3, 8);
    assert(sorted(t.query(4)) == std::vector<Interval>{{1, 5}});
    assert(sorted(t.query(5)) == std::vector<Interval>{{1, 5}});
    t.erase(99, 100);  // nonexistent: no-op
    assert(sorted(t.query(4)) == std::vector<Interval>{{1, 5}});

    // Pruning correctness after erasing intervals with large maxes.
    t.erase(10, 12);
    t.erase(10, 10);
    assert(t.query(11).empty());
    assert(t.query(10).empty());

    // Remove everything, then tree is empty again.
    t.erase(1, 5); t.erase(4, 7); t.erase(6, 6);
    assert(t.query(-100).empty());
    assert(t.query(1000).empty());
    return 0;
}
