// Interval tree: multiset of closed intervals [lo, hi].
// query(p) returns every stored interval with lo <= p <= hi.
#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    bool operator<(const Interval& o) const { return lo != o.lo ? lo < o.lo : hi < o.hi; }
};

namespace it {

struct Node {
    Interval iv;
    int maxHi;                 // max hi over the subtree
    Node *left, *right;
    explicit Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

inline int hi(const Node* n) { return n ? n->maxHi : INT_MIN; }
inline int fix(const Node* v) { return std::max({v->iv.hi, hi(v->left), hi(v->right)}); }

Node* insert(Node* v, const Interval& iv) {
    if (!v) return new Node(iv);
    if (iv < v->iv) v->left = insert(v->left, iv);
    else v->right = insert(v->right, iv);  // duplicates go right
    v->maxHi = fix(v);
    return v;
}

Node* eraseMin(Node* v) {  // v != null; removes the smallest node
    if (!v->left) { Node* r = v->right; delete v; return r; }
    v->left = eraseMin(v->left);
    v->maxHi = fix(v);
    return v;
}

Node* erase(Node* v, const Interval& iv, bool& found) {
    if (!v) { found = false; return nullptr; }
    if (iv < v->iv) v->left = erase(v->left, iv, found);
    else if (v->iv < iv) v->right = erase(v->right, iv, found);
    else {
        found = true;
        if (!v->left) { Node* r = v->right; delete v; v = r; }
        else if (!v->right) { Node* l = v->left; delete v; v = l; }
        else {
            Node* m = v->right;
            while (m->left) m = m->left;
            v->iv = m->iv;
            v->right = eraseMin(v->right);
        }
    }
    if (v) v->maxHi = fix(v);
    return v;
}

void collect(const Node* v, int p, std::vector<Interval>& out) {
    if (!v || v->maxHi < p) return;
    collect(v->left, p, out);
    if (v->iv.lo <= p && v->iv.hi >= p) out.push_back(v->iv);
    if (v->right && v->right->iv.lo <= p) collect(v->right, p, out);
}

void clear(Node* v) {
    if (!v) return;
    clear(v->left);
    clear(v->right);
    delete v;
}

}  // namespace it

class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { it::clear(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = it::insert(root_, iv); ++size_; }

    bool erase(const Interval& iv) {
        bool found = false;
        root_ = it::erase(root_, iv, found);
        if (found) --size_;
        return found;
    }

    // All intervals overlapping point p, sorted by (lo, hi).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        it::collect(root_, p, out);
        return out;
    }

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }

private:
    it::Node* root_ = nullptr;
    std::size_t size_ = 0;
};

namespace {
bool has(const std::vector<Interval>& v, const Interval& x) {
    return std::find(v.begin(), v.end(), x) != v.end();
}
}  // namespace

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase({7, 7}));                       // erase from empty tree

    t.insert({1, 5}); t.insert({2, 3}); t.insert({6, 9});
    t.insert({10, 12}); t.insert({0, 0});
    assert(t.size() == 5);

    auto q = t.query(3);                            // interior point
    assert(q.size() == 2 && has(q, {1, 5}) && has(q, {2, 3}));
    q = t.query(5);                                 // right endpoint
    assert(q.size() == 1 && has(q, {1, 5}));
    q = t.query(6);                                 // left endpoint
    assert(q.size() == 1 && has(q, {6, 9}));
    assert(has(t.query(12), {10, 12}) && has(t.query(0), {0, 0}));
    q = t.query(4);                                 // just past an endpoint
    assert(q.size() == 1 && has(q, {1, 5}));
    assert(t.query(100).empty() && t.query(-1).empty());

    assert(!t.erase({4, 4}));                       // not present
    assert(t.erase({6, 9}) && t.size() == 4);
    assert(t.query(6).empty() && t.query(3).size() == 2);

    t.insert({2, 8});
    t.insert({5, 8});                               // shares endpoint 5 with {1,5}
    q = t.query(5);
    assert(q.size() == 3);
    assert(q[0] == Interval{1, 5} && q[1] == Interval{2, 8} && q[2] == Interval{5, 8});

    t.insert({4, 4});                               // duplicates stored separately
    t.insert({4, 4});
    assert(t.size() == 8 && t.query(4).size() == 4);
    assert(t.erase({4, 4}) && t.query(4).size() == 3);
    assert(t.erase({4, 4}) && t.query(4).size() == 2);

    for (Interval iv : {Interval{0, 0}, {1, 5}, {2, 3}, {2, 8}, {5, 8}, {10, 12}})
        assert(t.erase(iv));
    assert(t.empty() && t.size() == 0);
    assert(t.query(4).empty());
    return 0;
}
