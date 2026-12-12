#include <cassert>
#include <climits>
#include <cstddef>
#include <algorithm>
#include <vector>

struct Interval {
    int lo = 0, hi = 0;
    bool operator<(const Interval& o) const {
        return lo != o.lo ? lo < o.lo : hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

// BST keyed by (lo, hi); each node caches the largest hi in its subtree,
// which lets point queries prune whole subtrees.
class IntervalTree {
public:
    void insert(Interval iv) { root_ = insertRec(root_, iv); }

    bool erase(const Interval& iv) {
        std::size_t before = size_;
        root_ = eraseRec(root_, iv);
        return size_ != before;
    }

    // Every stored interval [l, h] with l <= x <= h (intervals are closed).
    std::vector<Interval> queryPoint(int x) const {
        std::vector<Interval> out;
        queryRec(root_, x, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }
    ~IntervalTree() { destroy(root_); }

    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

private:
    struct Node {
        Interval iv;
        int maxHi;
        Node *left, *right;
        explicit Node(const Interval& i)
            : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };

    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static int maxHiOf(const Node* n) { return n ? n->maxHi : INT_MIN; }
    static void refresh(Node* t) {
        t->maxHi = std::max({t->iv.hi, maxHiOf(t->left), maxHiOf(t->right)});
    }

    Node* insertRec(Node* t, const Interval& iv) {
        if (!t) { ++size_; return new Node(iv); }
        if (iv < t->iv)       t->left  = insertRec(t->left, iv);
        else if (t->iv < iv)  t->right = insertRec(t->right, iv);
        else return t;                          // duplicates are ignored
        refresh(t);
        return t;
    }

    Node* eraseRec(Node* t, const Interval& iv) {
        if (!t) return nullptr;
        if (iv < t->iv)       t->left  = eraseRec(t->left, iv);
        else if (t->iv < iv)  t->right = eraseRec(t->right, iv);
        else {
            if (!t->left)  { Node* r = t->right; delete t; --size_; return r; }
            if (!t->right) { Node* l = t->left;  delete t; --size_; return l; }
            Node* s = t->right;             // in-order successor moves up,
            while (s->left) s = s->left;    // then is deleted from the right
            t->iv = s->iv;
            t->right = eraseRec(t->right, s->iv);
        }
        refresh(t);
        return t;
    }

    void queryRec(const Node* t, int x, std::vector<Interval>& out) const {
        if (!t || t->maxHi < x) return;      // no hi in this subtree reaches x
        if (x < t->iv.lo) {                  // this lo and all right keys exceed x
            queryRec(t->left, x, out);
            return;
        }
        if (x <= t->iv.hi) out.push_back(t->iv);
        queryRec(t->left, x, out);
        queryRec(t->right, x, out);
    }

    static void destroy(Node* t) {
        if (!t) return;
        destroy(t->left);
        destroy(t->right);
        delete t;
    }
};

int main() {
    // Empty tree.
    {
        IntervalTree t;
        assert(t.empty() && t.size() == 0);
        assert(t.queryPoint(0).empty());
        assert(t.queryPoint(42).empty());
        assert(!t.erase({2, 3}));
    }

    // Overlaps and touching endpoints (intervals are closed).
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 9});
        t.insert({3, 4});
        t.insert({10, 20});
        assert(t.size() == 4 && !t.empty());

        auto r = t.queryPoint(3);             // strictly inside two intervals
        assert(r.size() == 2);
        assert(r[0] == Interval{1, 5} && r[1] == Interval{3, 4});

        r = t.queryPoint(5);                  // shared endpoint: both count
        assert(r.size() == 2);
        assert(r[0] == Interval{1, 5} && r[1] == Interval{5, 9});

        r = t.queryPoint(6);
        assert(r.size() == 1 && r[0] == Interval{5, 9});

        assert(t.queryPoint(0).empty());      // just left of everything
        assert(t.queryPoint(25).empty());     // just right of everything
    }

    // Erase: missing key, a leaf, and a node with two children.
    {
        IntervalTree t;
        t.insert({10, 20});
        t.insert({5, 15});
        t.insert({25, 30});
        t.insert({7, 8});
        t.insert({12, 26});
        t.insert({6, 6});

        assert(!t.erase({100, 200}));         // not stored
        assert(t.size() == 6);

        assert(t.erase({6, 6}));              // a leaf
        assert(t.size() == 5);
        assert(t.queryPoint(6).size() == 1);  // only [5,15] covers 6

        assert(t.erase({10, 20}));            // root with two children
        assert(t.size() == 4);
        assert(!t.erase({10, 20}));           // it is gone now

        // Remaining intervals: [5,15], [7,8], [12,26], [25,30].
        {
            auto r = t.queryPoint(7);
            assert(r.size() == 2);
            assert(r[0] == Interval{5, 15} && r[1] == Interval{7, 8});
        }
        {
            auto r = t.queryPoint(26);
            assert(r.size() == 2);
            assert(r[0] == Interval{12, 26} && r[1] == Interval{25, 30});
        }
        assert(t.queryPoint(31).empty());
    }

    // Emptying the tree restores the empty state.
    {
        IntervalTree t;
        t.insert({1, 2});
        t.insert({3, 4});
        t.insert({5, 6});
        assert(t.erase({1, 2}) && t.erase({3, 4}) && t.erase({5, 6}));
        assert(t.empty());
        assert(t.queryPoint(3).empty());
    }

    return 0;
}
