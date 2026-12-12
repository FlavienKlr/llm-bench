// Interval tree: augmented BST over closed intervals [lo, hi].
// Supports insert, erase and query(p) -> every interval with lo <= p <= hi
// (inclusive endpoints, so touching the point counts as an overlap).
#include <cassert>
#include <cstddef>
#include <iostream>
#include <vector>

struct Interval {
    long long lo;
    long long hi;
};

inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}
inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}
using VI = std::vector<Interval>;

class IntervalTree {
    struct Node {
        Interval iv;
        long long maxHi;            // largest hi in the subtree rooted here
        Node *left, *right;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };

    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static void pull(Node* n) {  // refresh the augmented maxHi of node n
        n->maxHi = n->iv.hi;
        if (n->left && n->left->maxHi > n->maxHi) n->maxHi = n->left->maxHi;
        if (n->right && n->right->maxHi > n->maxHi) n->maxHi = n->right->maxHi;
    }

    void insertRec(Node*& node, const Interval& iv) {
        if (!node) { node = new Node(iv); ++size_; return; }
        if (iv < node->iv) insertRec(node->left, iv);
        else if (node->iv < iv) insertRec(node->right, iv);
        else return;                       // exact duplicate: ignore
        pull(node);
    }

    bool eraseRec(Node*& node, const Interval& iv) {
        if (!node) return false;
        if (iv < node->iv) {
            if (eraseRec(node->left, iv)) { pull(node); return true; }
            return false;
        }
        if (node->iv < iv) {
            if (eraseRec(node->right, iv)) { pull(node); return true; }
            return false;
        }
        Node* victim = node;
        if (!node->left) node = node->right;
        else if (!node->right) node = node->left;
        else {
            Node* succ = node->right;      // in-order successor replaces victim
            while (succ->left) succ = succ->left;
            node->iv = succ->iv;
            eraseRec(node->right, succ->iv);
        }
        delete victim;
        if (node) pull(node);
        return true;
    }

    void collect(Node* node, long long p, VI& out) const {
        if (!node) return;
        if (node->left && node->left->maxHi >= p) collect(node->left, p, out);
        if (node->iv.lo <= p && p <= node->iv.hi) out.push_back(node->iv);
        // right-subtree keys are >= node's, so node->lo > p prunes that side
        if (node->right && node->iv.lo <= p && node->right->maxHi >= p)
            collect(node->right, p, out);
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool insert(const Interval& iv) {   // true if a new interval was added
        assert(iv.lo <= iv.hi);
        std::size_t before = size_;
        insertRec(root_, iv);
        return size_ != before;
    }
    bool erase(const Interval& iv) {    // true if iv was present
        if (!eraseRec(root_, iv)) return false;
        --size_;
        return true;
    }
    VI query(long long p) const {       // all intervals containing p, ascending
        VI out;
        collect(root_, p, out);
        return out;
    }
    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }
};

static Interval I(long long lo, long long hi) { return Interval{lo, hi}; }

int main() {
    // ---- empty tree ----
    IntervalTree t;
    assert(t.empty());
    assert(t.size() == 0u);
    assert(t.query(0).empty());
    assert(t.query(1000).empty());
    assert(!t.erase(I(1, 2)));

    // ---- build ----
    assert(t.insert(I(1, 5)));
    assert(t.insert(I(4, 8)));
    assert(t.insert(I(9, 12)));
    assert(t.insert(I(20, 30)));
    assert(t.insert(I(7, 7)));
    assert(!t.insert(I(4, 8)));         // duplicate ignored
    assert(t.size() == 5u);
    assert(!t.empty());

    // ---- overlaps & touching endpoints ----
    assert(t.query(0).empty());
    assert((t.query(1) == VI{I(1, 5)}));            // p == lo
    assert((t.query(4) == VI{I(1, 5), I(4, 8)}));
    assert((t.query(5) == VI{I(1, 5), I(4, 8)}));   // p == hi
    assert((t.query(7) == VI{I(4, 8), I(7, 7)}));
    assert((t.query(8) == VI{I(4, 8)}));            // p == hi
    assert((t.query(9) == VI{I(9, 12)}));
    assert((t.query(12) == VI{I(9, 12)}));          // p == hi
    assert(t.query(13).empty());                    // gap between intervals
    assert((t.query(25) == VI{I(20, 30)}));
    assert((t.query(30) == VI{I(20, 30)}));         // p == hi
    assert(t.query(31).empty());

    // ---- erase ----
    assert(t.erase(I(4, 8)));                       // node with one child
    assert(t.size() == 4u);
    assert(t.query(8).empty());
    assert((t.query(7) == VI{I(7, 7)}));
    assert(!t.erase(I(4, 8)));                      // already gone
    assert(t.erase(I(9, 12)));                      // node with two children
    assert(t.size() == 3u);
    assert(t.query(10).empty());
    assert(t.erase(I(1, 5)));                       // root with no left child
    assert(t.size() == 2u);
    assert(t.query(1).empty());
    assert((t.query(7) == VI{I(7, 7)}));
    assert((t.query(25) == VI{I(20, 30)}));

    // ---- bulk sanity: intervals [i, i+9] for i = 0..99 ----
    IntervalTree big;
    for (long long i = 0; i < 100; ++i) assert(big.insert(I(i, i + 9)));
    assert(big.size() == 100u);
    assert(big.query(50).size() == 10u);            // i in [41, 50]
    assert(big.query(-1).empty());
    assert(big.query(108).size() == 1u);            // only [99, 108]
    for (long long i = 0; i < 100; ++i) assert(big.erase(I(i, i + 9)));
    assert(big.empty());
    assert(big.query(50).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
