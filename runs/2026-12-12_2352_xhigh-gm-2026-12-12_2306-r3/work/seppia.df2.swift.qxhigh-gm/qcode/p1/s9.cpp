#include <cassert>
#include <climits>
#include <utility>
#include <vector>
#include <algorithm>

// Interval tree: each node stores [lo, hi]; subtrees are augmented with
// maxEnd = maximum hi in that subtree, used to prune point queries.
struct IntervalTree {
    struct Node {
        long long lo, hi, maxEnd;
        Node *left, *right;
        explicit Node(long long l, long long h)
            : lo(l), hi(h), maxEnd(h), left(nullptr), right(nullptr) {}
    };

    Node *root = nullptr;
    size_t size_ = 0;
    bool removed_ = false;

    void insert(long long lo, long long hi) {
        assert(lo <= hi);
        root = insertRec(root, lo, hi);
    }

    bool erase(long long lo, long long hi) {  // removes one matching interval
        removed_ = false;
        root = eraseRec(root, lo, hi);
        return removed_;
    }

    // All stored intervals [l, h] with l <= p <= h (closed; touching counts).
    std::vector<std::pair<long long, long long>> queryPoint(long long p) const {
        std::vector<std::pair<long long, long long>> out;
        queryRec(root, p, out);
        return out;
    }

    bool empty() const { return size_ == 0; }
    ~IntervalTree() { destroy(root); }

   private:
    static void destroy(Node *n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    Node *insertRec(Node *n, long long lo, long long hi) {
        if (!n) { ++size_; return new Node(lo, hi); }
        if (lo <= n->lo) n->left = insertRec(n->left, lo, hi);
        else n->right = insertRec(n->right, lo, hi);
        n->maxEnd = std::max(n->maxEnd, hi);
        return n;
    }

    Node *eraseRec(Node *n, long long lo, long long hi) {
        if (!n) return nullptr;
        if (lo < n->lo) {
            n->left = eraseRec(n->left, lo, hi);
        } else if (lo == n->lo && hi == n->hi) {
            removed_ = true;
            if (!n->left) { Node *r = n->right; delete n; return r; }
            if (!n->right) { Node *l = n->left; delete n; return l; }
            Node *s = n->right;                 // in-order successor replacement
            while (s->left) s = s->left;
            n->lo = s->lo; n->hi = s->hi;
            n->right = eraseRec(n->right, s->lo, s->hi);
        } else {
            n->right = eraseRec(n->right, lo, hi);
        }
        if (n)
            n->maxEnd = std::max(n->hi, std::max(
                n->left ? n->left->maxEnd : LLONG_MIN,
                n->right ? n->right->maxEnd : LLONG_MIN));
        return n;
    }

    void queryRec(Node *n, long long p,
                  std::vector<std::pair<long long, long long>> &out) const {
        if (!n || n->maxEnd < p) return;  // whole subtree ends before p
        queryRec(n->left, p, out);
        if (n->lo <= p && n->hi >= p) out.push_back({n->lo, n->hi});
        queryRec(n->right, p, out);
    }
};

int main() {
    // Empty tree.
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.queryPoint(0).empty());
        assert(t.queryPoint(100).empty());
        assert(!t.erase(1, 5));
        assert(t.empty());
    }

    IntervalTree t;
    t.insert(5, 9);
    t.insert(1, 3);
    t.insert(6, 6);
    t.insert(10, 20);
    t.insert(3, 4);
    assert(!t.empty());

    // Ordinary overlap.
    {
        auto r = t.queryPoint(6);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(5LL, 9LL) && r[1] == std::make_pair(6LL, 6LL));
    }
    // Touching endpoints count as overlap.
    assert(t.queryPoint(3).size() == 2);   // [1,3] and [3,4]
    assert(t.queryPoint(9).size() == 1);   // [5,9] only
    assert(t.queryPoint(10).size() == 1);  // [10,20]
    // Just outside every interval.
    assert(t.queryPoint(0).empty());
    assert(t.queryPoint(21).empty());

    // Erase existing / already-missing.
    assert(t.erase(5, 9));
    assert(!t.erase(5, 9));
    assert(t.queryPoint(6).size() == 1);   // [6,6] survives
    assert(t.queryPoint(9).empty());

    // Erase root with two children (successor path), then re-query.
    IntervalTree u;
    u.insert(10, 30); u.insert(5, 8); u.insert(20, 25); u.insert(15, 18); u.insert(25, 40);
    assert(u.erase(10, 30));
    assert(u.queryPoint(22).size() == 1);  // [20,25]
    {
        auto r = u.queryPoint(25);
        assert(r.size() == 2 && r[0] == std::make_pair(20LL, 25LL)
                             && r[1] == std::make_pair(25LL, 40LL));
    }
    assert(u.queryPoint(16).size() == 1);  // [15,18]
    assert(u.queryPoint(4).empty());

    // Duplicates: erase removes exactly one copy.
    IntervalTree d;
    d.insert(2, 2);
    d.insert(2, 2);
    assert(d.queryPoint(2).size() == 2);
    assert(d.erase(2, 2));
    assert(d.queryPoint(2).size() == 1);
    assert(!d.erase(7, 7));

    // Empty everything, then verify pruning and empty queries.
    IntervalTree e;
    for (auto iv : std::vector<std::pair<long long, long long>>{
             {3, 3}, {9, 9}, {1, 9}, {5, 5}})
        e.insert(iv.first, iv.second);
    assert(e.erase(3, 3));
    assert(e.erase(9, 9));
    assert(e.erase(1, 9));
    assert(e.erase(5, 5));
    assert(e.empty());
    assert(e.queryPoint(5).empty());

    return 0;
}
