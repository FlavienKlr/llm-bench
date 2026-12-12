#include <cassert>
#include <algorithm>
#include <climits>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        return lo != o.lo ? lo < o.lo : hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv;
    int maxHi;
    Node* left;
    Node* right;
    explicit Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

// Interval tree: BST keyed on (lo, hi), augmented with subtree-maximum hi.
class IntervalTree {
    Node* root_ = nullptr;

    static int maxHi(const Node* n) { return n ? n->maxHi : INT_MIN; }

    static void clear(Node* n) {
        if (n) { clear(n->left); clear(n->right); delete n; }
    }

    Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv)      n->left  = insert(n->left, iv);
        else if (n->iv < iv) n->right = insert(n->right, iv);
        // duplicates are ignored (set semantics)
        n->maxHi = std::max(n->maxHi, iv.hi);
        return n;
    }

    Node* erase(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (iv < n->iv) {
            n->left = erase(n->left, iv);
        } else if (n->iv < iv) {
            n->right = erase(n->right, iv);
        } else {
            if (!n->left)  { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left;  delete n; return l; }
            Node* s = n->right;                 // in-order successor
            while (s->left) s = s->left;
            n->iv = s->iv;
            n->right = erase(n->right, s->iv);
        }
        n->maxHi = std::max(n->iv.hi, std::max(maxHi(n->left), maxHi(n->right)));
        return n;
    }

    void query(Node* n, int p, std::vector<Interval>& out) const {
        if (!n || n->maxHi < p) return;         // whole subtree ends before p
        query(n->left, p, out);
        if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
        if (n->iv.lo <= p) query(n->right, p, out);
    }

public:
    ~IntervalTree() { clear(root_); }

    void insert(const Interval& iv) { root_ = insert(root_, iv); }
    void erase(const Interval& iv)  { root_ = erase(root_, iv); }
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        query(root_, p, out);
        return out;
    }
    bool empty() const { return root_ == nullptr; }
};

int main() {
    // --- empty tree ---
    IntervalTree t;
    assert(t.empty());
    assert(t.query(42).empty());
    t.erase(Interval{1, 5});                    // erase on empty tree must not crash

    // --- build a tree ---
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({6, 6});
    t.insert({10, 12});
    t.insert({12, 20});
    t.insert({2, 2});
    t.insert({1, 5});                           // duplicate ignored
    assert(!t.empty());

    // --- overlaps around 5 ---
    auto q = t.query(5);
    std::sort(q.begin(), q.end());
    assert(q.size() == 3);
    assert(q[0] == Interval{1, 5});
    assert(q[1] == Interval{2, 2});
    assert(q[2] == Interval{3, 8});

    // --- touching endpoints count as overlapping ---
    q = t.query(8);
    assert(q.size() == 1 && q[0] == Interval{3, 8});
    q = t.query(6);
    std::sort(q.begin(), q.end());
    assert(q.size() == 2 && q[0] == Interval{3, 8} && q[1] == Interval{6, 6});
    q = t.query(12);
    assert(q.size() == 2 && q[0] == Interval{10, 12} && q[1] == Interval{12, 20});
    q = t.query(20);
    assert(q.size() == 1 && q[0] == Interval{12, 20});
    q = t.query(21);                            // point past every interval
    assert(q.empty());

    // --- erase ---
    t.erase({6, 6});
    q = t.query(6);
    assert(q.size() == 1 && q[0] == Interval{3, 8});

    t.erase({1, 5});
    q = t.query(5);
    assert(q.size() == 1 && q[0] == Interval{3, 8});

    t.erase({4, 4});                            // nonexistent interval: no crash

    // --- erase the interval that drove a subtree's max hi ---
    t.erase({3, 8});
    q = t.query(7);
    assert(q.empty());

    // --- empty the tree completely ---
    for (auto iv : std::vector<Interval>{{2, 2}, {10, 12}, {12, 20}}) t.erase(iv);
    assert(t.empty());
    assert(t.query(5).empty());
    t.insert({0, 100});
    assert(t.query(50).size() == 1);

    return 0;
}
