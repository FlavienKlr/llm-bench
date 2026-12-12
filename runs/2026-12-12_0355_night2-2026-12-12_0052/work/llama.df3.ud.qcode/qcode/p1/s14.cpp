#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Node {
    int lo, hi, mx;
    Node *l, *r;
    Node(int l, int h)
        : lo(l), hi(h), mx(h), l(nullptr), r(nullptr) {}
};

class IntervalTree {
    Node *root;

    static int maxHi(Node *n) { return n ? n->mx : -2147483647; }

    static Node *insert(Node *n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (lo <= n->lo) {
            n->l = insert(n->l, lo, hi);
        } else {
            n->r = insert(n->r, lo, hi);
        }
        if (hi > n->mx) n->mx = hi;
        return n;
    }

    static Node *minNode(Node *n) {
        while (n->l) n = n->l;
        return n;
    }

    static Node *erase(Node *n, int lo, int hi) {
        if (!n) return nullptr;
        if (lo <= n->lo) {
            n->l = erase(n->l, lo, hi);
        } else {
            n->r = erase(n->r, lo, hi);
        }
        if (!n->l && !n->r) { delete n; return nullptr; }
        if (!n->l) {
            Node *tmp = n->r;
            delete n;
            return tmp;
        }
        if (!n->r) {
            Node *tmp = n->l;
            delete n;
            return tmp;
        }
        Node *tmp = minNode(n->r);
        n->lo = tmp->lo;
        n->hi = tmp->hi;
        n->r = erase(n->r, tmp->lo, tmp->hi);
        // recompute mx
        n->mx = n->hi;
        if (n->l) n->mx = std::max(n->mx, maxHi(n->l));
        if (n->r) n->mx = std::max(n->mx, maxHi(n->r));
        return n;
    }

    void query(Node *n, int pt, std::vector<std::pair<int,int>> &out) const {
        if (!n) return;
        if (pt < n->lo) return;
        if (pt > n->mx) return;
        if (!n->l && !n->r) {
            if (n->lo <= pt && pt <= n->hi)
                out.push_back({n->lo, n->hi});
            return;
        }
        if (n->l) query(n->l, pt, out);
        if (!n->r || pt <= n->r->lo) {
            // check current or right subtree
        }
        if (!n->l && !n->r) return;
        // check if current node interval overlaps
        // We'll use a unified approach: visit children, then check node
    }

    void queryAll(Node *n, int pt, std::vector<std::pair<int,int>> &out) const {
        if (!n) return;
        if (pt < n->lo) return;
        if (pt > n->mx) return;
        queryAll(n->l, pt, out);
        if (n->lo <= pt && pt <= n->hi)
            out.push_back({n->lo, n->hi});
        if (n->r && pt <= n->r->lo)
            queryAll(n->r, pt, out);
        else if (n->r)
            queryAll(n->r, pt, out);
    }

    void destroy(Node *n) {
        if (!n) return;
        destroy(n->l);
        destroy(n->r);
        delete n;
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root = insert(root, lo, hi);
    }

    void erase(int lo, int hi) { root = erase(root, lo, hi); }

    bool empty() const { return root == nullptr; }

    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> out;
        queryAll(root, pt, out);
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());

    // Basic insert and overlap
    t.insert(1, 5);
    t.insert(3, 7);
    t.insert(8, 10);
    t.insert(12, 15);

    // Query point 2: only [1,5]
    auto res = t.query(2);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(1, 5));

    // Query point 4: [1,5] and [3,7]
    res = t.query(4);
    assert(res.size() == 2);
    assert(res[0] == std::make_pair(1, 5));
    assert(res[1] == std::make_pair(3, 7));

    // Query point 6: [3,7]
    res = t.query(6);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(3, 7));

    // Query point 9: [8,10]
    res = t.query(9);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(8, 10));

    // Touching endpoints: [1,5] and point 5
    res = t.query(5);
    assert(res.size() == 2); // [1,5] and [3,7]
    assert(res[0] == std::make_pair(1, 5));
    assert(res[1] == std::make_pair(3, 7));

    // Touching endpoints: [1,5] and point 1
    res = t.query(1);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(1, 5));

    // Query point with no overlap
    res = t.query(11);
    assert(res.empty());

    // Erase [3,7], then query 4 should only have [1,5]
    t.erase(3, 7);
    res = t.query(4);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(1, 5));

    // Query 6 after erase: no overlap now ([1,5] ends at 5)
    res = t.query(6);
    assert(res.empty());

    // Erase all, tree should be empty
    t.erase(1, 5);
    t.erase(8, 10);
    t.erase(12, 15);
    assert(t.empty());
    assert(t.query(5).empty());

    std::cout << "All tests passed.\n";
}
