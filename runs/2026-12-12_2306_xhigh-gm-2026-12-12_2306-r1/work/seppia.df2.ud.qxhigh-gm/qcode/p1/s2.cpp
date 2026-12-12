#include <algorithm>
#include <cassert>
#include <climits>
#include <iostream>
#include <vector>

struct Interval {
    int lo;
    int hi;
};

inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}
inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}

// Interval tree: BST keyed on intervals ordered by (lo, hi), augmented with
// maxHi = maximum right endpoint in each subtree, used for query pruning.
namespace detail {

struct Node {
    Interval iv;
    int maxHi;
    Node* left;
    Node* right;
    explicit Node(Interval i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

inline int hiOf(const Node* n) { return n ? n->maxHi : INT_MIN; }

inline void pullMax(Node* n) {
    n->maxHi = std::max({n->iv.hi, hiOf(n->left), hiOf(n->right)});
}

Node* insertRec(Node* n, Interval iv) {
    if (!n) return new Node(iv);
    if (iv < n->iv) n->left  = insertRec(n->left, iv);
    else            n->right = insertRec(n->right, iv);
    pullMax(n);
    return n;
}

Node* eraseRec(Node* n, const Interval& iv, bool& removed) {
    if (!n) return nullptr;
    if (iv == n->iv) {
        removed = true;
        if (!n->left)  { Node* r = n->right; delete n; return r; }
        if (!n->right) { Node* l = n->left;  delete n; return l; }
        Node* s = n->right;                    // in-order successor
        while (s->left) s = s->left;
        n->iv = s->iv;
        n->right = eraseRec(n->right, s->iv, removed);
    } else if (iv < n->iv) {
        n->left  = eraseRec(n->left, iv, removed);
    } else {
        n->right = eraseRec(n->right, iv, removed);
    }
    pullMax(n);
    return n;
}

// Collect every interval with lo <= q <= hi (closed intervals).
void collect(const Node* n, int q, std::vector<Interval>& out) {
    if (!n || n->maxHi < q) return;                  // subtree ends before q
    collect(n->left, q, out);
    if (n->iv.lo <= q && n->iv.hi >= q) out.push_back(n->iv);
    if (n->iv.lo <= q) collect(n->right, q, out);   // right keys are >= n->iv.lo
}

void destroy(Node* n) {
    if (!n) return;
    destroy(n->left);
    destroy(n->right);
    delete n;
}

}  // namespace detail

class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { detail::destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) {
        root_ = detail::insertRec(root_, iv);
        ++size_;
    }

    bool erase(const Interval& iv) {  // removes one occurrence; true if found
        bool removed = false;
        root_ = detail::eraseRec(root_, iv, removed);
        if (removed) --size_;
        return removed;
    }

    std::vector<Interval> query(int q) const {  // all intervals covering point q
        std::vector<Interval> out;
        detail::collect(root_, q, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }
    int  size()  const { return size_; }

private:
    detail::Node* root_ = nullptr;
    int size_ = 0;
};

static bool has(const std::vector<Interval>& v, int lo, int hi) {
    return std::any_of(v.begin(), v.end(), [lo, hi](const Interval& iv) {
        return iv.lo == lo && iv.hi == hi;
    });
}

int main() {
    // ---- empty tree ----
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty());
    assert(t.query(-5).empty());
    assert(!t.erase(Interval{1, 2}));

    // ---- insert and point queries ----
    for (Interval iv : {Interval{1, 4}, Interval{2, 6}, Interval{5, 5},
                        Interval{6, 7}, Interval{7, 8}, Interval{8, 10},
                        Interval{15, 20}}) {
        t.insert(iv);
    }
    assert(t.size() == 7);
    assert(t.query(0).empty());                 // left of everything
    assert(t.query(12).empty());                // inside a gap
    auto r = t.query(3);
    assert(r.size() == 2 && has(r, 1, 4) && has(r, 2, 6));
    r = t.query(5);
    assert(r.size() == 2 && has(r, 2, 6) && has(r, 5, 5));
    assert(t.query(10).size() == 1 && has(t.query(10), 8, 10));
    assert(has(t.query(15), 15, 20) && has(t.query(20), 15, 20));

    // ---- touching endpoints (closed intervals share boundary points) ----
    // [2,6] and [6,7] touch at 6; [7,8] and [8,10] touch at 8.
    r = t.query(6);
    assert(r.size() == 2 && has(r, 2, 6) && has(r, 6, 7));
    r = t.query(8);
    assert(r.size() == 2 && has(r, 7, 8) && has(r, 8, 10));

    // ---- duplicates ----
    t.insert(Interval{1, 4});
    assert(t.size() == 8);
    assert(t.query(3).size() == 3);             // both copies + [2,6]

    // ---- erase ----
    assert(t.erase(Interval{2, 6}));
    assert(!t.erase(Interval{2, 6}));           // only one copy existed
    assert(t.size() == 7);
    r = t.query(6);
    assert(r.size() == 1 && has(r, 6, 7));      // [2,6] is gone
    r = t.query(5);
    assert(r.size() == 1 && has(r, 5, 5));
    assert(t.query(3).size() == 2);             // two [1,4] copies remain
    assert(t.erase(Interval{1, 4}));
    assert(t.query(3).size() == 1);
    assert(t.erase(Interval{1, 4}));
    assert(t.query(3).empty());
    assert(!t.erase(Interval{99, 99}));         // never inserted
    assert(t.size() == 5);

    // ---- erase everything, then reuse the tree ----
    for (Interval iv : {Interval{5, 5}, Interval{6, 7}, Interval{7, 8},
                        Interval{8, 10}, Interval{15, 20}}) {
        assert(t.erase(iv));
    }
    assert(t.empty() && t.size() == 0);
    assert(t.query(7).empty());
    t.insert(Interval{3, 9});
    assert(!t.empty() && t.query(9).size() == 1 && has(t.query(9), 3, 9));
    assert(t.query(10).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
