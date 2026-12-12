#include <cassert>
#include <algorithm>
#include <vector>

struct Interval {
    int low, high;
    bool operator==(const Interval& o) const { return low == o.low && high == o.high; }
};

// Interval tree: BST keyed by (low, high), augmented with max high in subtree.
struct Node {
    Interval it;
    int maxHigh;
    Node* left;
    Node* right;
    explicit Node(const Interval& i)
        : it(i), maxHigh(i.high), left(nullptr), right(nullptr) {}
};

class IntervalTree {
public:
    void insert(Interval iv) { root_ = insert(root_, iv); }

    bool erase(const Interval& iv) {
        bool removed = false;
        root_ = erase(root_, iv, removed);
        return removed;
    }

    // All intervals [l,h] with l <= p && h >= p, in unspecified order.
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }

    ~IntervalTree() { destroy(root_); }

private:
    Node* root_ = nullptr;

    static int maxHighOf(Node* n) {
        return n ? std::max({n->maxHigh,
                             n->left ? n->left->maxHigh : INT_MIN_SAFE(),
                             n->right ? n->right->maxHigh : INT_MIN_SAFE()})
                 : INT_MIN_SAFE();
    }
    static constexpr int INT_MIN_SAFE() { return -1000000000; }

    static bool less(const Interval& a, const Interval& b) {
        return std::tie(a.low, a.high) < std::tie(b.low, b.high);
    }

    static Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (less(iv, n->it)) n->left = insert(n->left, iv);
        else n->right = insert(n->right, iv);
        n->maxHigh = std::max({n->it.high,
                               n->left ? n->left->maxHigh : INT_MIN_SAFE(),
                               n->right ? n->right->maxHigh : INT_MIN_SAFE()});
        return n;
    }

    static Node* erase(Node* n, const Interval& iv, bool& removed) {
        if (!n) return nullptr;
        if (less(iv, n->it)) {
            n->left = erase(n->left, iv, removed);
        } else if (less(n->it, iv)) {
            n->right = erase(n->right, iv, removed);
        } else {
            removed = true;
            Node* victim = n;
            if (!n->left) {
                n = n->right;
            } else {
                // In-order predecessor: max of left subtree.
                Node* par = n;
                Node* pred = n->left;
                while (pred->right) { par = pred; pred = pred->right; }
                n->it = pred->it;
                if (par == n) {
                    n->left = erase(n->left, pred->it, removed); // removed already true
                } else {
                    par->right = erase(par->right, pred->it, removed);
                }
            }
            delete victim;
            if (!n) return nullptr;
        }
        n->maxHigh = maxHighOf(n);
        return n;
    }

    static void collect(Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHigh < p) return;
        collect(n->left, p, out);
        if (n->it.low <= p && n->it.high >= p) out.push_back(n->it);
        if (n->right && n->right->it.low <= p) collect(n->right, p, out);
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
};

int main() {
    // Empty tree.
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(!t.erase(Interval{0, 0}));
        assert(t.empty());
    }

    IntervalTree t;
    t.insert(Interval{1, 5});
    t.insert(Interval{2, 3});
    t.insert(Interval{6, 9});
    t.insert(Interval{6, 7});
    t.insert(Interval{10, 12});
    assert(!t.empty());

    // Overlaps: touching endpoints count as overlap (inclusive).
    {
        auto r = t.query(2); // [2,3] and [1,5]
        assert(r.size() == 2);
        auto r2 = t.query(5); // [1,5] high==p, [2,3]
        assert(r2.size() == 2);
        auto r3 = t.query(6); // [6,9], [6,7]
        assert(r3.size() == 2);
        auto r4 = t.query(10); // [10,12] low==p
        assert(r4.size() == 1 && r4[0] == Interval{10, 12});
        auto r5 = t.query(0); // nothing
        assert(r5.empty());
        auto r6 = t.query(13); // past end
        assert(r6.empty());
        auto r7 = t.query(4); // only [1,5]
        assert(r7.size() == 1 && r7[0] == Interval{1, 5});
    }

    // Erase mid interval.
    {
        assert(t.erase(Interval{2, 3}));
        assert(!t.erase(Interval{2, 3})); // already gone
        auto r = t.query(2); // [1,5] only
        assert(r.size() == 1 && r[0] == Interval{1, 5});
        auto r2 = t.query(3);
        assert(r2.size() == 1);
    }

    // Erase node with two children and one that is a leaf.
    {
        assert(t.erase(Interval{1, 5}));
        auto r = t.query(5);
        assert(r.empty());
        auto r2 = t.query(6);
        assert(r2.size() == 2); // [6,9],[6,7] survive
    }

    // Erase everything.
    {
        assert(t.erase(Interval{6, 9}));
        assert(t.erase(Interval{6, 7}));
        assert(t.erase(Interval{10, 12}));
        assert(t.empty());
        assert(t.query(7).empty());
    }

    return 0;
}
