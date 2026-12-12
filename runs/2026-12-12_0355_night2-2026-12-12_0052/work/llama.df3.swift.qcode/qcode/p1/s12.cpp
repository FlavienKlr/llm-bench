#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Node {
    int lo, hi, mx; // mx = max hi in subtree
    Node *l = nullptr, *r = nullptr;
    Node(int lo, int hi) : lo(lo), hi(hi), mx(hi) {}
};

struct IntervalTree {
    Node* root = nullptr;

    int mx(Node* n) { return n ? n->mx : -1; }
    void pull(Node* n) { n->mx = n->hi; if(n->l) n->mx=std::max(n->mx,n->l->mx); if(n->r) n->mx=std::max(n->mx,n->r->mx); }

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

    Node* minNode(Node* n) { while(n->l) n=n->l; return n; }
    Node* minNodeHelper(Node* n, Node*& cur) {
        if (!n) return nullptr;
        if (!cur) cur = n;
        if (n->lo >= cur->lo) return n;
        return minNodeHelper(n->l, cur);
    }

    Node* erase(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        if (n->lo == lo && n->hi == hi) {
            if (!n->l) { delete n->r; delete n; return n->r; }
            if (!n->r) { delete n->l; delete n; return n->l; }
            // two children: find in-order successor in right subtree
            Node* cur = nullptr;
            Node* succ = minNodeHelper(n->r, cur);
            n->lo = succ->lo; n->hi = succ->hi;
            n->r = erase(n->r, succ->lo, succ->hi);
            pull(n);
            return n;
        }
        if (lo <= n->lo) n->r = erase(n->r, lo, hi);
        else n->l = erase(n->l, lo, hi);
        pull(n);
        return n;
    }

    void query(Node* n, int pt, std::vector<std::pair<int,int>>& out) {
        if (!n) return;
        if (n->mx < pt) return;
        query(n->l, pt, out);
        if (n->lo <= pt && pt <= n->hi) out.push_back({n->lo, n->hi});
        if (n->lo > pt) return;
        query(n->r, pt, out);
    }

    void insert(int lo, int hi) { root = insert(root, lo, hi); }
    void erase(int lo, int hi) { root = erase(root, lo, hi); }
    std::vector<std::pair<int,int>> query(int pt) {
        std::vector<std::pair<int,int>> res;
        query(root, pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }

    void destroy(Node* n) { if(!n) return; destroy(n->l); destroy(n->r); delete n; }
    ~IntervalTree() { destroy(root); }
};

int main() {
    // empty tree
    {
        IntervalTree t;
        auto r = t.query(0);
        assert(r.empty());
    }
    // basic overlaps
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        auto r = t.query(5); // 5 in [1,10] and [5,15]
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(1,10));
        assert(r[1] == std::make_pair(5,15));
        r = t.query(10); // 10 in [1,10] and [5,15]
        assert(r.size() == 2);
        r = t.query(15); // 15 in [5,15]
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(5,15));
        r = t.query(20); // 20 in [20,30]
        assert(r.size() == 1);
        r = t.query(11); // only [5,15]
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(5,15));
        r = t.query(0);  // none
        assert(r.empty());
    }
    // touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);
        auto r = t.query(5);
        assert(r.size() == 2); // [1,5] and [5,10]
        r = t.query(10);
        assert(r.size() == 2); // [5,10] and [10,15]
        r = t.query(1);
        assert(r.size() == 1);
    }
    // erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        t.erase(5, 15);
        auto r = t.query(5);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(1,10));
        r = t.query(20);
        assert(r.size() == 1);
        t.erase(1, 10);
        t.erase(20, 30);
        r = t.query(25);
        assert(r.empty());
    }
    std::cout << "All tests passed.\n";
}
