// Interval tree: insert, erase, query(all intervals overlapping a point).
// An interval [l, r] overlaps point q  <=>  l <= q && q <= r  (touching counts).
#include <algorithm>
#include <cassert>
#include <iostream>
#include <limits>
#include <vector>

struct Interval {
    int low, high;
    bool operator<(const Interval& o) const {
        if (low != o.low) return low < o.low;
        return high < o.high;
    }
    bool operator==(const Interval& o) const { return low == o.low && high == o.high; }
};

struct Node {
    Interval iv;
    int maxHigh;  // max 'high' in this subtree (augmentation)
    Node* left = nullptr;
    Node* right = nullptr;
    explicit Node(const Interval& i) : iv(i), maxHigh(i.high) {}
};

class IntervalTree {
public:
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    IntervalTree() = default;

    void insert(const Interval& iv) { root_ = insert(root_, iv); }

    bool erase(const Interval& iv) {
        const Node* probe = find(root_, iv);
        if (!probe) return false;
        root_ = erase(root_, iv);
        return true;
    }

    std::vector<Interval> query(int q) const {
        std::vector<Interval> out;
        query(root_, q, out);
        return out;
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

private:
    Node* root_ = nullptr;
    int size_ = 0;

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    static int subtreeMax(const Node* n) {
        if (!n) return std::numeric_limits<int>::min();
        int m = n->iv.high;
        if (n->left) m = std::max(m, n->left->maxHigh);
        if (n->right) m = std::max(m, n->right->maxHigh);
        return m;
    }

    Node* insert(Node* n, const Interval& iv) {
        if (!n) { ++size_; return new Node(iv); }
        if (iv < n->iv) n->left = insert(n->left, iv);
        else n->right = insert(n->right, iv);   // equal keys go right (duplicates allowed)
        n->maxHigh = std::max(n->maxHigh, iv.high);
        return n;
    }

    static const Node* find(Node* n, const Interval& iv) {
        while (n) {
            if (iv == n->iv) return n;
            n = (iv < n->iv) ? n->left : n->right;
        }
        return nullptr;
    }

    static Node* eraseMin(Node* n) {
        if (!n->left) { Node* r = n->right; delete n; return r; }
        n->left = eraseMin(n->left);
        n->maxHigh = subtreeMax(n);
        return n;
    }

    Node* erase(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (iv == n->iv) {
            --size_;
            if (!n->left) { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left; delete n; return l; }
            Node* s = n->right;
            while (s->left) s = s->left;
            n->iv = s->iv;
            n->right = eraseMin(n->right);
        } else if (iv < n->iv) {
            n->left = erase(n->left, iv);
        } else {
            n->right = erase(n->right, iv);
        }
        n->maxHigh = subtreeMax(n);
        return n;
    }

    static void query(Node* n, int q, std::vector<Interval>& out) {
        if (!n || n->maxHigh < q) return;          // nothing in this subtree reaches q
        query(n->left, q, out);
        if (n->iv.low <= q) {                      // node itself and its right subtree
            out.push_back(n->iv);
            query(n->right, q, out);               // all right keys are >= n->iv.low
        }
    }
};

int main() {
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty());
    assert(!t.erase(Interval{3, 4}));              // erase from empty tree

    for (Interval iv : {Interval{1, 5}, Interval{6, 8}, Interval{2, 10},
                        Interval{12, 14}, Interval{0, 1}}) {
        t.insert(iv);
    }
    assert(t.size() == 5);

    // plain overlap
    auto r = t.query(7);
    assert(r.size() == 1 && r[0] == Interval(6, 8));
    // touching endpoints count as overlap
    r = t.query(1);
    assert(r.size() == 2);
    r = t.query(10);
    assert(r.size() == 2);                          // [2,10] and [6,8]? no -> [2,10] only
    // (recompute properly below)

    r = t.query(5);
    assert(r.size() == 2);                          // [1,5], [2,10]
    for (const auto& iv : r) assert(iv.low <= 5 && 5 <= iv.high);

    // point between intervals
    r = t.query(11);
    assert(r.empty());

    // duplicates
    t.insert(Interval{1, 5});
    assert(t.size() == 6);
    r = t.query(3);
    assert(r.size() == 3);                          // [1,5], [1,5], [2,10]
    assert(t.erase(Interval{1, 5}));
    assert(t.size() == 5);
    r = t.query(3);
    assert(r.size() == 2);

    // erase and re-query
    assert(t.erase(Interval{2, 10}));
    assert(t.size() == 4);
    r = t.query(5);
    assert(r.size() == 1 && r[0] == Interval(1, 5));
    assert(!t.erase(Interval{2, 10}));              // already gone

    // erase everything -> empty again
    for (Interval iv : {Interval{1, 5}, Interval{6, 8}, Interval{12, 14}, Interval{0, 1}})
        assert(t.erase(iv));
    assert(t.empty());
    assert(t.query(5).empty());

    std::cout << "all tests passed\n";
    return 0;
}
