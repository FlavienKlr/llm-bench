#include <cassert>
#include <climits>
#include <cstddef>
#include <algorithm>
#include <vector>

struct Interval {
    long long lo = 0, hi = 0;
};

inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}
inline bool operator==(const Interval& a, const Interval& b) {
    return !(a < b) && !(b < a);
}

// Augmented BST on (lo,hi); each node caches the max 'hi' of its subtree.
class IntervalTree {
    struct Node {
        Interval iv;
        long long maxHi;
        Node* left;
        Node* right;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static long long subMax(const Node* n) {
        if (!n) return LLONG_MIN;
        long long m = n->iv.hi;
        if (n->left && n->left->maxHi > m) m = n->left->maxHi;
        if (n->right && n->right->maxHi > m) m = n->right->maxHi;
        return m;
    }
    Node* insert(Node* n, const Interval& iv) {
        if (!n) { ++size_; return new Node(iv); }
        if (iv < n->iv) n->left = insert(n->left, iv);
        else n->right = insert(n->right, iv);
        n->maxHi = subMax(n);
        return n;
    }
    bool erase(Node*& np, const Interval& iv) {
        if (!np) return false;
        if (iv < np->iv) return erase(np->left, iv);
        if (np->iv < iv) return erase(np->right, iv);
        Node* d = np;
        if (!d->left) np = d->right;
        else if (!d->right) np = d->left;
        else {
            Node* s = d->right;
            while (s->left) s = s->left;
            d->iv = s->iv;                       // in-order successor takes d's slot
            d->right = erase(d->right, d->iv);
        }
        delete d;
        --size_;
        if (np) np->maxHi = subMax(np);
        return true;
    }
    void collect(const Node* n, long long p, std::vector<Interval>& out) const {
        if (!n || n->maxHi < p) return;                       // no hi >= p below
        if (n->left && n->left->maxHi >= p) collect(n->left, p, out);
        if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
        collect(n->right, p, out);
    }
    static void freeTree(Node* n) {
        if (!n) return;
        freeTree(n->left);
        freeTree(n->right);
        delete n;
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { freeTree(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }
    void insert(const Interval& iv) { root_ = insert(root_, iv); }
    bool erase(const Interval& iv) { return erase(root_, iv); }
    std::vector<Interval> query(long long p) const {          // all [lo,hi] with lo<=p<=hi
        std::vector<Interval> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }
};

static Interval IV(long long lo, long long hi) { return Interval{lo, hi}; }

int main() {
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty() && t.query(42).empty());
    assert(!t.erase(IV(1, 2)));

    for (auto iv : {IV(1,5), IV(3,7), IV(7,9), IV(8,10), IV(10,12), IV(2,2), IV(6,6)})
        t.insert(iv);
    assert(t.size() == 7 && !t.empty());

    auto r = t.query(4);                                       // interior overlaps
    assert(r.size() == 2 && r[0] == IV(1,5) && r[1] == IV(3,7));
    assert(t.query(1).size() == 1 && t.query(1)[0] == IV(1,5));
    assert(t.query(2).size() == 2 && t.query(2)[1] == IV(2,2));
    r = t.query(7);                                            // endpoint of [3,7]
    assert(r.size() == 2 && r[0] == IV(3,7) && r[1] == IV(7,9));
    r = t.query(8);                                            // 8 starts [8,10], is past [3,7]
    assert(r.size() == 2 && r[0] == IV(7,9) && r[1] == IV(8,10));
    r = t.query(10);                                           // touching endpoints count
    assert(r.size() == 2 && r[0] == IV(8,10) && r[1] == IV(10,12));
    assert(t.query(12).size() == 1 && t.query(12)[0] == IV(10,12));
    assert(t.query(0).empty() && t.query(13).empty());

    assert(t.erase(IV(3,7)) && t.size() == 6);
    assert(!t.erase(IV(3,7)));
    assert(t.query(4).size() == 1 && t.query(4)[0] == IV(1,5));
    assert(t.query(7).size() == 1 && t.query(7)[0] == IV(7,9));

    assert(t.erase(IV(10,12)));                                // removes subtree max
    assert(t.query(10).size() == 1 && t.query(10)[0] == IV(8,10));
    assert(t.query(12).empty() && t.query(100).empty());

    t.insert(IV(1,5));
    t.insert(IV(1,5));                                         // duplicates allowed
    assert(t.size() == 7);
    assert(t.query(3).size() == 3);
    assert(t.erase(IV(1,5)) && t.size() == 6);
    assert(t.query(3).size() == 2);

    for (auto iv : {IV(1,5), IV(7,9), IV(8,10), IV(2,2), IV(6,6)})
        assert(t.erase(iv));
    assert(t.size() == 1 && t.query(3).size() == 1);
    assert(t.erase(IV(1,5)));
    assert(t.empty() && t.query(3).empty() && !t.erase(IV(1,5)));

    for (int i = 0; i < 50; ++i) t.insert(IV(i, i + 3));
    assert(t.query(10).size() == 4 && t.query(200).empty());

    return 0;
}
