#include <algorithm>
#include <cassert>
#include <vector>

// Inclusive interval [lo, hi]: it overlaps point p exactly when lo <= p <= hi.
struct Interval {
    int lo;
    int hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

// Interval tree: a BST keyed by interval start, augmented with the largest end
// stored in each subtree so that stabbing queries can be pruned.
class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;   // maximum hi among this node and its descendants
        Node* left;
        Node* right;
        explicit Node(Interval i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };

    Node* root_ = nullptr;

    static void refreshMax(Node* n) {
        int m = n->iv.hi;
        if (n->left) m = std::max(m, n->left->maxHi);
        if (n->right) m = std::max(m, n->right->maxHi);
        n->maxHi = m;
    }

    static Node* insert(Node* n, Interval iv) {
        if (!n) return new Node(iv);
        if (iv.lo < n->iv.lo) n->left = insert(n->left, iv);
        else n->right = insert(n->right, iv);
        refreshMax(n);
        return n;
    }

    // Removes one node storing exactly iv; returns true if such a node existed.
    static bool eraseAt(Node*& n, Interval iv) {
        if (!n) return false;
        if (iv.lo < n->iv.lo) return eraseAt(n->left, iv);
        if (n->iv.lo < iv.lo) return eraseAt(n->right, iv);
        if (iv.hi != n->iv.hi) return eraseAt(n->right, iv);  // equal starts go right
        Node* victim = n;
        if (!n->left) n = n->right;
        else if (!n->right) n = n->left;
        else {
            Node* s = n->right;
            while (s->left) s = s->left;   // in-order successor takes the slot
            n->iv = s->iv;
            eraseAt(n->right, s->iv);
        }
        delete victim;
        refreshMax(n);
        return true;
    }

    static void collect(Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHi < p) return;                    // whole subtree ends before p
        collect(n->left, p, out);
        if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
        if (n->iv.lo <= p) collect(n->right, p, out);      // right starts are >= n->iv.lo
    }

    static void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { clear(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) { root_ = insert(root_, iv); }
    bool erase(Interval iv) { return eraseAt(root_, iv); }
    bool empty() const { return root_ == nullptr; }

    // All intervals containing p, sorted by start; touching endpoints count.
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end(),
                  [](const Interval& a, const Interval& b) { return a.lo < b.lo; });
        return out;
    }
};

int main() {
    // --- Empty tree ---
    IntervalTree empty;
    assert(empty.empty());
    assert(empty.query(7).empty());
    assert(!empty.erase({1, 2}));

    // --- Overlaps ---
    IntervalTree t;
    for (Interval iv : {Interval{1, 5}, Interval{2, 3}, Interval{3, 3},
                        Interval{6, 9}, Interval{8, 20}})
        t.insert(iv);
    assert(!t.empty());
    assert(t.query(0).empty());
    assert(t.query(21).empty());
    std::vector<Interval> r = t.query(3);
    assert(r.size() == 3);
    assert(r[0] == Interval{1, 5} && r[1] == Interval{2, 3} && r[2] == Interval{3, 3});

    // --- Touching endpoints ---
    assert(t.query(5).size() == 1);   // [1,5] ends exactly at 5
    assert(t.query(6).size() == 1);   // [6,9] starts exactly at 6
    assert(t.query(9).size() == 2);   // [6,9] and [8,20]
    assert(t.query(10).size() == 1);  // [8,20]

    IntervalTree touch;
    touch.insert({1, 4});
    touch.insert({4, 7});
    assert(touch.query(4).size() == 2);  // intervals sharing an endpoint
    assert(touch.query(3).size() == 1);
    assert(touch.query(8).empty());

    // --- Erase ---
    assert(t.erase({2, 3}));
    assert(!t.erase({2, 3}));            // already removed
    r = t.query(3);
    assert(r.size() == 2 && r[0] == Interval{1, 5} && r[1] == Interval{3, 3});
    assert(t.query(2).size() == 1);      // only [1,5] covers 2 now

    // Erase a node with two children (successor-replacement path).
    IntervalTree d;
    d.insert({5, 9});
    d.insert({2, 3});
    d.insert({7, 8});
    assert(d.query(8).size() == 2);
    assert(d.erase({5, 9}));
    r = d.query(8);
    assert(r.size() == 1 && r[0] == Interval{7, 8});
    assert(d.query(2).size() == 1);
    assert(d.query(9).empty());          // a stale maximum would fail this

    // Duplicates: erase drops one copy.
    t.insert({1, 5});
    assert(t.query(2).size() == 2);
    assert(t.erase({1, 5}));
    assert(t.query(2).size() == 1);

    // Erase everything again.
    IntervalTree e;
    e.insert({5, 5});
    e.insert({1, 9});
    assert(e.query(5).size() == 2);
    assert(e.erase({1, 9}));
    assert(e.erase({5, 5}));
    assert(e.empty());
    assert(e.query(5).empty());
    assert(!e.erase({5, 5}));

    return 0;
}
