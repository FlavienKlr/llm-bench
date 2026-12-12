#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct IntervalTree {
    struct Node {
        int lo, hi, maxEnd;
        Node* left;
        Node* right;
        int sz;
        Node(int l, int h)
            : lo(l), hi(h), maxEnd(h), left(nullptr), right(nullptr), sz(1) {}
    };
    Node* root = nullptr;

    static int mx(int a, int b) { return a > b ? a : b; }
    static int sz(Node* n) { return n ? n->sz : 0; }
    static int me(Node* n) { return n ? n->maxEnd : -2147483647; }
    static void pull(Node* n) {
        if (!n) return;
        n->maxEnd = mx(n->hi, mx(me(n->left), me(n->right)));
        n->sz = 1 + sz(n->left) + sz(n->right);
    }
    int size() const { return sz(root); }

    void insert(int lo, int hi) {
        if (lo > hi) std::swap(lo, hi);
        root = ins(root, lo, hi);
    }
    bool erase(int lo, int hi) {
        if (lo > hi) std::swap(lo, hi);
        return era(root, lo, hi);
    }
    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> r;
        qr(root, pt, r);
        return r;
    }

  private:
    Node* ins(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (lo < n->lo) { n->right = ins(n->right, lo, hi); }
        else            { n->left  = ins(n->left,  lo, hi); }
        pull(n);
        return n;
    }
    bool era(Node*& n, int lo, int hi) {
        if (!n) return false;
        if (n->lo == lo && n->hi == hi) {
            Node* dead = n;
            if (!n->left)  { n = n->right; delete dead; return true; }
            if (!n->right) { n = n->left;  delete dead; return true; }
            Node* succ = n->right;
            while (succ->left) succ = succ->left;
            n->lo = succ->lo;
            n->hi = succ->hi;
            era(n->right, succ->lo, succ->hi);
            pull(n);
            return true;
        }
        bool r;
        if (lo < n->lo) r = era(n->right, lo, hi);
        else            r = era(n->left,  lo, hi);
        if (r) pull(n);
        return r;
    }
    void qr(Node* n, int pt, std::vector<std::pair<int,int>>& out) const {
        if (!n || me(n) < pt) return;
        if (n->left) qr(n->left, pt, out);
        if (n->lo <= pt) out.push_back({n->lo, n->hi});
        if (n->hi >= pt && n->right) qr(n->right, pt, out);
    }
};

int main() {
    // Empty tree
    { IntervalTree t; assert(t.size() == 0); assert(t.query(0).empty()); }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert(1, 10); t.insert(5, 15); t.insert(20, 30);
        assert(t.size() == 3);
        auto r = t.query(7);  // [1,10] and [5,15]
        assert(r.size() == 2);
        r = t.query(12);      // [5,15]
        assert(r.size() == 1);
        r = t.query(25);      // [20,30]
        assert(r.size() == 1);
        r = t.query(0);       // none
        assert(r.empty());
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert(1, 5); t.insert(5, 10);
        auto r = t.query(5);  // both touch at 5
        assert(r.size() == 2);
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 10); t.insert(5, 15); t.insert(20, 30);
        assert(t.erase(5, 15));
        assert(t.size() == 2);
        assert(!t.erase(5, 15));
        auto r = t.query(7);
        assert(r.size() == 1);  // [1,10]
    }

    std::cout << "All tests passed.\n";
}
