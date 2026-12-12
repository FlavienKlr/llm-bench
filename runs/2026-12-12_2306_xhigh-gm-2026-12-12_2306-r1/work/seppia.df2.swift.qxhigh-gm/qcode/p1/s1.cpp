#include <cassert>
#include <climits>
#include <algorithm>
#include <vector>

// Augmented interval tree: BST keyed by interval start, each node stores the
// max end of its subtree, enabling pruning during point queries.
// Intervals are closed: [lo, hi]. Intervals "touch" when they share a single
// point: e.g. [3,7] and [7,9] both overlap the point 7.
class IntervalTree {
public:
    using Interval = std::pair<int, int>;
    ~IntervalTree() { destroy(root_); }

    void insert(int lo, int hi) {          // duplicates allowed
        assert(lo <= hi);
        ++size_;
        root_ = insertNode(root_, lo, hi);
    }

    void erase(int lo, int hi) {           // removes one match, no-op if absent
        root_ = eraseNode(root_, lo, hi);
    }

    std::vector<Interval> query(int p) const {   // all intervals containing p
        std::vector<Interval> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root_ == nullptr; }
    size_t size() const { return size_; }

private:
    struct Node {
        int lo, hi, maxHi;
        Node *left, *right;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };
    Node *root_ = nullptr;
    size_t size_ = 0;

    static int childMax(const Node* n) { return n ? n->maxHi : INT_MIN; }
    static void destroy(Node* n) {
        if (n) { destroy(n->left); destroy(n->right); delete n; }
    }

    Node* insertNode(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (lo < n->lo) n->left = insertNode(n->left, lo, hi);
        else n->right = insertNode(n->right, lo, hi);
        n->maxHi = std::max(n->maxHi, hi);
        return n;
    }

    Node* eraseNode(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        if (n->lo == lo && n->hi == hi) {
            --size_;
            if (!n->right) { Node* l = n->left; delete n; return l; }
            Node* s = n->right;                    // in-order successor replaces n
            while (s->left) s = s->left;
            n->lo = s->lo; n->hi = s->hi;
            n->right = eraseNode(n->right, s->lo, s->hi);
        } else if (lo < n->lo) n->left = eraseNode(n->left, lo, hi);
        else n->right = eraseNode(n->right, lo, hi);
        n->maxHi = std::max(n->hi, std::max(childMax(n->left), childMax(n->right)));
        return n;
    }

    void collect(const Node* n, int p, std::vector<Interval>& out) const {
        if (!n || n->maxHi < p) return;            // whole subtree ends before p
        collect(n->left, p, out);
        if (n->lo <= p && n->hi >= p) out.emplace_back(n->lo, n->hi);
        if (n->lo <= p) collect(n->right, p, out); // right subtree starts >= n->lo
    }
};

int main() {
    using I = IntervalTree::Interval;
    IntervalTree t;

    // Empty tree.
    assert(t.empty());
    assert(t.query(42).empty());
    t.erase(1, 1);                                  // must be a harmless no-op
    assert(t.empty());

    std::vector<I> all = { {5,10},{3,7},{8,12},{15,20},{1,1},{5,10} };
    for (auto& iv : all) t.insert(iv.first, iv.second);
    assert(t.size() == 6 && !t.empty());

    // Overlaps and touching endpoints (closed intervals).
    assert(t.query(4) == std::vector<I>{ {3,7} });
    assert(t.query(7).size() == 3);                 // touches [3,7], two [5,10]
    assert(t.query(8).size() == 3);                 // two [5,10] + [8,12]
    assert(t.query(12) == std::vector<I>{ {8,12} });
    assert(t.query(0).empty() && t.query(2).empty());
    assert(t.query(20) == std::vector<I>{ {15,20} });
    assert(t.query(21).empty());

    // Erase: duplicate, leaves and interior nodes.
    t.erase(5, 10);
    assert(t.size() == 5 && t.query(6).size() == 2); // [3,7] + one [5,10]
    t.erase(1, 1);
    t.erase(15, 20);
    assert(t.query(1).empty() && t.query(13).empty());
    assert(t.query(6).size() == 2);
    t.erase(5, 10); t.erase(3, 7); t.erase(8, 12);
    assert(t.empty() && t.query(6).empty());

    // Randomized cross-check against a brute-force reference list.
    IntervalTree t2;
    std::vector<I> ref;
    unsigned seed = 1;
    auto rnd = [&seed] { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
    for (int step = 0; step < 400; ++step) {
        int lo = rnd() % 50, hi = lo + rnd() % 50;
        if (ref.empty() || (rnd() & 1)) { t2.insert(lo, hi); ref.push_back({lo, hi}); }
        else {
            size_t k = rnd() % ref.size();
            t2.erase(ref[k].first, ref[k].second);
            ref.erase(ref.begin() + k);
        }
        int p = rnd() % 100;
        std::vector<I> want;
        for (auto& iv : ref) if (iv.first <= p && p <= iv.second) want.push_back(iv);
        std::sort(want.begin(), want.end());
        assert(t2.query(p) == want);
    }
    return 0;
}
