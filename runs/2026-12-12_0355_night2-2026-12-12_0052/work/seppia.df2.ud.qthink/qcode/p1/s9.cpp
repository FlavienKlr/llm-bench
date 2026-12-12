#include <cassert>
#include <algorithm>
#include <climits>
#include <vector>

struct Interval {
    int l, r;
    bool operator==(const Interval& o) const { return l == o.l && r == o.r; }
};

namespace it {

struct Node {
    Interval iv;
    int maxR, h;
    Node *left, *right;
    explicit Node(const Interval& i) : iv(i), maxR(i.r), h(1), left(nullptr), right(nullptr) {}
};

inline int hgt(const Node* n) { return n ? n->h : 0; }
inline int mx(const Node* n)  { return n ? n->maxR : INT_MIN; }
inline int bal(const Node* n) { return hgt(n ? n->left : nullptr) - hgt(n ? n->right : nullptr); }

void pull(Node* n) {
    n->maxR = std::max(n->iv.r, std::max(mx(n->left), mx(n->right)));
    n->h = 1 + std::max(hgt(n->left), hgt(n->right));
}

Node* rotR(Node* y) {
    Node* x = y->left;
    y->left = x->right;
    x->right = y;
    pull(y); pull(x);
    return x;
}

Node* rotL(Node* x) {
    Node* y = x->right;
    x->right = y->left;
    y->left = x;
    pull(x); pull(y);
    return y;
}

bool before(const Interval& a, const Interval& b) {
    return a.l < b.l || (a.l == b.l && a.r < b.r);
}

Node* insert(Node* n, const Interval& iv) {
    if (!n) return new Node(iv);
    if (before(iv, n->iv)) n->left = insert(n->left, iv);
    else                   n->right = insert(n->right, iv);
    pull(n);
    int b = bal(n);
    if (b > 1 && before(iv, n->left->iv))       return rotR(n);
    if (b < -1 && before(n->right->iv, iv))     return rotL(n);
    if (b > 1)  { n->left  = rotL(n->left);  return rotR(n); }
    if (b < -1) { n->right = rotR(n->right); return rotL(n); }
    return n;
}

Node* erase(Node* n, const Interval& iv) {
    if (!n) return nullptr;
    if (iv == n->iv) {
        if (!n->left)  { Node* r = n->right; delete n; return r; }
        if (!n->right) { Node* l = n->left;  delete n; return l; }
        Node* s = n->right;
        while (s->left) s = s->left;
        n->iv = s->iv;
        n->right = erase(n->right, s->iv);
    } else if (before(iv, n->iv)) {
        n->left = erase(n->left, iv);
    } else {
        n->right = erase(n->right, iv);
    }
    pull(n);
    int b = bal(n);
    if (b > 1 && bal(n->left) >= 0)  return rotR(n);
    if (b > 1)  { n->left  = rotL(n->left);  return rotR(n); }
    if (b < -1 && bal(n->right) <= 0) return rotL(n);
    if (b < -1) { n->right = rotR(n->right); return rotL(n); }
    return n;
}

void collect(const Node* n, int p, std::vector<Interval>& out) {
    if (!n || n->maxR < p) return;
    if (n->iv.l > p) { collect(n->left, p, out); return; }  // right keys all > p
    collect(n->left, p, out);
    if (n->iv.r >= p) out.push_back(n->iv);
    collect(n->right, p, out);
}

void freeNode(Node* n) {
    if (!n) return;
    freeNode(n->left);
    freeNode(n->right);
    delete n;
}

}  // namespace it

class IntervalTree {
public:
    ~IntervalTree() { it::freeNode(root); }
    void insert(const Interval& iv) { root = it::insert(root, iv); }
    void erase(const Interval& iv)  { root = it::erase(root, iv); }
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        it::collect(root, p, out);
        return out;
    }
private:
    it::Node* root = nullptr;
};

int main() {
    IntervalTree t;

    // Empty tree.
    assert(t.query(0).empty());
    assert(t.query(42).empty());
    t.erase({1, 2});                 // no-op on empty tree
    assert(t.query(1).empty());

    t.insert({1, 5});
    t.insert({2, 3});
    t.insert({6, 7});
    t.insert({8, 9});
    t.insert({10, 12});
    t.insert({12, 15});
    t.insert({1, 5});                // duplicate

    auto r = t.query(3);             // covered by [1,5],[1,5],[2,3]
    assert(r.size() == 3);
    for (const auto& iv : r) assert(iv.l <= 3 && 3 <= iv.r);

    assert(t.query(0).empty());      // before everything
    assert(t.query(5).size() == 2);  // touching right endpoint of [1,5]
    r = t.query(6);                  // touching left endpoint of [6,7]
    assert(r.size() == 1 && r[0] == Interval{6, 7});
    r = t.query(12);                 // shared endpoint of [10,12] and [12,15]
    assert(r.size() == 2);
    assert(t.query(15).size() == 1);
    assert(t.query(100).empty());

    t.erase({1, 5});                 // removes one duplicate
    assert(t.query(5).size() == 1);
    assert(t.query(3).size() == 2);
    t.erase({2, 3});
    assert(t.query(3).size() == 1);

    t.insert({4, 4});
    t.erase({4, 5});                 // not present: no change
    assert(t.query(4).size() == 2);
    t.erase({4, 4});
    assert(t.query(4).size() == 1);

    t.erase({1, 5});                 // empty the tree
    t.erase({6, 7});
    t.erase({8, 9});
    t.erase({10, 12});
    t.erase({12, 15});
    assert(t.query(0).empty());
    assert(t.query(7).empty());
    assert(t.query(100).empty());

    IntervalTree big;                // rebalancing stress
    for (int i = 0; i < 50; ++i) big.insert({i, i + 3});
    for (int i = 0; i < 50; ++i) {
        auto hits = big.query(i);
        assert(!hits.empty());
        for (const auto& iv : hits) assert(iv.l <= i && i <= iv.r);
    }
    for (int i = 0; i < 50; ++i) big.erase({i, i + 3});
    assert(big.query(25).empty());

    return 0;
}
