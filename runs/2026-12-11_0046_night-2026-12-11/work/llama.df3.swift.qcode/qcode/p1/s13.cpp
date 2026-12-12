#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv;
    int maxHi;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;
    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }
    static void pull(Node* n) {
        if (!n) return;
        n->maxHi = n->iv.hi;
        if (n->left)  n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }
    Node* build(std::vector<Interval>& ivs, int l, int r) {
        if (l >= r) return nullptr;
        int m = (l + r) / 2;
        Node* n = new Node(ivs[m]);
        n->left  = build(ivs, l, m);
        n->right = build(ivs, m + 1, r);
        pull(n);
        return n;
    }
    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }
    void insert(Node*& n, const Interval& iv) {
        if (!n) { n = new Node(iv); return; }
        if (iv < n->iv) {
            insert(n->left, iv);
        } else {
            insert(n->right, iv);
        }
        pull(n);
    }
    Node* remove(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (iv < n->iv) {
            n->left = remove(n->left, iv);
        } else if (n->iv < iv) {
            n->right = remove(n->right, iv);
        } else if (iv == n->iv) {
            if (!n->left)  { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left;  delete n; return l; }
            // find in-order successor
            Node* par = n;
            Node* succ = n->right;
            while (succ->left) { par = succ; succ = succ->left; }
            n->iv = succ->iv;
            if (par == n) n->right = remove(n->right, succ->iv);
            else          par->left = remove(par->left, succ->iv);
        } else {
            n->right = remove(n->right, iv);
        }
        pull(n);
        return n;
    }
    void query(Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (maxHi(n) <= pt) return;
        if (n->iv.lo <= pt) out.push_back(n->iv);
        if (n->left)  query(n->left, pt, out);
        if (n->right && n->right->iv.lo <= pt) query(n->right, pt, out);
    }
    bool contains(Node* n, const Interval& iv) const {
        if (!n) return false;
        if (iv == n->iv) return true;
        return contains(iv < n->iv ? n->left : n->right, iv);
    }
public:
    IntervalTree() : root(nullptr) {}
    IntervalTree(std::vector<Interval> ivs) : root(nullptr) {
        std::sort(ivs.begin(), ivs.end());
        root = build(ivs, 0, (int)ivs.size());
    }
    ~IntervalTree() { clear(root); }
    void insert(const Interval& iv) { insert(root, iv); }
    void erase(const Interval& iv)  { root = remove(root, iv); }
    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    bool contains(const Interval& iv) const { return contains(root, iv); }
    bool empty() const { return !root; }
    int size() const {
        // simple count
        struct C { int n = 0; } c;
        std::function<void(Node*)> cnt = [&](Node* n) {
            if (!n) return;
            c.n++;
            cnt(n->left);
            cnt(n->right);
        };
        cnt(root);
        return c.n;
    }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());

    // Build from intervals
    std::vector<Interval> ivs = {{1,5},{2,3},{4,8},{6,10},{12,15}};
    IntervalTree t2(ivs);
    assert(!t2.empty());
    assert(t2.size() == 5);

    // Query point 3 → [1,5],[2,3]
    auto r = t2.query(3);
    assert(r.size() == 2);
    assert((r[0] == Interval{1,5}) && (r[1] == Interval{2,3}));

    // Query point 1 → only [1,5] (inclusive start)
    r = t2.query(1);
    assert(r.size() == 1);
    assert(r[0] == Interval{1,5});

    // Query point 15 → [12,15] (inclusive end)
    r = t2.query(15);
    assert(r.size() == 1);
    assert(r[0] == Interval{12,15});

    // Query point 16 → empty (touching endpoint not overlapping)
    r = t2.query(16);
    assert(r.empty());

    // Insert and query
    t2.insert({14, 20});
    r = t2.query(14);
    // should contain [6,10]? No: 10<14. [12,15] and [14,20]
    assert(r.size() == 2);

    // Erase
    t2.erase({12, 15});
    assert(!t2.contains({12, 15}));
    r = t2.query(14);
    assert(r.size() == 1);
    assert(r[0] == Interval{14, 20});

    // Erase from empty
    IntervalTree t3;
    t3.insert({5, 5});
    assert(t3.size() == 1);
    t3.erase({5, 5});
    assert(t3.empty());
    assert(t3.query(5).empty());

    std::cout << "All tests passed.\n";
}
