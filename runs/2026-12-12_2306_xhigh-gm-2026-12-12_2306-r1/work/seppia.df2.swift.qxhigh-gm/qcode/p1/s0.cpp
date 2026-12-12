#include <algorithm>
#include <cassert>
#include <climits>
#include <initializer_list>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        return lo != o.lo ? lo < o.lo : hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

// Augmented BST keyed by interval start; each node caches the maximum
// endpoint (hi) in its subtree so queries can prune whole subtrees.
// A node's interval overlaps point p iff lo <= p && hi >= p (closed).
class IntervalTree {
public:
    void insert(Interval iv) { root_ = ins(root_, iv); }

    bool erase(const Interval& iv) {
        bool found = false;
        root_ = eraseNode(root_, iv, found);
        return found;
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> out;
        visit(root_, point, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root_ == nullptr; }

    ~IntervalTree() { dispose(root_); }

private:
    struct Node {
        Interval iv;
        int maxEnd;
        Node* left;
        Node* right;
        explicit Node(Interval i) : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
    };
    Node* root_ = nullptr;

    static int subMax(Node* n) { return n ? n->maxEnd : INT_MIN; }

    void refresh(Node* n) {
        n->maxEnd = std::max({n->iv.hi, subMax(n->left), subMax(n->right)});
    }

    Node* ins(Node* n, Interval iv) {
        if (!n) return new Node(iv);
        if (!(n->iv < iv)) n->left = ins(n->left, iv);  // duplicates go left
        else n->right = ins(n->right, iv);
        refresh(n);
        return n;
    }

    Node* eraseMin(Node* n, Interval& removed) {
        if (!n->left) {
            removed = n->iv;
            Node* r = n->right;
            delete n;
            return r;
        }
        n->left = eraseMin(n->left, removed);
        refresh(n);
        return n;
    }

    Node* eraseNode(Node* n, const Interval& iv, bool& found) {
        if (!n) return nullptr;
        if (iv < n->iv) n->left = eraseNode(n->left, iv, found);
        else if (n->iv < iv) n->right = eraseNode(n->right, iv, found);
        else {
            found = true;
            if (!n->left) { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left; delete n; return l; }
            Interval succ;
            n->right = eraseMin(n->right, succ);
            std::swap(n->iv, succ);
        }
        refresh(n);
        return n;
    }

    void visit(const Node* n, int p, std::vector<Interval>& out) const {
        if (!n || n->maxEnd < p) return;  // no interval here ends at/after p
        visit(n->left, p, out);
        if (n->iv.lo <= p) {
            if (n->iv.hi >= p) out.push_back(n->iv);
            visit(n->right, p, out);  // only right subtrees can hold lo <= p
        }
    }

    void dispose(Node* n) {
        if (!n) return;
        dispose(n->left);
        dispose(n->right);
        delete n;
    }
};

static std::vector<Interval> V(std::initializer_list<Interval> il) {
    std::vector<Interval> v(il);
    std::sort(v.begin(), v.end());
    return v;
}

int main() {
    IntervalTree t;

    // Empty tree.
    assert(t.empty());
    assert(t.query(0).empty());

    t.insert({1, 5});
    t.insert({10, 15});
    t.insert({3, 7});
    t.insert({2, 10});
    assert(!t.empty());

    // Interior overlap.
    assert(t.query(4) == V({{1, 5}, {2, 10}, {3, 7}}));
    // Touching endpoints (closed intervals): p == hi and p == lo.
    assert(t.query(10) == V({{2, 10}, {10, 15}}));
    assert(t.query(15) == V({{10, 15}}));
    // lo touching / just outside.
    assert(t.query(1) == V({{1, 5}}));
    assert(t.query(0).empty());
    assert(t.query(16).empty());

    // Erase an interior interval.
    assert(t.erase({3, 7}));
    assert(t.query(4) == V({{1, 5}, {2, 10}}));
    // Erase an interval needed for a touching-endpoint query.
    assert(t.erase({10, 15}));
    assert(t.query(10) == V({{2, 10}}));
    assert(!t.erase({99, 99}));  // erasing an absent interval fails

    // Erase everything; pruning must stay sound afterwards.
    t.erase({1, 5});
    t.erase({2, 10});
    assert(t.empty());
    assert(t.query(5).empty());

    // maxEnd pruning: query beyond every hi, plus lo-touching again.
    t.insert({100, 200});
    t.insert({1, 50});
    assert(t.query(60).empty());
    assert(t.query(150) == V({{100, 200}}));
    assert(t.query(100) == V({{100, 200}}));

    return 0;
}
