// Interval tree: a BST keyed on the low endpoint of each interval, augmented
// with the maximum high endpoint stored in every subtree.
// Intervals are closed [lo, hi]; a point p is covered iff lo <= p <= hi.
#include <algorithm>
#include <cassert>
#include <climits>
#include <iostream>
#include <vector>

struct Interval {
    int lo = 0, hi = 0;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    bool operator<(const Interval& o) const { return lo != o.lo ? lo < o.lo : hi < o.hi; }
};

class IntervalTree {
  public:
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) { root_ = insert_(root_, iv); }

    bool erase(Interval iv) {
        bool removed = false;
        root_ = erase_(root_, iv, removed);
        return removed;
    }

    std::vector<Interval> query(int point) const {   // every interval covering point
        std::vector<Interval> out;
        collect_(root_, point, out);
        return out;
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
    void clear() { destroy(root_); root_ = nullptr; size_ = 0; }

  private:
    struct Node {
        Interval iv;
        int maxHi;                                   // largest hi in this subtree
        Node *left = nullptr, *right = nullptr;
        explicit Node(Interval i) : iv(i), maxHi(i.hi) {}
    };

    Node *root_ = nullptr;
    int size_ = 0;

    static int hiOf(const Node* n) { return n ? n->maxHi : INT_MIN; }
    static void destroy(Node* n) { if (n) { destroy(n->left); destroy(n->right); delete n; } }
    static void refresh(Node* n) {
        if (n) n->maxHi = std::max(n->iv.hi, std::max(hiOf(n->left), hiOf(n->right)));
    }

    Node* insert_(Node* n, const Interval& iv) {
        if (!n) { ++size_; return new Node(iv); }
        if (iv < n->iv) n->left = insert_(n->left, iv);
        else n->right = insert_(n->right, iv);       // equal keys (duplicates) go right
        refresh(n);
        return n;
    }

    // Removes the largest node of the non-empty subtree n, returns its new root.
    Node* eraseMax_(Node* n, bool& removed) {
        if (!n->right) { Node* l = n->left; delete n; --size_; removed = true; return l; }
        n->right = eraseMax_(n->right, removed);
        refresh(n);
        return n;
    }

    Node* erase_(Node* n, const Interval& iv, bool& removed) {
        if (!n) return nullptr;
        if (iv < n->iv) n->left = erase_(n->left, iv, removed);
        else if (n->iv < iv) n->right = erase_(n->right, iv, removed);
        else {                                       // n holds a copy of iv
            removed = true;
            Node *l = n->left, *r = n->right;
            if (l && r) {                            // splice out in-order predecessor
                Node* p = l;
                while (p->right) p = p->right;
                n->iv = p->iv;
                n->left = eraseMax_(l, removed);
            } else {
                delete n; --size_;
                return l ? l : r;                    // that child's maxHi is already valid
            }
        }
        refresh(n);                                  // fix maxima on the way back up
        return n;
    }

    void collect_(const Node* n, int p, std::vector<Interval>& out) const {
        if (!n || n->maxHi < p) return;              // nothing in here can reach p
        collect_(n->left, p, out);
        if (p >= n->iv.lo && p <= n->iv.hi) out.push_back(n->iv);
        collect_(n->right, p, out);
    }
};

static void check(std::vector<Interval> got, std::vector<Interval> want) {
    std::sort(got.begin(), got.end());
    std::sort(want.begin(), want.end());
    assert(got == want);
}

int main() {
    IntervalTree t;
    assert(t.empty() && t.size() == 0);              // empty tree
    check(t.query(0), {});
    check(t.query(-9), {});
    assert(!t.erase(Interval{3, 7}));
    assert(t.empty());

    t.insert(Interval{1, 5});                        // overlapping intervals
    t.insert(Interval{2, 6});
    t.insert(Interval{5, 10});
    t.insert(Interval{7, 9});
    t.insert(Interval{12, 15});
    assert(t.size() == 5 && !t.empty());
    check(t.query(0), {});
    check(t.query(1), {{1, 5}});
    check(t.query(3), {{1, 5}, {2, 6}});
    check(t.query(5), {{1, 5}, {2, 6}, {5, 10}});    // touching endpoints at 5
    check(t.query(6), {{2, 6}, {5, 10}});
    check(t.query(9), {{5, 10}, {7, 9}});
    check(t.query(11), {});                          // gap between 10 and 12
    check(t.query(15), {{12, 15}});
    check(t.query(16), {});

    assert(t.erase(Interval{2, 6}));                 // erase an interior node
    assert(t.size() == 4);
    check(t.query(3), {{1, 5}});
    check(t.query(5), {{1, 5}, {5, 10}});
    assert(!t.erase(Interval{2, 6}));                // no longer present
    assert(t.size() == 4);

    assert(t.erase(Interval{1, 5}));                 // erase the root, then everything
    assert(t.erase(Interval{5, 10}));
    assert(t.erase(Interval{7, 9}));
    assert(t.erase(Interval{12, 15}));
    assert(t.empty() && t.size() == 0);
    check(t.query(8), {});
    t.insert(Interval{5, 5});                        // tree is still usable
    check(t.query(5), {{5, 5}});
    check(t.query(4), {});
    t.clear();
    assert(t.empty());

    IntervalTree u;                                  // erasing a node with two children
    const Interval seeds[] = {{10, 20}, {5, 8}, {3, 4}, {7, 9}, {15, 16}, {12, 13}, {25, 30}};
    for (Interval iv : seeds) u.insert(iv);
    assert(u.size() == 7);
    check(u.query(11), {{10, 20}});
    check(u.query(8), {{5, 8}, {7, 9}});
    check(u.query(26), {{25, 30}});
    assert(u.erase(Interval{10, 20}));
    assert(u.size() == 6);
    check(u.query(10), {});                          // the erased interval is gone
    check(u.query(3), {{3, 4}});
    check(u.query(8), {{5, 8}, {7, 9}});
    check(u.query(13), {{12, 13}});
    check(u.query(30), {{25, 30}});

    IntervalTree d;                                  // duplicates and point intervals
    d.insert(Interval{4, 4});
    d.insert(Interval{4, 4});
    d.insert(Interval{0, 9});
    check(d.query(4), {{0, 9}, {4, 4}, {4, 4}});
    assert(d.erase(Interval{4, 4}));
    assert(d.size() == 2);
    check(d.query(4), {{0, 9}, {4, 4}});
    assert(d.erase(Interval{4, 4}));
    check(d.query(9), {{0, 9}});
    assert(d.erase(Interval{0, 9}));
    assert(d.empty());

    std::cout << "all interval tree tests passed\n";
    return 0;
}
