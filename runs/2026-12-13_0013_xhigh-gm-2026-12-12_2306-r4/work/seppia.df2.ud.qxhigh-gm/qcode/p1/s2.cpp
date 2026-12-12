// Interval tree for closed integer intervals [lo, hi].
//
// Layout: a binary search tree keyed on the low endpoint (ties broken by the
// high endpoint), augmented at every node with the largest high endpoint
// stored anywhere in that node's subtree.  The augmentation lets a point query
// discard whole subtrees that cannot possibly reach the query point.
//
//   insert(iv)    O(depth)     store iv
//   erase(iv)     O(depth)     drop one copy; returns false when absent
//   query(p)      O(depth + k) every stored interval with lo <= p <= hi
//
// Endpoints are inclusive, so [3,7] overlaps the points 3 and 7.  This is a
// plain BST on purpose (small and readable); wrap it in a self-balancing
// scheme if a worst-case depth bound is required.

#include <algorithm>
#include <cassert>
#include <climits>
#include <iostream>
#include <vector>

struct Interval {
    int lo = 0;
    int hi = 0;
    bool valid() const { return lo <= hi; }
    bool covers(int p) const { return lo <= p && p <= hi; }
    bool operator<(const Interval& o) const { return lo != o.lo ? lo < o.lo : hi < o.hi; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) {
        assert(iv.valid() && "interval must satisfy lo <= hi");
        root_ = insertNode(root_, iv);
        ++count_;
    }

    bool erase(const Interval& iv) {
        found_ = false;
        root_ = eraseNode(root_, iv);
        return found_;
    }

    // Every stored interval containing p, ascending, duplicates included.
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    int size() const { return count_; }
    bool empty() const { return root_ == nullptr; }

private:
    struct Node {
        Interval iv;
        int maxHi;
        Node *left, *right;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };

    Node* insertNode(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->left = insertNode(n->left, iv);
        else            n->right = insertNode(n->right, iv);
        pull(n);
        return n;
    }

    Node* eraseNode(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (iv < n->iv) {
            n->left = eraseNode(n->left, iv);
        } else if (n->iv < iv) {
            n->right = eraseNode(n->right, iv);
        } else if (!n->left || !n->right) {  // 0 or 1 child: splice it out
            found_ = true;
            Node* survivor = n->left ? n->left : n->right;
            delete n;
            --count_;
            return survivor;
        } else {                             // 2 children: copy in the in-order
            Node* s = n->right;              // successor, then delete that node
            while (s->left) s = s->left;
            n->iv = s->iv;
            n->right = eraseMin(n->right);
        }
        pull(n);
        return n;
    }

    Node* eraseMin(Node* n) {
        if (!n->left) {
            Node* r = n->right;
            delete n;
            --count_;
            return r;
        }
        n->left = eraseMin(n->left);
        return n;
    }

    void collect(const Node* n, int p, std::vector<Interval>& out) const {
        if (!n || n->maxHi < p) return;                // subtree ends before p
        collect(n->left, p, out);
        if (n->iv.covers(p)) out.push_back(n->iv);
        if (n->iv.lo <= p) collect(n->right, p, out); // right keys exceed lo
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    static int maxHiOf(const Node* n) { return n ? n->maxHi : INT_MIN; }
    static void pull(Node* n) {
        n->maxHi = std::max({n->iv.hi, maxHiOf(n->left), maxHiOf(n->right)});
    }

    Node* root_ = nullptr;
    int count_ = 0;
    bool found_ = false;
};

int main() {
    IntervalTree t;

    // ---- empty tree ------------------------------------------------------
    assert(t.empty() && t.size() == 0);
    assert(t.query(-5).empty() && t.query(0).empty() && t.query(5).empty());
    assert(!t.erase({5, 9}));                       // nothing to remove

    // ---- overlapping intervals --------------------------------------------
    const Interval initial[] = {{-3, 0}, {1, 10}, {2, 5}, {6, 8}, {10, 10}, {4, 4}};
    for (Interval iv : initial) t.insert(iv);
    assert(!t.empty() && t.size() == 6);

    auto at = [&t](int p) { return t.query(p); };
    assert(at(-4).empty());                                     // left of all
    assert(at(-3).size() == 1 && at(-3)[0] == Interval{-3, 0});  // == lo
    assert(at(0).size() == 1 && at(0)[0] == Interval{-3, 0});    // == hi
    assert(at(1).size() == 1 && at(1)[0] == Interval{1, 10});    // == lo
    assert(at(3).size() == 3 && at(3)[2] == Interval{4, 4});
    assert(at(5).size() == 2 && at(5)[1] == Interval{2, 5});     // == hi
    assert(at(7).size() == 2 && at(7)[1] == Interval{6, 8});
    assert(at(9).size() == 1 && at(9)[0] == Interval{1, 10});
    assert(at(10).size() == 2 && at(10)[1] == Interval{10, 10});
    assert(at(11).empty());                                     // right of all
    assert(t.query(INT_MIN).empty() && t.query(INT_MAX).size() == 1);

    // ---- duplicates are kept and removed one at a time --------------------
    t.insert({2, 5});
    assert(t.size() == 7 && at(4).size() == 4);
    assert(t.erase({2, 5}) && t.size() == 6 && at(4).size() == 3);
    assert(t.erase({2, 5}));                       // the second copy remains
    assert(t.size() == 5 && at(4).size() == 2 && !t.erase({2, 5}));
    assert(!t.erase({100, 200}));                  // never inserted

    // ---- erasing down to nothing ------------------------------------------
    assert(t.erase({6, 8}) && at(7).size() == 1);
    assert(t.erase({10, 10}) && t.erase({1, 10}));
    assert(t.erase({-3, 0}) && t.erase({4, 4}));
    assert(t.empty() && t.size() == 0 && t.query(4).empty());

    // ---- randomized cross-check against a naive list ----------------------
    IntervalTree big;
    std::vector<Interval> ref;
    unsigned seed = 20240517u;
    for (int i = 0; i < 400; ++i) {
        seed = seed * 1664525u + 1013904223u;
        int lo = static_cast<int>((seed >> 16) % 60u);
        seed = seed * 1664525u + 1013904223u;
        ref.push_back({lo, lo + static_cast<int>((seed >> 16) % 25u)});
        big.insert(ref.back());
    }
    for (int p = -5; p <= 90; ++p) {
        std::vector<Interval> want;
        for (const Interval& iv : ref)
            if (iv.covers(p)) want.push_back(iv);
        std::sort(want.begin(), want.end());
        assert(big.query(p) == want);
    }
    for (const Interval& iv : ref) assert(big.erase(iv));  // every copy removed
    assert(big.empty() && big.size() == 0 && big.query(10).empty());

    std::cout << "all interval-tree tests passed\n";
    return 0;
}
