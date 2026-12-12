#include <cassert>
#include <climits>
#include <cstdio>
#include <cstddef>
#include <algorithm>
#include <utility>
#include <vector>

// Augmented interval tree: a BST keyed by the left endpoint where every node
// caches maxEnd = the largest right endpoint found in its subtree.  That cache
// lets query() prune whole subtrees that cannot possibly reach the point.
struct IntervalTree {
    struct Node {
        int l, r, maxEnd;
        Node *left, *right;
        explicit Node(int a, int b) : l(a), r(b), maxEnd(b), left(nullptr), right(nullptr) {}
    };

    Node *root = nullptr;
    std::size_t count = 0;

    IntervalTree() = default;
    ~IntervalTree() { destroy(root); }
    IntervalTree(const IntervalTree &) = delete;
    IntervalTree &operator=(const IntervalTree &) = delete;

    void insert(int l, int r) { root = insert(root, l, r); }

    // Removes one occurrence of [l, r]; returns false when not stored.
    bool erase(int l, int r) {
        if (!find(root, l, r)) return false;
        root = eraseNode(root, l, r);
        --count;
        return true;
    }

    // Every stored interval [a, b] with a <= p <= b (touching endpoints count).
    std::vector<std::pair<int, int>> query(int p) const {
        std::vector<std::pair<int, int>> out;
        collect(root, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root == nullptr; }
    std::size_t size() const { return count; }
    void clear() { destroy(root); root = nullptr; count = 0; }

private:
    static int maxOf(Node *n) { return n ? n->maxEnd : INT_MIN; }

    static void destroy(Node *n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    static bool find(Node *n, int l, int r) {
        while (n) {
            if (l < n->l) n = n->left;
            else if (l == n->l && r == n->r) return true;
            else n = n->right;
        }
        return false;
    }

    Node *insert(Node *n, int l, int r) {
        if (!n) { ++count; return new Node(l, r); }
        if (l < n->l) n->left = insert(n->left, l, r);
        else n->right = insert(n->right, l, r);      // equal left ends go right
        n->maxEnd = std::max(n->maxEnd, r);
        return n;
    }

    Node *eraseNode(Node *n, int l, int r) {
        if (!n) return nullptr;
        if (l < n->l) n->left = eraseNode(n->left, l, r);
        else if (l == n->l && r == n->r) {
            if (!n->left) { Node *s = n->right; delete n; return s; }
            if (!n->right) { Node *s = n->left; delete n; return s; }
            Node *s = n->right;                       // inorder successor
            while (s->left) s = s->left;
            n->l = s->l;
            n->r = s->r;
            n->right = eraseMin(n->right);
        } else n->right = eraseNode(n->right, l, r);
        n->maxEnd = std::max(n->r, std::max(maxOf(n->left), maxOf(n->right)));
        return n;
    }

    Node *eraseMin(Node *n) {
        if (!n->left) { Node *s = n->right; delete n; return s; }
        n->left = eraseMin(n->left);
        n->maxEnd = std::max(n->r, std::max(maxOf(n->left), maxOf(n->right)));
        return n;
    }

    void collect(Node *n, int p, std::vector<std::pair<int, int>> &out) const {
        if (!n || n->maxEnd < p) return;              // subtree cannot reach p
        if (n->left) collect(n->left, p, out);
        if (n->l <= p) {
            if (p <= n->r) out.push_back({n->l, n->r});
            if (n->right) collect(n->right, p, out);
        }
    }
};

using IV = std::vector<std::pair<int, int>>;

int main() {
    // ---- empty tree ----------------------------------------------------
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(-5).empty());
    assert(t.query(0).empty());
    assert(t.query(1000000).empty());
    assert(!t.erase(1, 5));
    t.clear();
    assert(t.empty());

    // ---- overlaps and touching endpoints --------------------------------
    t.insert(1, 1); t.insert(3, 7); t.insert(5, 10); t.insert(7, 7);
    t.insert(8, 8); t.insert(10, 12); t.insert(12, 20);
    assert(t.size() == 7 && !t.empty());

    assert(t.query(-1) == IV());
    assert((t.query(1) == IV({{1, 1}})));
    assert((t.query(2) == IV()));                                  // in no interval
    assert((t.query(5) == IV({{3, 7}, {5, 10}})));
    assert((t.query(6) == IV({{3, 7}, {5, 10}})));
    assert((t.query(7) == IV({{3, 7}, {5, 10}, {7, 7}})));         // touches at 7
    assert((t.query(8) == IV({{5, 10}, {8, 8}})));
    assert((t.query(10) == IV({{5, 10}, {10, 12}})));              // touches at 10
    assert((t.query(11) == IV({{10, 12}})));
    assert((t.query(12) == IV({{10, 12}, {12, 20}})));             // touches at 12
    assert((t.query(13) == IV({{12, 20}})));
    assert((t.query(21) == IV()));

    // ---- erase ----------------------------------------------------------
    assert(t.erase(8, 8) && t.size() == 6);
    assert((t.query(8) == IV({{5, 10}})));
    assert(t.erase(7, 7));
    assert((t.query(7) == IV({{3, 7}, {5, 10}})));
    assert(!t.erase(7, 7));                                        // already gone
    assert(!t.erase(4, 4));                                        // never existed
    assert((t.query(11) == IV({{10, 12}})));                       // maxima still fine

    assert(t.erase(1, 1) && t.size() == 4);                        // root, one child
    assert((t.query(1) == IV()));
    assert((t.query(3) == IV({{3, 7}})));

    assert(t.erase(3, 7) && t.erase(5, 10));
    assert(t.erase(10, 12) && t.erase(12, 20));
    assert(t.size() == 0 && t.empty());
    assert(t.query(7).empty() && t.query(12).empty());

    // ---- two-child node and duplicates ----------------------------------
    IntervalTree u;
    u.insert(10, 20); u.insert(5, 8); u.insert(15, 25); u.insert(15, 25);
    assert(u.size() == 4);
    assert((u.query(16) == IV({{10, 20}, {15, 25}, {15, 25}})));
    assert(u.erase(10, 20) && u.size() == 3);                      // successor move
    assert((u.query(12) == IV()));
    assert((u.query(16) == IV({{15, 25}, {15, 25}})));
    assert(u.erase(15, 25));
    assert((u.query(16) == IV({{15, 25}})));
    assert((u.query(6) == IV({{5, 8}})));
    assert((u.query(25) == IV({{15, 25}})));
    assert(u.erase(15, 25) && u.size() == 1);
    assert(u.query(30).empty());

    std::printf("all tests passed\n");
    return 0;
}
