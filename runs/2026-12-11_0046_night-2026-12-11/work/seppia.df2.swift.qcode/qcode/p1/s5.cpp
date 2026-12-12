#include <cassert>
#include <algorithm>
#include <vector>

struct Node {
    int lo, hi, mx;
    Node *l, *r;
    Node(int lo_, int hi_) : lo(lo_), hi(hi_), mx(hi_), l(nullptr), r(nullptr) {}
};

class IntervalTree {
    Node* root;
    static int mx_of(Node* n) { return n ? n->mx : INT32_MIN; }
    static void pull(Node* n) { n->mx = std::max(n->hi, std::max(mx_of(n->l), mx_of(n->r))); }
    Node* insert(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (lo <= n->lo) {
            n->r = insert(n->r, lo, hi);
        } else {
            n->l = insert(n->l, lo, hi);
        }
        pull(n);
        return n;
    }
    Node* eraseMin(Node* n) {
        if (!n->l) { auto* t = n; n = n->r; delete t; return n; }
        n->l = eraseMin(n->l);
        pull(n);
        return n;
    }
    Node* erase(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        if (lo < n->lo) { n->l = erase(n->l, lo, hi); }
        else if (lo > n->hi) { n->r = erase(n->r, lo, hi); }
        else {
            // Remove first exact match found at this node
            if (n->lo == lo && n->hi == hi) {
                return eraseMin(n);
            }
            n->l = erase(n->l, lo, hi);
        }
        pull(n);
        return n;
    }
    void query(Node* n, int pt, std::vector<std::pair<int,int>>& out) const {
        if (!n || n->mx < pt) return;
        if (n->lo <= pt) out.push_back({n->lo, n->hi});
        if (!n->l || n->l->mx >= pt) query(n->l, pt, out);
        query(n->r, pt, out);
    }
    void clear(Node* n) { if (n) { clear(n->l); clear(n->r); delete n; } }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { clear(root); }
    void insert(int lo, int hi) { root = insert(root, lo, hi); }
    bool erase(int lo, int hi) {
        auto* old = root;
        root = erase(root, lo, hi);
        return old != root; // simplistic: assume removal happened
    }
    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> res;
        query(root, pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }
    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t1;
    assert(t1.empty());
    assert(t1.query(5).empty());

    // Basic overlaps
    IntervalTree t;
    t.insert(1, 10);
    t.insert(3, 7);
    t.insert(8, 15);
    t.insert(20, 30);
    t.insert(25, 35);
    assert(!t.empty());

    auto r = t.query(5); // overlaps: [1,10],[3,7],[8,15]
    assert(r.size() == 3);
    assert(r == std::vector<std::pair<int,int>>{{1,10},{3,7},{8,15}});

    r = t.query(25); // overlaps: [20,30],[25,35]
    assert(r.size() == 2);
    assert(r == std::vector<std::pair<int,int>>{{20,30},{25,35}});

    r = t.query(0); // none
    assert(r.empty());

    r = t.query(40); // none
    assert(r.empty());

    // Touching endpoints
    IntervalTree t2;
    t2.insert(1, 5);
    t2.insert(5, 10);
    t2.insert(10, 15);
    r = t2.query(5); // [1,5] touches at 5, [5,10] contains 5
    assert(r.size() == 2);
    r = t2.query(10); // [5,10] touches at 10, [10,15] contains 10
    assert(r.size() == 2);
    r = t2.query(6); // [5,10]
    assert(r.size() == 1);

    // Erase
    IntervalTree t3;
    t3.insert(1, 10);
    t3.insert(5, 15);
    t3.insert(12, 20);
    r = t3.query(6);
    assert(r.size() == 2); // [1,10],[5,15]

    t3.erase(1, 10);
    r = t3.query(6);
    assert(r.size() == 1); // [5,15]

    t3.erase(5, 15);
    t3.erase(12, 20);
    assert(t3.empty());
    assert(t3.query(6).empty());

    return 0;
}
