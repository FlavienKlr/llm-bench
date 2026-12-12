// Interval tree: augmented BST keyed by left endpoint, storing subtree max hi.
// Closed intervals [lo, hi]; query(p) returns all intervals with lo <= p <= hi.
#include <algorithm>
#include <cassert>
#include <climits>
#include <cstdio>
#include <cstddef>
#include <utility>
#include <vector>

using Interval = std::pair<int, int>;

class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root_ = insert(root_, lo, hi);
    }
    // Removes one copy of [lo, hi] if present; no-op otherwise.
    void erase(int lo, int hi) { root_ = erase(root_, lo, hi); }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> out;
        collect(root_, point, out);
        return out;
    }
    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }

private:
    struct Node {
        int lo, hi, maxHi;
        Node *left, *right;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };
    Node *root_ = nullptr;
    std::size_t size_ = 0;

    static int maxHiOf(const Node* n) { return n ? n->maxHi : INT_MIN; }
    static void refresh(Node* n) {
        n->maxHi = std::max(n->hi, std::max(maxHiOf(n->left), maxHiOf(n->right)));
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left); destroy(n->right); delete n;
    }

    Node* insert(Node* cur, int lo, int hi) {
        if (!cur) { ++size_; return new Node(lo, hi); }
        if (Interval(lo, hi) < Interval(cur->lo, cur->hi))
            cur->left = insert(cur->left, lo, hi);
        else
            cur->right = insert(cur->right, lo, hi);
        cur->maxHi = std::max(cur->maxHi, hi);
        return cur;
    }

    void collect(const Node* cur, int p, std::vector<Interval>& out) const {
        if (!cur) return;
        if (cur->left && cur->left->maxHi >= p) collect(cur->left, p, out);
        if (cur->lo <= p && p <= cur->hi) out.push_back({cur->lo, cur->hi});
        if (p >= cur->lo) collect(cur->right, p, out);
    }

    Node* eraseMin(Node* cur) {
        if (!cur->left) { Node* r = cur->right; delete cur; return r; }
        cur->left = eraseMin(cur->left);
        refresh(cur);
        return cur;
    }

    Node* erase(Node* cur, int lo, int hi) {
        if (!cur) return nullptr;
        const Interval target(lo, hi), key(cur->lo, cur->hi);
        if (target < key) {
            cur->left = erase(cur->left, lo, hi);
        } else if (key < target) {
            cur->right = erase(cur->right, lo, hi);
        } else {
            --size_;
            if (!cur->left)  { Node* r = cur->right; delete cur; return r; }
            if (!cur->right) { Node* l = cur->left;  delete cur; return l; }
            Node* succ = cur->right;
            while (succ->left) succ = succ->left;
            cur->lo = succ->lo; cur->hi = succ->hi;
            cur->right = eraseMin(cur->right);
        }
        refresh(cur);
        return cur;
    }
};

static bool contains(const std::vector<Interval>& v, Interval x) {
    return std::find(v.begin(), v.end(), x) != v.end();
}

int main() {
    // ---- empty tree ----
    {
        IntervalTree t;
        assert(t.empty() && t.size() == 0);
        assert(t.query(-100).empty());
        assert(t.query(100).empty());
        t.erase(1, 5);                       // erasing from an empty tree is safe
        assert(t.empty());
    }

    // ---- overlaps, endpoints, gaps ----
    IntervalTree t;
    t.insert(-3, 1); t.insert(0, 4); t.insert(2, 6);
    t.insert(7, 9);  t.insert(-10, -5); t.insert(1, 1);
    assert(t.size() == 6);

    auto q = t.query(0);
    assert(q.size() == 2 && contains(q, {-3, 1}) && contains(q, {0, 4}));
    q = t.query(1);   // endpoint of [-3,1] and lo of degenerate [1,1]
    assert(q.size() == 3 && contains(q, {-3, 1}) && contains(q, {0, 4}) && contains(q, {1, 1}));
    q = t.query(4);   // hi endpoint of [0,4], interior of [2,6]
    assert(q.size() == 2 && contains(q, {0, 4}) && contains(q, {2, 6}));
    assert(t.query(-10).size() == 1 && contains(t.query(-10), {-10, -5}));
    assert(t.query(9).size() == 1 && contains(t.query(9), {7, 9}));
    assert(t.query(-4).empty());
    assert(t.query(-100).empty() && t.query(100).empty());

    // ---- touching endpoints of two intervals ----
    {
        IntervalTree u;
        u.insert(1, 3); u.insert(3, 5);
        auto a = u.query(3);                 // closed intervals meet at 3
        assert(a.size() == 2 && contains(a, {1, 3}) && contains(a, {3, 5}));
        assert(u.query(2).size() == 1 && contains(u.query(2), {1, 3}));
        u.erase(3, 5);
        assert(u.size() == 1);
        a = u.query(3);
        assert(a.size() == 1 && a[0] == Interval(1, 3));
        assert(u.query(5).empty());
        u.erase(1, 3);
        assert(u.empty() && u.query(3).empty());
        u.erase(1, 3);                       // erasing an absent interval is safe
        assert(u.empty());
    }

    // ---- erase in a larger tree (checks max-hi stays correct) ----
    t.erase(0, 4);
    q = t.query(0);
    assert(q.size() == 1 && q[0] == Interval(-3, 1));
    t.erase(-10, -5); t.erase(7, 9); t.erase(123, 456);
    assert(t.size() == 3);
    q = t.query(5);
    assert(q.size() == 1 && q[0] == Interval(2, 6));
    q = t.query(1);
    assert(q.size() == 2 && contains(q, {-3, 1}) && contains(q, {1, 1}));
    assert(t.query(-3).size() == 1 && contains(t.query(-3), {-3, 1}));

    // ---- completeness over many overlapping intervals ----
    IntervalTree m;
    for (int i = 0; i < 50; ++i) m.insert(i, i + 10);
    for (int p = 0; p < 50; ++p) {
        int first = std::max(0, p - 10), last = std::min(p, 49);
        assert(m.query(p).size() == static_cast<std::size_t>(last - first + 1));
    }

    std::puts("All tests passed.");
    return 0;
}
