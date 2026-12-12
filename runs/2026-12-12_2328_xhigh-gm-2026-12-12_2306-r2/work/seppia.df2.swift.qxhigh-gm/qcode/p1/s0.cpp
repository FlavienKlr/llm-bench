#include <cassert>
#include <algorithm>
#include <climits>
#include <utility>
#include <vector>

struct IntervalTree {
    struct Node {
        int l, r, maxr;
        Node *left = nullptr, *right = nullptr;
        Node(int l_, int r_) : l(l_), r(r_), maxr(r_) {}
    };
    Node *root = nullptr;
    int sz = 0;

    ~IntervalTree() { destroy(root); }
    bool empty() const { return root == nullptr; }

    void insert(int l, int r) {
        assert(l <= r);
        root = insertRec(root, l, r);
    }
    bool erase(int l, int r) {
        bool erased = false;
        root = eraseRec(root, l, r, erased);
        if (erased) --sz;
        return erased;
    }
    std::vector<std::pair<int, int>> query(int p) const {
        std::vector<std::pair<int, int>> out;
        queryRec(root, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

private:
    static int maxr(const Node *n) { return n ? n->maxr : INT_MIN; }

    Node *insertRec(Node *n, int l, int r) {
        if (!n) { ++sz; return new Node(l, r); }
        if (std::make_pair(l, r) < std::make_pair(n->l, n->r)) n->left = insertRec(n->left, l, r);
        else n->right = insertRec(n->right, l, r);
        n->maxr = std::max({n->r, maxr(n->left), maxr(n->right)});
        return n;
    }

    Node *eraseRec(Node *n, int l, int r, bool &erased) {
        if (!n) return nullptr;
        if (std::make_pair(l, r) < std::make_pair(n->l, n->r)) n->left = eraseRec(n->left, l, r, erased);
        else if (std::make_pair(n->l, n->r) < std::make_pair(l, r)) n->right = eraseRec(n->right, l, r, erased);
        else {
            erased = true;
            if (!n->left) { Node *nr = n->right; delete n; return nr; }
            if (!n->right) { Node *nl = n->left; delete n; return nl; }
            Node *s = n->right;
            while (s->left) s = s->left;
            n->l = s->l; n->r = s->r;
            n->right = eraseRec(n->right, s->l, s->r, erased);
        }
        n->maxr = std::max({n->r, maxr(n->left), maxr(n->right)});
        return n;
    }

    void queryRec(const Node *n, int p, std::vector<std::pair<int, int>> &out) const {
        if (!n || n->l > p || n->maxr < p) return;
        queryRec(n->left, p, out);
        if (n->l <= p && n->r >= p) out.emplace_back(n->l, n->r);
        queryRec(n->right, p, out);
    }

    void destroy(Node *n) {
        if (!n) return;
        destroy(n->left); destroy(n->right); delete n;
    }
};

int main() {
    using P = std::pair<int, int>;
    IntervalTree t;

    // Empty tree.
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase(1, 2));

    t.insert(5, 10); t.insert(1, 1); t.insert(3, 8);
    t.insert(7, 20); t.insert(10, 10); t.insert(3, 4);

    // Overlaps.
    assert((t.query(4) == std::vector<P>{{3, 4}, {3, 8}}));
    assert((t.query(10) == std::vector<P>{{5, 10}, {7, 20}, {10, 10}}));
    assert((t.query(15) == std::vector<P>{{7, 20}}));
    assert(t.query(0).empty());
    assert(t.query(21).empty());

    // Touching endpoints (inclusive).
    assert((t.query(1) == std::vector<P>{{1, 1}}));
    assert((t.query(3) == std::vector<P>{{3, 4}, {3, 8}}));
    assert((t.query(8) == std::vector<P>{{3, 8}, {7, 20}}));

    // Erase existing, missing, and interior nodes (augmentation fix-up).
    assert(t.erase(3, 8));
    assert((t.query(8) == std::vector<P>{{7, 20}}));
    assert(!t.erase(3, 8));
    assert(t.erase(5, 10));                       // node with two children
    assert((t.query(10) == std::vector<P>{{7, 20}, {10, 10}}));
    assert(t.erase(1, 1));                       // leaf
    assert(t.query(1).empty());

    // Duplicates: erase removes one copy only.
    t.insert(3, 4); t.insert(3, 4);
    assert(t.query(4).size() == 3);
    assert(t.erase(3, 4));
    assert(t.query(4).size() == 2);

    // Emptying restores the empty state.
    while (!t.empty()) {
        P iv = t.query(0).empty() ? P{} : P{}; (void)iv;
        t.erase(3, 4); t.erase(7, 20); t.erase(10, 10);
    }
    assert(t.empty());
    assert(t.query(0).empty());
    return 0;
}
