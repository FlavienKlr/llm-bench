#include <algorithm>
#include <cassert>
#include <iostream>
#include <optional>
#include <utility>
#include <vector>

struct Node {
    int lo, hi;
    int maxHi;
    Node* left = nullptr;
    Node* right = nullptr;
};

struct IntervalTree {
    Node* root = nullptr;

    ~IntervalTree() { destroy(root); }

    void insert(int lo, int hi) { root = insert(root, lo, hi); }

    bool erase(int lo, int hi) {
        bool ok = false;
        root = erase(root, lo, hi, ok);
        return ok;
    }

    std::vector<std::pair<int,int>> queryPoint(int pt) {
        std::vector<std::pair<int,int>> res;
        queryPoint(root, pt, res);
        return res;
    }

    bool empty() const { return root == nullptr; }

private:
    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    Node* clone(Node* n) {
        if (!n) return nullptr;
        Node* c = new Node{n->lo, n->hi, n->maxHi, nullptr, nullptr};
        c->left = clone(n->left);
        c->right = clone(n->right);
        return c;
    }

    void updateMax(Node* n) {
        int m = n->hi;
        if (n->left) m = std::max(m, n->left->maxHi);
        if (n->right) m = std::max(m, n->right->maxHi);
        n->maxHi = m;
    }

    Node* insert(Node* n, int lo, int hi) {
        if (!n) return new Node{lo, hi, hi, nullptr, nullptr};
        if (lo <= n->lo) {
            n->left = insert(n->left, lo, hi);
        } else {
            n->right = insert(n->right, lo, hi);
        }
        updateMax(n);
        return n;
    }

    Node* erase(Node* n, int lo, int hi, bool& found) {
        if (!n) return nullptr;
        if (n->lo == lo && n->hi == hi) {
            found = true;
            if (!n->left && !n->right) { delete n; return nullptr; }
            if (!n->left) { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left; delete n; return l; }
            Node* succ = n->right;
            while (succ->left) succ = succ->left;
            int oldLo = n->lo, oldHi = n->hi, oldMax = n->maxHi;
            n->lo = succ->lo; n->hi = succ->hi; n->maxHi = succ->maxHi;
            n->right = erase(n->right, succ->lo, succ->hi, found);
            n->lo = oldLo; n->hi = oldHi; n->maxHi = oldMax;
            updateMax(n);
            return n;
        }
        if (n->lo < lo) n->left = erase(n->left, lo, hi, found);
        else n->right = erase(n->right, lo, hi, found);
        if (n->left || n->right) updateMax(n);
        return n;
    }

    void queryPoint(Node* n, int pt, std::vector<std::pair<int,int>>& res) const {
        if (!n) return;
        if (n->lo <= pt && pt <= n->hi)
            res.emplace_back(n->lo, n->hi);
        if (n->left && n->left->lo <= pt)
            queryPoint(n->left, pt, res);
        if (n->right && n->right->maxHi >= pt)
            queryPoint(n->right, pt, res);
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.queryPoint(0).empty());
        assert(!t.erase(1, 5));
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        auto r = t.queryPoint(7);
        assert(r.size() == 2);
        auto r2 = t.queryPoint(25);
        assert(r2.size() == 1);
        assert(r2[0] == std::make_pair(20, 30));
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);
        auto r = t.queryPoint(5);
        assert(r.size() == 2);
        auto r2 = t.queryPoint(10);
        assert(r2.size() == 2);
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(12, 20);
        assert(t.erase(5, 15));
        auto r = t.queryPoint(5);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(1, 10));
        assert(!t.erase(99, 99));
        assert(t.erase(1, 10));
        assert(t.erase(12, 20));
        assert(t.empty());
    }

    // Single-element tree
    {
        IntervalTree t;
        t.insert(3, 3);
        auto r = t.queryPoint(3);
        assert(r.size() == 1);
        assert(t.queryPoint(2).empty());
        assert(t.queryPoint(4).empty());
    }

    // Many intervals
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i) t.insert(i * 2, i * 2 + 3);
        auto r = t.queryPoint(10);
        assert(r.size() >= 3);
        std::cout << "All tests passed.\n";
    }
}
