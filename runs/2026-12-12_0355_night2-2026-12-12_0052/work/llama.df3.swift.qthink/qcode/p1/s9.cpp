#include <cassert>
#include <algorithm>
#include <memory>
#include <vector>
#include <tuple>

// Interval tree: augmented BST keyed by left endpoint, storing max right
// endpoint in each subtree. Intervals are closed [l, r]; a point p overlaps
// iff l <= p <= r (touching endpoints count as overlap).
class IntervalTree {
    struct Node {
        int l, r, maxR;
        std::shared_ptr<Node> left, right;
        Node(int ll, int rr) : l(ll), r(rr), maxR(rr) {}
    };
    std::shared_ptr<Node> root_;

    static int mx(int a, int b) { return a > b ? a : b; }

    std::shared_ptr<Node> insertRec(std::shared_ptr<Node> n, int l, int r) {
        if (!n) return std::make_shared<Node>(l, r);
        if (std::tie(l, r) < std::tie(n->l, n->r)) n->left = insertRec(n->left, l, r);
        else if (r > n->r || (r == n->r && l < n->l)) n->left = insertRec(n->left, l, r);
        else n->right = insertRec(n->right, l, r);
        n->maxR = mx(n->r, mx(n->left ? n->left->maxR : INT32_MIN,
                         n->right ? n->right->maxR : INT32_MIN));
        return n;
    }

    std::shared_ptr<Node> findMin(std::shared_ptr<Node> n) const {
        while (n && n->left) n = n->left;
        return n;
    }

    bool eraseRec(std::shared_ptr<Node>& n, int l, int r) {
        if (!n) return false;
        if (std::tie(l, r) < std::tie(n->l, n->r) ||
            (r == n->r && l < n->l)) return eraseRec(n->left, l, r);
        if (r > n->r || (r == n->r && l > n->l)) return eraseRec(n->right, l, r);
        // Found a node with (l, r) at n: replace with inorder successor.
        auto s = findMin(n->right);
        n->l = s->l; n->r = s->r;
        return eraseRec(n->right, s->l, s->r);
    }

    void queryRec(const Node* n, int p, std::vector<std::pair<int,int>>& out) const {
        while (n) {
            if (n->l > p) { n = n->left.get(); continue; } // everything right too big
            if (n->r >= p) out.push_back({n->l, n->r});
            if (n->left && n->left->maxR >= p) queryRec(n->left.get(), p, out);
            n = n->right.get();
        }
    }

public:
    void insert(int l, int r) { assert(l <= r); root_ = insertRec(root_, l, r); }

    bool erase(int l, int r) { assert(l <= r); return eraseRec(root_, l, r); }

    std::vector<std::pair<int,int>> query(int p) const {
        std::vector<std::pair<int,int>> out;
        queryRec(root_.get(), p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return !root_; }
};

static bool contains(const std::vector<std::pair<int,int>>& v, int l, int r) {
    return std::find(v.begin(), v.end(), std::make_pair(l, r)) != v.end();
}

int main() {
    IntervalTree t;

    // Empty tree.
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase(1, 2));

    // Basic overlaps.
    t.insert(1, 5);
    t.insert(3, 4);
    t.insert(10, 15);
    t.insert(10, 12);
    assert(!t.empty());

    auto q = t.query(2);
    assert(q.size() == 1 && contains(q, 1, 5));

    q = t.query(4);
    assert(q.size() == 2 && contains(q, 1, 5) && contains(q, 3, 4));

    q = t.query(11);
    assert(q.size() == 2 && contains(q, 10, 15) && contains(q, 10, 12));

    // Touching endpoints (closed intervals).
    q = t.query(5);  // right endpoint of [1,5]
    assert(q.size() == 1 && contains(q, 1, 5));
    q = t.query(1);  // left endpoint of [1,5]
    assert(q.size() == 1 && contains(q, 1, 5));
    q = t.query(15); // right endpoint of [10,15]
    assert(q.size() == 1 && contains(q, 10, 15));

    // Just outside every interval.
    assert(t.query(0).empty());
    assert(t.query(6).empty());
    assert(t.query(9).empty());
    assert(t.query(16).empty());

    // Erase by value; duplicates kept distinct.
    assert(t.erase(10, 12));
    assert(!t.erase(10, 12)); // gone
    q = t.query(11);
    assert(q.size() == 1 && contains(q, 10, 15));

    assert(t.erase(1, 5));
    q = t.query(2);
    assert(q.empty());
    q = t.query(3);
    assert(q.empty());
    assert(t.erase(10, 15));
    assert(t.empty());
    assert(t.query(12).empty());
    assert(!t.erase(1, 5));

    // Reuse after emptying.
    t.insert(7, 7);
    assert(t.query(7).size() == 1);
    assert(t.query(6).empty());

    return 0;
}
