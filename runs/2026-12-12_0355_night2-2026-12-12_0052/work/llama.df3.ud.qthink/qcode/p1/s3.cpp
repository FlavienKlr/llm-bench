// Interval tree: an AVL tree keyed by (left, right), augmented with the maximum
// right endpoint of each subtree so that queries can prune whole branches.
// Intervals are CLOSED: [l, r] overlaps the point p  <=>  l <= p <= r.

#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <iostream>
#include <vector>

struct Interval {
    int l, r;
    bool operator<(const Interval& o) const { return l != o.l ? l < o.l : r < o.r; }
    bool operator==(const Interval& o) const { return l == o.l && r == o.r; }
};

class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool insert(const Interval& iv) {           // false if an identical one is stored
        bool added = false;
        root_ = insert(root_, iv, added);
        if (added) ++size_;
        return added;
    }
    bool erase(const Interval& iv) {            // false if not stored
        bool removed = false;
        root_ = erase(root_, iv, removed);
        if (removed) --size_;
        return removed;
    }
    std::vector<Interval> query(int p) const {  // all intervals containing p, ascending
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }
    bool empty() const { return root_ == nullptr; }
    std::size_t size() const { return size_; }

private:
    struct Node {
        Interval iv;
        int maxR, h;
        Node *left, *right;
        explicit Node(const Interval& v) : iv(v), maxR(v.r), h(1), left(nullptr), right(nullptr) {}
    };
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static int hOf(const Node* n) { return n ? n->h : 0; }
    static int maxOf(const Node* n) { return n ? n->maxR : INT_MIN; }
    static void refresh(Node* n) {
        n->h = 1 + std::max(hOf(n->left), hOf(n->right));
        n->maxR = std::max(n->iv.r, std::max(maxOf(n->left), maxOf(n->right)));
    }
    static Node* rotRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        refresh(y); refresh(x);
        return x;
    }
    static Node* rotLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        refresh(x); refresh(y);
        return y;
    }
    static Node* rebalance(Node* n) {
        refresh(n);
        int bf = hOf(n->left) - hOf(n->right);
        if (bf > 1) {
            if (hOf(n->left->left) < hOf(n->left->right)) n->left = rotLeft(n->left);
            return rotRight(n);
        }
        if (bf < -1) {
            if (hOf(n->right->right) < hOf(n->right->left)) n->right = rotRight(n->right);
            return rotLeft(n);
        }
        return n;
    }
    static Node* insert(Node* n, const Interval& iv, bool& added) {
        if (!n) { added = true; return new Node(iv); }
        if (iv < n->iv) n->left = insert(n->left, iv, added);
        else if (n->iv < iv) n->right = insert(n->right, iv, added);
        else return n;                                // duplicates are kept once
        return rebalance(n);
    }
    static Node* erase(Node* n, const Interval& iv, bool& removed) {
        if (!n) return nullptr;
        if (iv < n->iv) n->left = erase(n->left, iv, removed);
        else if (n->iv < iv) n->right = erase(n->right, iv, removed);
        else {
            removed = true;
            if (!n->left) { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left; delete n; return l; }
            Node* succ = n->right;                    // promote the in-order successor ...
            while (succ->left) succ = succ->left;
            n->iv = succ->iv;
            bool dummy = false;
            n->right = erase(n->right, succ->iv, dummy);  // ... and delete it below
        }
        return rebalance(n);
    }
    static void collect(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxR < p) return;                          // subtree ends before p
        if (p < n->iv.l) { collect(n->left, p, out); return; }  // right starts too late
        collect(n->left, p, out);
        if (p <= n->iv.r) out.push_back(n->iv);
        collect(n->right, p, out);
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left); destroy(n->right); delete n;
    }
};

static bool has(const std::vector<Interval>& v, int l, int r) {
    return std::any_of(v.begin(), v.end(),
                       [l, r](const Interval& i) { return i.l == l && i.r == r; });
}

int main() {
    // ---- empty tree ----
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty() && t.query(-1000).empty() && t.query(1000).empty());
    assert(!t.erase(Interval{5, 9}) && t.empty());

    // ---- insert, overlap, result order ----
    for (Interval iv : {Interval{1, 5}, Interval{6, 9}, Interval{8, 10}, Interval{30, 40}})
        assert(t.insert(iv));
    assert(!t.insert(Interval{8, 10}));                     // duplicate ignored
    assert(t.size() == 4 && !t.empty());
    assert(t.query(0).empty() && t.query(41).empty());      // outside everything
    assert(t.query(3).size() == 1 && has(t.query(3), 1, 5));
    assert(t.query(5).size() == 1 && has(t.query(5), 1, 5));  // right endpoint
    assert(t.query(7).size() == 1 && has(t.query(7), 6, 9));
    auto q = t.query(8);                                     // hits [6,9] and [8,10]
    assert(q.size() == 2 && has(q, 6, 9) && has(q, 8, 10) && q[0].l == 6 && q[1].l == 8);
    assert(t.query(40).size() == 1 && has(t.query(40), 30, 40));

    // ---- touching endpoints (closed intervals share the point) ----
    IntervalTree u;
    u.insert(Interval{2, 4}); u.insert(Interval{4, 6}); u.insert(Interval{6, 6});
    q = u.query(4);                                          // [2,4] and [4,6]
    assert(q.size() == 2 && has(q, 2, 4) && has(q, 4, 6));
    q = u.query(6);                                          // [4,6] and [6,6]
    assert(q.size() == 2 && has(q, 4, 6) && has(q, 6, 6));
    assert(u.query(2).size() == 1 && has(u.query(2), 2, 4));  // left endpoint only
    assert(u.query(5).size() == 1 && has(u.query(5), 4, 6));
    assert(u.query(1).empty() && u.query(7).empty());

    // ---- erase ----
    assert(t.erase(Interval{8, 10}));
    assert(t.size() == 3 && t.query(8).size() == 1 && has(t.query(8), 6, 9));
    assert(t.query(10).empty());
    assert(!t.erase(Interval{8, 10}) && !t.erase(Interval{1, 6}));
    assert(t.erase(Interval{30, 40}) && t.erase(Interval{1, 5}) && t.erase(Interval{6, 9}));
    assert(t.empty() && t.size() == 0 && t.query(7).empty());

    // ---- randomized cross-check against a brute-force list ----
    std::vector<Interval> ref;
    unsigned seed = 20240607u;
    auto rnd = [&seed] { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
    IntervalTree r;
    for (int step = 0; step < 20000; ++step) {
        int lo = static_cast<int>(rnd() % 40);
        Interval iv{lo, lo + static_cast<int>(rnd() % 25)};
        if (!ref.empty() && (rnd() & 1u)) {
            auto it = ref.begin() + static_cast<std::ptrdiff_t>(rnd() % ref.size());
            assert(r.erase(*it));
            ref.erase(it);
        } else if (std::find(ref.begin(), ref.end(), iv) == ref.end()) {
            assert(r.insert(iv));
            ref.push_back(iv);
        }
        if (step % 7 == 0) {
            std::vector<Interval> want = ref;
            std::sort(want.begin(), want.end());
            assert(r.query(static_cast<int>(rnd() % 70) - 5) == want);
        }
    }
    std::cout << "all tests passed (" << r.size() << " intervals left)\n";
    return 0;
}
