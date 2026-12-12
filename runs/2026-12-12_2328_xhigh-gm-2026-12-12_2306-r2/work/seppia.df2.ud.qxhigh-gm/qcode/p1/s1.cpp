#include <algorithm>
#include <cassert>
#include <vector>

struct Interval {
    int start, end;
    bool operator==(const Interval& o) const { return start == o.start && end == o.end; }
};

// Augmented BST keyed on (start, end); every node caches the maximum `end`
// in its subtree so point queries can prune large portions of the tree.
class IntervalTree {
    struct Node {
        Interval iv;
        int maxEnd;
        Node *left, *right;
        explicit Node(const Interval& i) : iv(i), maxEnd(i.end), left(nullptr), right(nullptr) {}
    };
    Node* root = nullptr;

    static bool lt(const Interval& a, const Interval& b) {
        return a.start != b.start ? a.start < b.start : a.end < b.end;
    }
    static void pull(Node* x) {
        x->maxEnd = x->iv.end;
        if (x->left)  x->maxEnd = std::max(x->maxEnd, x->left->maxEnd);
        if (x->right) x->maxEnd = std::max(x->maxEnd, x->right->maxEnd);
    }
    Node* insertRec(Node* x, const Interval& iv) {
        if (!x) return new Node(iv);
        if (lt(iv, x->iv)) x->left = insertRec(x->left, iv);
        else               x->right = insertRec(x->right, iv);
        pull(x);
        return x;
    }
    static Node* eraseMinRec(Node* y) {
        if (!y->left) return y->right;
        y->left = eraseMinRec(y->left);
        pull(y);
        return y;
    }
    Node* eraseRec(Node* x, const Interval& iv, bool& found) {
        if (!x) return nullptr;
        if (x->iv == iv) {
            found = true;
            if (!x->left)  return x->right;
            if (!x->right) return x->left;
            Node* succ = x->right;
            while (succ->left) succ = succ->left;  // in-order successor
            x->iv = succ->iv;                       // copy it up, then unlink the min
            x->right = eraseMinRec(x->right);
            pull(x);
            return x;
        }
        if (lt(x->iv, iv)) x->right = eraseRec(x->right, iv, found);
        else               x->left  = eraseRec(x->left, iv, found);
        pull(x);
        return x;
    }
    void queryRec(const Node* x, int p, std::vector<Interval>& out) const {
        if (!x || x->maxEnd < p) return;  // no interval here reaches p
        if (x->left && x->left->maxEnd >= p) queryRec(x->left, p, out);
        if (x->iv.start <= p && p <= x->iv.end) out.push_back(x->iv);
        if (p >= x->iv.start) queryRec(x->right, p, out); // right starts are >= x.start
    }
    void clear(Node* x) {
        if (!x) return;
        clear(x->left);
        clear(x->right);
        delete x;
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { clear(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root = insertRec(root, iv); }
    bool erase(const Interval& iv) {
        bool found = false;
        root = eraseRec(root, iv, found);
        return found;
    }
    // All intervals [start, end] with start <= p <= end (endpoints included).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        queryRec(root, p, out);
        return out;
    }
    bool empty() const { return root == nullptr; }
};

static std::vector<Interval> sorted(std::vector<Interval> v) {
    std::sort(v.begin(), v.end(), [](const Interval& a, const Interval& b) {
        return a.start != b.start ? a.start < b.start : a.end < b.end;
    });
    return v;
}

int main() {
    // --- empty tree ---
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(t.query(-5).empty());
    assert(!t.erase({4, 9}));

    // --- insert and query: overlaps and touching endpoints ---
    t.insert({1, 5});
    t.insert({2, 3});
    t.insert({6, 9});
    t.insert({8, 10});
    t.insert({15, 20});
    t.insert({0, 1});
    assert(!t.empty());
    assert(sorted(t.query(3)) == (std::vector<Interval>{{1, 5}, {2, 3}}));
    assert(sorted(t.query(1)) == (std::vector<Interval>{{0, 1}, {1, 5}})); // touching at 1
    assert(sorted(t.query(5)) == (std::vector<Interval>{{1, 5}}));          // right endpoint
    assert(sorted(t.query(6)) == (std::vector<Interval>{{6, 9}}));          // touches [1,5] at 5, no overlap
    assert(sorted(t.query(9)) == (std::vector<Interval>{{6, 9}, {8, 10}}));
    assert(sorted(t.query(15)) == (std::vector<Interval>{{15, 20}}));
    assert(sorted(t.query(4)) == (std::vector<Interval>{{1, 5}}));
    assert(t.query(11).empty());
    assert(t.query(100).empty());

    // --- erase ---
    assert(t.erase({2, 3}));
    assert(!t.erase({2, 3}));   // already gone
    assert(!t.erase({4, 7}));   // never existed
    assert(sorted(t.query(2)) == (std::vector<Interval>{{1, 5}}));
    assert(sorted(t.query(3)) == (std::vector<Interval>{{1, 5}}));

    // erase the root (two children); the tree must stay valid
    assert(t.erase({1, 5}));
    assert(t.query(5).empty());
    assert(sorted(t.query(1)) == (std::vector<Interval>{{0, 1}}));
    assert(sorted(t.query(8)) == (std::vector<Interval>{{6, 9}, {8, 10}}));

    // empty everything -> empty tree again
    for (Interval iv : {Interval{0, 1}, Interval{6, 9}, Interval{8, 10}, Interval{15, 20}})
        assert(t.erase(iv));
    assert(t.empty());
    assert(t.query(8).empty());
    assert(!t.erase({1, 5}));

    // --- two-children erase in a deeper tree ---
    IntervalTree u;
    u.insert({5, 10});
    u.insert({3, 4});
    u.insert({7, 8});
    u.insert({2, 9});
    u.insert({11, 20});
    assert(sorted(u.query(10)) == (std::vector<Interval>{{5, 10}}));
    assert(u.erase({5, 10}));            // root with two children
    assert(u.query(10).empty());
    assert(sorted(u.query(8)) == (std::vector<Interval>{{2, 9}, {7, 8}}));
    assert(sorted(u.query(3)) == (std::vector<Interval>{{2, 9}, {3, 4}}));
    assert(sorted(u.query(15)) == (std::vector<Interval>{{11, 20}}));

    // --- duplicate intervals are independent entries ---
    IntervalTree d;
    d.insert({1, 2});
    d.insert({1, 2});
    assert(d.erase({1, 2}));
    assert(sorted(d.query(1)) == (std::vector<Interval>{{1, 2}}));
    assert(d.erase({1, 2}));
    assert(d.empty());

    return 0;
}
