#include <cassert>
#include <iostream>
#include <vector>
#include <algorithm>

// Interval tree: BST keyed by left endpoint, augmented with max right endpoint.
class IntervalTree {
    struct Node {
        int l, r, maxr;
        Node *left, *right;
        Node(int a, int b) : l(a), r(b), maxr(b), left(nullptr), right(nullptr) {}
    };
    Node *root = nullptr;

    static int maxr(Node* n) { return n ? n->maxr : INT32_MIN; }

    Node* insert(Node* n, int a, int b) {
        if (!n) return new Node(a, b);
        if (a < n->l) n->left = insert(n->left, a, b);
        else          n->right = insert(n->right, a, b);
        n->maxr = std::max({n->maxr, b, maxr(n->left), maxr(n->right)});
        return n;
    }

    Node* erase(Node* n, int a, int b) {
        if (!n) return nullptr;
        if (a < n->l) { n->left = erase(n->left, a, b); }
        else if (a > n->l || b < n->r) { n->right = erase(n->right, a, b); }
        else { // found one copy
            if (!n->left)  { Node* s = n->right; delete n; return s; }
            if (!n->right) { Node* s = n->left;  delete n; return s; }
            Node* s = n->right;
            while (s->left) s = s->left;
            n->l = s->l; n->r = s->r;
            n->right = erase(n->right, s->l, s->r);
        }
        n->maxr = std::max(n->r, std::max(maxr(n->left), maxr(n->right)));
        return n;
    }

    void query(Node* n, int p, std::vector<std::pair<int,int>>& out) const {
        if (!n || maxr(n) < p) return;             // nothing in subtree covers p
        if (n->l > p) return;                      // all remaining keys exceed p
        if (n->r >= p) out.push_back({n->l, n->r});
        query(n->left, p, out);
        query(n->right, p, out);
    }

public:
    ~IntervalTree() { destroy(root); }
    static void destroy(Node* n) { if (n) { destroy(n->left); destroy(n->right); delete n; } }
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int a, int b) { root = insert(root, a, b); }
    bool erase(int a, int b) {
        size_t before = count(root);
        root = erase(root, a, b);
        return count(root) < before;
    }
    // all intervals [l,r] with l <= p <= r (closed intervals, touching counts)
    std::vector<std::pair<int,int>> query(int p) const {
        std::vector<std::pair<int,int>> out;
        query(root, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    bool empty() const { return root == nullptr; }
    static size_t count(Node* n) { return n ? 1 + count(n->left) + count(n->right) : 0; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase(1, 2));
    assert(t.empty());

    t.insert(5, 10);
    t.insert(3, 7);
    t.insert(8, 20);
    t.insert(15, 18);
    t.insert(3, 4);
    assert(!t.empty());

    // Point inside one interval
    auto q = t.query(9);
    assert((q == std::vector<std::pair<int,int>>{{5,10},{8,20}}));

    // Touching endpoint: p == r of [5,10] and p == l of [8,20]
    q = t.query(10);
    assert(q.size() == 2);

    // Point left of everything and right of everything
    assert(t.query(2).empty());
    assert(t.query(21).empty());

    // Overlap region 15..18 covered by [8,20] and [15,18]
    q = t.query(16);
    assert((q == std::vector<std::pair<int,int>>{{8,20},{15,18}}));

    // Erase existing intervals
    assert(t.erase(3, 7));
    assert(t.erase(3, 4));
    assert(!t.erase(3, 4)); // duplicate gone
    q = t.query(6);         // [3,7] removed; only nothing covers 6 now? [5,10] does
    assert((q == std::vector<std::pair<int,int>>{{5,10}}));

    // Erase the rest and verify pruning by maxr still works
    assert(t.erase(5, 10));
    assert(t.erase(8, 20));
    assert(t.erase(15, 18));
    assert(t.empty());
    assert(t.query(16).empty());
    assert(t.query(5).empty());

    // Reuse after erasing everything
    t.insert(1, 1);
    assert((t.query(1) == std::vector<std::pair<int,int>>{{1,1}}));
    assert(t.query(0).empty() && t.query(2).empty());
    assert(t.erase(1, 1));
    assert(t.empty());

    std::cout << "All tests passed.\n";
    return 0;
}
