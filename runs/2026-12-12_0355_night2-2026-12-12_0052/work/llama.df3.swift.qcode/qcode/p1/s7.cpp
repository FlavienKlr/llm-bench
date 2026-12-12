#include <algorithm>
#include <cassert>
#include <vector>

struct IntervalTree {
    struct Interval {
        int lo, hi;
        bool operator<(const Interval& o) const {
            return lo != o.lo ? lo < o.lo : hi < o.hi;
        }
        bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    };

    struct Node {
        Interval iv;
        int maxHi;
        Node* l = nullptr;
        Node* r = nullptr;
        int sz = 1;
    };

    int calcMax(Node* n) {
        if (!n) return INT32_MIN;
        int m = n->iv.hi;
        if (n->l) m = std::max(m, n->l->maxHi);
        if (n->r) m = std::max(m, n->r->maxHi);
        return m;
    }

    void pull(Node* n) {
        n->sz = 1 + (n->l ? n->l->sz : 0) + (n->r ? n->r->sz : 0);
        n->maxHi = calcMax(n);
    }

    Node* rotateR(Node* y) {
        auto* x = y->l;
        auto* T2 = x->r;
        x->r = y;
        y->l = T2;
        pull(y); pull(x);
        return x;
    }

    Node* rotateL(Node* x) {
        auto* y = x->r;
        auto* T2 = y->l;
        y->l = x;
        x->r = T2;
        pull(x); pull(y);
        return y;
    }

    int getBalance(Node* n) {
        if (!n) return 0;
        int ls = n->l ? n->l->sz : 0;
        int rs = n->r ? n->r->sz : 0;
        return ls - rs;
    }

    Node* rebalance(Node* n) {
        pull(n);
        int b = getBalance(n);
        if (b > 1) {
            if (getBalance(n->l) < 0) n->l = rotateL(n->l);
            return rotateR(n);
        }
        if (b < -1) {
            if (getBalance(n->r) > 0) n->r = rotateR(n->r);
            return rotateL(n);
        }
        return n;
    }

    Node* insert(Node* n, Interval iv) {
        if (!n) return new Node{iv, iv.hi, nullptr, nullptr, 1};
        if (iv < n->iv) n->l = insert(n->l, iv);
        else n->r = insert(n->r, iv);
        return rebalance(n);
    }

    Node* minNode(Node* n) {
        while (n->l) n = n->l;
        return n;
    }

    Node* eraseNode(Node* n, Interval iv) {
        if (!n) return nullptr;
        if (n->iv == iv) {
            if (!n->l) { auto* r2 = n->r; delete n; return r2; }
            if (!n->r) { auto* l2 = n->l; delete n; return l2; }
            auto* succ = minNode(n->r);
            n->iv = succ->iv;
            n->r = eraseNode(n->r, succ->iv);
        } else if (iv < n->iv) {
            n->l = eraseNode(n->l, iv);
        } else {
            n->r = eraseNode(n->r, iv);
        }
        if (!n) return nullptr;
        return rebalance(n);
    }

    void query(Node* n, int pt, std::vector<Interval>& out) {
        if (!n) return;
        if (n->l && n->l->maxHi >= pt) query(n->l, pt, out);
        if (n->iv.lo <= pt && n->iv.hi >= pt) out.push_back(n->iv);
        if (n->iv.lo <= pt) query(n->r, pt, out);
    }

    Node* root = nullptr;

    void insert(Interval iv) { root = insert(root, iv); }

    bool erase(Interval iv) {
        auto* n = find(root, iv);
        if (!n) return false;
        root = eraseNode(root, iv);
        return true;
    }

    std::vector<Interval> query(int pt) {
        std::vector<Interval> res;
        query(root, pt, res);
        return res;
    }

    bool empty() { return !root; }

    ~Node() = default;
    void free(Node* n) { if (n) { free(n->l); free(n->r); delete n; } }
    ~IntervalTree() { free(root); }

private:
    Node* find(Node* n, Interval iv) {
        while (n) {
            if (n->iv == iv) return n;
            if (iv < n->iv) n = n->l;
            else n = n->r;
        }
        return nullptr;
    }
};

int main() {
    IntervalTree t;
    assert(t.empty());

    t.insert({1, 5});
    t.insert({3, 7});
    t.insert({8, 10});
    t.insert({12, 15});

    auto res = t.query(4);
    assert(res.size() == 2);

    res = t.query(1);
    assert(res.size() == 1);

    res = t.query(6);
    assert(res.size() == 1);

    res = t.query(8);
    assert(res.size() == 1);

    res = t.query(10);
    assert(res.size() == 1);

    res = t.query(11);
    assert(res.size() == 0);

    assert(t.erase({3, 7}));
    res = t.query(4);
    assert(res.size() == 1);

    assert(!t.erase({100, 200}));

    t.erase({1, 5});
    res = t.query(3);
    assert(res.size() == 1);

    IntervalTree e;
    assert(e.empty());
    assert(e.query(0).size() == 0);

    e.insert({5, 5});
    res = e.query(5);
    assert(res.size() == 1);
    assert(!e.empty());
    e.erase({5, 5});
    assert(e.empty());

    return 0;
}
