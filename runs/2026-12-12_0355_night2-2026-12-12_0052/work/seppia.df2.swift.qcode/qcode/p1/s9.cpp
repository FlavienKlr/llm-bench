#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <random>
using namespace std;

struct IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node *left, *right;
        int sz;
        Node(int l, int h)
            : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr), sz(1) {}
    };
    Node *root;

    IntervalTree() : root(nullptr) {}

    int getSZ(Node *n) const { return n ? n->sz : 0; }
    int getMaxHi(Node *n) const { return n ? n->maxHi : -2147483648; }

    void update(Node *n) {
        if (!n) return;
        n->sz = 1 + getSZ(n->left) + getSZ(n->right);
        n->maxHi = n->hi;
        if (n->left) n->maxHi = max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = max(n->maxHi, n->right->maxHi);
    }

    void rotRight(Node *&n) {
        Node *l = n->left;
        n->left = l->right;
        l->right = n;
        update(n);
        update(l);
        n = l;
    }

    void rotLeft(Node *&n) {
        Node *r = n->right;
        n->right = r->left;
        r->left = n;
        update(n);
        update(r);
        n = r;
    }

    int getBalance(Node *n) const {
        return n ? getSZ(n->left) - getSZ(n->right) : 0;
    }

    void rebalance(Node *&n) {
        update(n);
        int b = getBalance(n);
        if (b > 1 && getBalance(n->left) >= 0) {
            rotRight(n);
        } else if (b > 1 && getBalance(n->left) < 0) {
            rotLeft(n->left);
            rotRight(n);
        } else if (b < -1 && getBalance(n->right) <= 0) {
            rotLeft(n);
        } else if (b < -1 && getBalance(n->right) > 0) {
            rotRight(n->right);
            rotLeft(n);
        }
    }

    Node *insert(Node *n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (lo <= n->lo) {
            rotLeft(n);
        } else {
            n->maxHi = max(n->maxHi, hi);
        }
        if (lo <= n->lo) {
            n->left = insert(n->left, lo, hi);
        } else {
            n->right = insert(n->right, lo, hi);
        }
        rebalance(n);
        return n;
    }

    void insert(int lo, int hi) { root = insert(root, lo, hi); }

    Node *minNode(Node *n) const {
        while (n->left) n = n->left;
        return n;
    }

    Node *erase(Node *n, int lo, int hi) {
        if (!n) return nullptr;
        if (lo == n->lo && hi == n->hi) {
            if (!n->left) {
                auto *r = n->right;
                delete n;
                return r;
            }
            if (!n->right) {
                auto *l = n->left;
                delete n;
                return l;
            }
            auto *m = minNode(n->right);
            n->lo = m->lo;
            n->hi = m->hi;
            n->right = erase(n->right, m->lo, m->hi);
        } else if (lo <= n->lo) {
            n->left = erase(n->left, lo, hi);
        } else {
            n->right = erase(n->right, lo, hi);
        }
        if (!n) return nullptr;
        rebalance(n);
        return n;
    }

    void erase(int lo, int hi) { root = erase(root, lo, hi); }

    void query(Node *n, int p, vector<pair<int, int>> &out) const {
        if (!n || getMaxHi(n) < p) return;
        if (n->lo <= p) out.push_back({n->lo, n->hi});
        if (n->left) query(n->left, p, out);
        if (n->right && n->lo < p) query(n->right, p, out);
    }

    vector<pair<int, int>> query(int p) const {
        vector<pair<int, int>> res;
        query(root, p, res);
        sort(res.begin(), res.end());
        return res;
    }

    void destroy(Node *n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
    ~IntervalTree() { destroy(root); }
};

bool hasOverlap(const vector<pair<int,int>> &v, int lo, int hi) {
    for (auto &[a, b] : v)
        if (a == lo && b == hi) return true;
    return false;
}

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.query(0).empty());
        assert(t.query(100).empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 15);

        auto r = t.query(2);
        assert(hasOverlap(r, 1, 5));
        assert(!hasOverlap(r, 3, 8));

        auto r2 = t.query(4);
        assert(hasOverlap(r2, 1, 5));
        assert(hasOverlap(r2, 3, 8));
        assert(!hasOverlap(r2, 10, 15));

        auto r3 = t.query(10);
        assert(!hasOverlap(r3, 1, 5));
        assert(hasOverlap(r3, 10, 15));
    }

    // Touching endpoints: interval [a,b] and point p, overlap if a<=p && p<=b
    {
        IntervalTree t;
        t.insert(5, 10);
        t.insert(12, 20);

        // Point 5 is inside [5,10]
        assert(hasOverlap(t.query(5), 5, 10));
        // Point 10 is inside [5,10]
        assert(hasOverlap(t.query(10), 5, 10));
        // Point 12 is inside [12,20]
        assert(hasOverlap(t.query(12), 12, 20));
        // Point 11 is not inside anything
        auto r = t.query(11);
        assert(!hasOverlap(r, 5, 10));
        assert(!hasOverlap(r, 12, 20));
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 15);
        t.insert(4, 6);

        t.erase(3, 8);

        auto r = t.query(4);
        assert(hasOverlap(r, 1, 5));
        assert(!hasOverlap(r, 3, 8));
        assert(hasOverlap(r, 4, 6));

        t.erase(1, 5);
        auto r2 = t.query(4);
        assert(!hasOverlap(r2, 1, 5));
        assert(hasOverlap(r2, 4, 6));

        t.erase(4, 6);
        t.erase(10, 15);
        assert(t.query(3).empty());
        assert(t.query(12).empty());
    }

    // Stress test with many intervals
    {
        IntervalTree t;
        vector<pair<int,int>> all;
        mt19937 rng(42);
        for (int i = 0; i < 200; i++) {
            int lo = rng() % 1000;
            int hi = lo + rng() % 50;
            t.insert(lo, hi);
            all.push_back({lo, hi});
        }
        for (int p = 0; p < 1000; p++) {
            auto res = t.query(p);
            for (auto &[lo, hi] : res) {
                assert(lo <= p && p <= hi);
            }
        }
        cout << "All tests passed." << endl;
    }
}
