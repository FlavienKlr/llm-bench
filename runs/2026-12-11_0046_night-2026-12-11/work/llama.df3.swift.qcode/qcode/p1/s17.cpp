#include <algorithm>
#include <cassert>
#include <string>
#include <vector>

struct IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        int sz = 1;
        Node* l = nullptr;
        Node* r = nullptr;
        Node(int l, int h) : lo(l), hi(h), maxHi(h) {}
    };
    Node* root = nullptr;

    int subLeft(Node* n) const { return n->l ? n->l->sz : 0; }
    int subRight(Node* n) const { return n->r ? n->r->sz : 0; }
    int mx(Node* n) const { return n ? n->maxHi : -2e9; }

    void pull(Node* n) {
        n->maxHi = std::max(n->hi, std::max(mx(n->l), mx(n->r)));
        n->sz = 1 + subLeft(n) + subRight(n);
    }

    void split(Node*& n, int k, Node*& a, Node*& b) {
        if (!n) { a = b = nullptr; return; }
        int sl = subLeft(n);
        if (k < sl) { split(n->l, k, a, n->l); b = n; pull(b); }
        else if (k > sl) { split(n->r, k - sl - 1, n->r, b); a = n; pull(a); }
        else { a = n->l; b = n->r; n->l = n->r = nullptr; pull(a); pull(b); }
    }

    void merge(Node*& n, Node* a, Node* b) {
        if (!a) { n = b; return; }
        if (!b) { n = a; return; }
        if (a->sz > b->sz) { std::swap(a, b); }
        n = b; split(n, subLeft(a), a->l, a->r); pull(n);
    }

    void splitAt(Node*& n, int val, Node*& a, Node*& b) {
        if (!n) { a = b = nullptr; return; }
        if (n->lo <= val) { splitAt(n->r, val, n->r, b); a = n; pull(a); }
        else { splitAt(n->l, val, a, n->l); b = n; pull(b); }
    }

    void insert(int lo, int hi) {
        Node* a; Node* b; splitAt(root, lo, a, b);
        Node* nd = new Node(lo, hi);
        merge(root, a, nd); merge(root, root, b);
    }

    void erase(int lo, int hi) {
        Node* a; Node* b; splitAt(root, lo, a, b);
        int k = subLeft(a);
        Node* nd; split(a, k, nd, a);
        if (nd && nd->lo == lo && nd->hi == hi) delete nd;
        merge(a, a, b); root = a;
    }

    std::vector<std::pair<int,int>> query(int pt) {
        std::vector<std::pair<int,int>> res;
        Node* cur = root;
        while (cur) {
            if (cur->lo <= pt) {
                if (cur->hi >= pt) res.push_back({cur->lo, cur->hi});
                cur = cur->r;
            } else if (mx(cur->l) >= pt) cur = cur->l;
            else break;
        }
        return res;
    }

    bool empty() const { return root == nullptr; }
    int size() const { return root ? root->sz : 0; }

    void clear(Node* n) { if (n) { clear(n->l); clear(n->r); delete n; } }
    ~IntervalTree() { clear(root); }
};

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(t.query(5).empty());

    // Test 1: basic overlaps
    t.insert(1, 10);
    t.insert(5, 15);
    t.insert(20, 30);
    assert(t.size() == 3);
    assert(!t.empty());

    {
        auto r = t.query(7);
        // intervals [1,10] and [5,15] overlap point 7
        assert(r.size() == 2);
    }
    {
        auto r = t.query(25);
        assert(r.size() == 1);
    }
    {
        auto r = t.query(0);
        assert(r.empty()); // no interval contains 0
    }
    {
        auto r = t.query(3);
        assert(r.size() == 1); // only [1,10]
    }

    // Test 2: touching endpoints
    {
        auto r = t.query(10);
        // [1,10] has hi=10 >= 10, [5,15] has lo=5<=10, hi=15>=10
        assert(r.size() == 2);
    }
    {
        auto r = t.query(15);
        // only [5,15] touches endpoint 15
        assert(r.size() == 1);
    }
    {
        auto r = t.query(20);
        // [20,30] starts at 20
        assert(r.size() == 1);
    }

    // Test 3: erase
    t.erase(5, 15);
    assert(t.size() == 2);
    {
        auto r = t.query(7);
        assert(r.size() == 1); // only [1,10]
    }
    {
        auto r = t.query(3);
        assert(r.size() == 1);
    }
    {
        auto r = t.query(10);
        assert(r.size() == 1); // [1,10] still there
    }

    t.erase(1, 10);
    assert(t.size() == 1);
    t.erase(20, 30);
    assert(t.size() == 0);
    assert(t.empty());
    assert(t.query(25).empty());
    assert(t.query(0).empty());

    // Test 4: touching endpoints explicitly
    t.insert(5, 10);
    t.insert(10, 15);
    {
        auto r = t.query(10);
        assert(r.size() == 2); // both touch point 10
    }
    {
        auto r = t.query(9);
        assert(r.size() == 1); // only [5,10]
    }
    {
        auto r = t.query(11);
        assert(r.size() == 1); // only [10,15]
    }

    // Test 5: many intervals
    IntervalTree t2;
    for (int i = 0; i < 50; ++i)
        t2.insert(i * 2, i * 2 + 5);
    assert(t2.size() == 50);
    {
        auto r = t2.query(0);
        assert(r.size() == 1); // only [0,5]
    }
    {
        auto r = t2.query(100);
        // intervals with lo<=100 and hi>=100: need i*2<=100 and i*2+5>=100 => i>=47.5 => i>=48
        // i=48: [96,101], i=49: [98,103] => 2 intervals
        assert(r.size() == 2);
    }
    {
        auto r = t2.query(50);
        // i*2<=50 => i<=25, i*2+5>=50 => i>=22.5 => i>=23
        // i=23..25 => 3 intervals
        assert(r.size() == 3);
    }

    // Test 6: erase non-existent interval does not corrupt
    t2.erase(999, 1000);
    assert(t2.size() == 50);

    return 0;
}
