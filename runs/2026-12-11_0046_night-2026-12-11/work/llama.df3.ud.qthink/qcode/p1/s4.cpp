#include <algorithm>
#include <cassert>
#include <climits>
#include <vector>

struct Interval {
    int lo = 0, hi = 0;
    bool operator<(const Interval& o) const {
        return lo != o.lo ? lo < o.lo : hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

// Augmented BST interval tree: each node stores the max "hi" in its subtree,
// supporting insert, erase, and stabbing queries (all intervals containing a point).
class IntervalTree {
public:
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) { root_ = insertNode(root_, iv); }
    bool erase(const Interval& iv) { return eraseRec(root_, iv); }
    bool empty() const { return root_ == nullptr; }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> out;
        queryRec(root_, point, out);
        return out;
    }

private:
    struct Node {
        Interval iv;
        int maxHi;
        Node* left = nullptr;
        Node* right = nullptr;
        explicit Node(Interval i) : iv(i), maxHi(i.hi) {}
    };
    Node* root_ = nullptr;

    static int maxHiOf(const Node* n) { return n ? n->maxHi : INT_MIN; }

    static Node* insertNode(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->left = insertNode(n->left, iv);
        else n->right = insertNode(n->right, iv);
        if (iv.hi > n->maxHi) n->maxHi = iv.hi;
        return n;
    }

    static void eraseMin(Node*& n) {
        if (!n->left) {
            Node* dead = n;
            n = n->right;
            delete dead;
            return;
        }
        eraseMin(n->left);
        n->maxHi = std::max({n->iv.hi, maxHiOf(n->left), maxHiOf(n->right)});
    }

    static bool eraseRec(Node*& n, const Interval& iv) {
        if (!n) return false;
        if (iv < n->iv) return eraseRec(n->left, iv);
        if (n->iv < iv) return eraseRec(n->right, iv);
        if (n->left && n->right) {
            Node* succ = n->right;
            while (succ->left) succ = succ->left;
            n->iv = succ->iv;
            eraseMin(n->right);
        } else {
            Node* dead = n;
            n = n->left ? n->left : n->right;
            delete dead;
        }
        if (n) n->maxHi = std::max({n->iv.hi, maxHiOf(n->left), maxHiOf(n->right)});
        return true;
    }

    static void queryRec(const Node* n, int q, std::vector<Interval>& out) {
        if (!n || n->maxHi < q) return;
        queryRec(n->left, q, out);
        if (n->iv.lo <= q && q <= n->iv.hi) out.push_back(n->iv);
        if (q >= n->iv.lo) queryRec(n->right, q, out);
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
};

static void expectEq(const std::vector<Interval>& got, std::vector<Interval> want) {
    std::vector<Interval> g = got;
    std::sort(g.begin(), g.end());
    std::sort(want.begin(), want.end());
    assert(g == want);
}

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());
    assert(!t.erase(Interval{2, 9}));

    t.insert(Interval{1, 5});
    t.insert(Interval{8, 10});
    t.insert(Interval{12, 15});
    t.insert(Interval{3, 7});
    t.insert(Interval{2, 3});
    t.insert(Interval{6, 6});
    assert(!t.empty());

    expectEq(t.query(4), {Interval{1, 5}, Interval{3, 7}});
    expectEq(t.query(6), {Interval{3, 7}, Interval{6, 6}});
    // Touching endpoints are inclusive.
    expectEq(t.query(3), {Interval{1, 5}, Interval{2, 3}, Interval{3, 7}});
    expectEq(t.query(5), {Interval{1, 5}, Interval{3, 7}});
    expectEq(t.query(7), {Interval{3, 7}});
    expectEq(t.query(8), {Interval{8, 10}});
    expectEq(t.query(11), {});
    expectEq(t.query(0), {});
    expectEq(t.query(20), {});

    assert(t.erase(Interval{6, 6}));
    expectEq(t.query(6), {Interval{3, 7}});
    assert(!t.erase(Interval{4, 4}));
    assert(t.erase(Interval{1, 5}));
    assert(!t.erase(Interval{1, 5}));
    expectEq(t.query(4), {Interval{3, 7}});
    expectEq(t.query(5), {Interval{3, 7}});

    assert(t.erase(Interval{2, 3}));
    assert(t.erase(Interval{3, 7}));
    assert(t.erase(Interval{8, 10}));
    assert(t.erase(Interval{12, 15}));
    assert(t.empty());
    assert(t.query(8).empty());

    // Erase a root with two children.
    IntervalTree tc;
    tc.insert(Interval{5, 5});
    tc.insert(Interval{3, 3});
    tc.insert(Interval{7, 7});
    assert(tc.erase(Interval{5, 5}));
    expectEq(tc.query(5), {});
    expectEq(tc.query(3), {Interval{3, 3}});
    expectEq(tc.query(7), {Interval{7, 7}});

    // Inorder successor that itself has a right child.
    IntervalTree ts;
    ts.insert(Interval{5, 5});
    ts.insert(Interval{7, 7});
    ts.insert(Interval{6, 6});
    assert(ts.erase(Interval{5, 5}));
    expectEq(ts.query(6), {Interval{6, 6}});
    expectEq(ts.query(7), {Interval{7, 7}});

    // Duplicate intervals: erase removes only one copy.
    IntervalTree d;
    d.insert(Interval{2, 4});
    d.insert(Interval{2, 4});
    expectEq(d.query(3), {Interval{2, 4}, Interval{2, 4}});
    assert(d.erase(Interval{2, 4}));
    expectEq(d.query(3), {Interval{2, 4}});

    // Max-endpoint pruning stays correct after erasing the subtree max.
    IntervalTree p;
    p.insert(Interval{5, 20});
    p.insert(Interval{1, 2});
    p.insert(Interval{3, 4});
    assert(p.erase(Interval{5, 20}));
    expectEq(p.query(3), {Interval{3, 4}});
    expectEq(p.query(1), {Interval{1, 2}});
    expectEq(p.query(20), {});

    return 0;
}
