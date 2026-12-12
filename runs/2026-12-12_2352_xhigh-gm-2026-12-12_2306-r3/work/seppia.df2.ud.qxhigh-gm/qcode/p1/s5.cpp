#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

// A closed interval [lo, hi] of integers; touching endpoints overlap.
struct Interval {
    long long lo, hi;
    friend bool operator==(Interval a, Interval b) { return a.lo == b.lo && a.hi == b.hi; }
    friend bool operator<(Interval a, Interval b)  { return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi; }
};
static Interval I(long long lo, long long hi) { return Interval{lo, hi}; }

// Augmented BST keyed by interval; each node caches the maximum right
// endpoint (maxHi) among all intervals stored in its subtree.
struct Node {
    Interval iv;
    long long maxHi;
    Node *left, *right;
    explicit Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

// Interval tree: insert, erase, and query(all intervals overlapping a point).
class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { clear(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool insert(Interval iv) {                    // false if already present
        if (find(root, iv)) return false;
        root = insert(root, iv);
        ++size_;
        return true;
    }
    bool erase(Interval iv) {                     // false if absent
        if (!find(root, iv)) return false;
        root = eraseRec(root, iv);
        --size_;
        return true;
    }
    // All intervals with lo <= p <= hi, sorted ascending.
    std::vector<Interval> query(long long p) const {
        std::vector<Interval> out;
        search(root, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

private:
    Node* root = nullptr;
    int size_ = 0;

    static void pull(Node* x) {
        long long m = x->iv.hi;
        if (x->left)  m = std::max(m, x->left->maxHi);
        if (x->right) m = std::max(m, x->right->maxHi);
        x->maxHi = m;
    }
    static Node* insert(Node* x, const Interval& iv) {
        if (!x) return new Node(iv);
        if (iv < x->iv)      x->left  = insert(x->left, iv);
        else if (x->iv < iv) x->right = insert(x->right, iv);
        pull(x);
        return x;
    }
    static bool find(Node* x, const Interval& iv) {
        while (x) {
            if (x->iv == iv) return true;
            x = (iv < x->iv) ? x->left : x->right;
        }
        return false;
    }
    static Node* eraseMin(Node* x) {              // removes leftmost node
        if (!x->left) return x->right;
        x->left = eraseMin(x->left);
        pull(x);
        return x;
    }
    static Node* eraseRec(Node* x, const Interval& iv) {
        if (!x) return nullptr;
        if (iv < x->iv)      x->left  = eraseRec(x->left, iv);
        else if (x->iv < iv) x->right = eraseRec(x->right, iv);
        else {
            if (!x->left)  { Node* r = x->right; delete x; return r; }
            if (!x->right) { Node* l = x->left;  delete x; return l; }
            Node* s = x->right;                   // splice in in-order successor
            while (s->left) s = s->left;
            x->iv = s->iv;
            x->right = eraseMin(x->right);
        }
        pull(x);
        return x;
    }
    static void search(Node* x, long long p, std::vector<Interval>& out) {
        if (!x) return;
        if (x->left && x->left->maxHi >= p) search(x->left, p, out);
        if (x->iv.lo <= p && p <= x->iv.hi) out.push_back(x->iv);
        if (x->iv.lo <= p && x->right && x->right->maxHi >= p)
            search(x->right, p, out);
    }
    static void clear(Node* x) {
        if (!x) return;
        clear(x->left);
        clear(x->right);
        delete x;
    }
};

int main() {
    {   // ---- empty tree ----
        IntervalTree t;
        assert(t.empty() && t.size() == 0);
        assert(t.query(-100).empty() && t.query(0).empty());
        assert(!t.erase(I(1, 2)));                // erase from empty tree
        assert(t.empty());
    }
    {   // ---- overlaps, touching endpoints, erase ----
        IntervalTree t;
        assert(t.insert(I(1, 10)) && t.insert(I(2, 3)));
        assert(t.insert(I(4, 6)) && t.insert(I(8, 20)) && t.insert(I(3, 5)));
        assert(!t.insert(I(4, 6)));               // duplicate rejected
        assert(t.size() == 5);
        assert(t.query(0).empty());
        assert(t.query(1)  == std::vector<Interval>{I(1, 10)});  // left endpoint
        assert(t.query(2)  == std::vector<Interval>{I(1, 10), I(2, 3)});
        // [2,3] and [3,5] touch exactly at 3, so both must be reported:
        assert(t.query(3)  == std::vector<Interval>{I(1, 10), I(2, 3), I(3, 5)});
        assert(t.query(5)  == std::vector<Interval>{I(1, 10), I(3, 5), I(4, 6)});
        assert(t.query(7)  == std::vector<Interval>{I(1, 10)});
        assert(t.query(10) == std::vector<Interval>{I(1, 10)});  // right endpoint
        assert(t.query(11) == std::vector<Interval>{I(8, 20)});
        assert(t.query(20) == std::vector<Interval>{I(8, 20)});
        assert(t.query(21).empty());
        assert(t.erase(I(4, 6)));                 // node with two children
        assert(t.size() == 4);
        assert(t.query(5)  == std::vector<Interval>{I(1, 10), I(3, 5)});
        assert(t.erase(I(1, 10)));                // erase the root
        assert(t.size() == 3);
        assert(t.query(1).empty());
        assert(t.query(3)  == std::vector<Interval>{I(2, 3), I(3, 5)});
        assert(t.query(15) == std::vector<Interval>{I(8, 20)});
        assert(!t.erase(I(4, 6)) && !t.erase(I(0, 0)));  // absent intervals
        assert(t.size() == 3);
        assert(t.erase(I(2, 3)) && t.erase(I(3, 5)) && t.erase(I(8, 20)));
        assert(t.empty() && t.query(5).empty());  // drained back to empty
    }
    {   // ---- adjacent intervals: shared endpoint overlaps, gap does not ----
        IntervalTree t;
        t.insert(I(1, 3));
        t.insert(I(3, 5));
        t.insert(I(6, 9));                        // disjoint from [3,5]
        assert(t.query(3) == std::vector<Interval>{I(1, 3), I(3, 5)});
        assert(t.query(5) == std::vector<Interval>{I(3, 5)});
        assert(t.query(6) == std::vector<Interval>{I(6, 9)});
    }
    {   // ---- cross-check against brute force after mass insert / erase ----
        IntervalTree t;
        std::vector<Interval> all;
        for (int i = 0; i < 50; ++i) {            // 7 is invertible mod 50,
            long long lo = (i * 7) % 50;          // so all `lo` are distinct
            all.push_back(I(lo, lo + 3 + (i % 5)));
        }
        for (const Interval& iv : all) assert(t.insert(iv));
        assert(t.size() == 50);
        for (size_t i = 0; i < all.size(); i += 3) assert(t.erase(all[i]));
        std::vector<Interval> keep;
        for (size_t i = 0; i < all.size(); ++i)
            if (i % 3 != 0) keep.push_back(all[i]);
        for (long long p = -2; p <= 60; ++p) {
            std::vector<Interval> expect;
            for (const Interval& iv : keep)
                if (iv.lo <= p && p <= iv.hi) expect.push_back(iv);
            std::sort(expect.begin(), expect.end());
            assert(t.query(p) == expect);
        }
    }
    std::cout << "All tests passed.\n";
    return 0;
}
