#include <algorithm>
#include <cassert>
#include <climits>
#include <utility>
#include <vector>

// Augmented BST interval tree: ordered by left endpoint, each node caches the
// maximum right endpoint of its subtree (used to prune point queries).
class IntervalTree {
public:
    using Iv = std::pair<int, int>;  // closed interval [l, r]

    struct Node {
        int l = 0, r = 0, mx = 0;
        Node *c[2] = {nullptr, nullptr};
    };

    IntervalTree() = default;
    ~IntervalTree() { clear(); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    void insert(int l, int r) {
        assert(l <= r);
        root_ = insertRec(root_, l, r);
    }

    bool erase(int l, int r) {
        assert(l <= r);
        return eraseRec(root_, l, r);
    }

    // All stored intervals [l, r] with l <= p <= r (endpoints count).
    std::vector<Iv> query(int p) const {
        std::vector<Iv> out;
        collectRec(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    void clear() {
        freeRec(root_);
        root_ = nullptr;
        size_ = 0;
    }

private:
    Node *root_ = nullptr;
    std::size_t size_ = 0;

    static int mxOf(const Node *n) { return n ? n->mx : INT_MIN; }

    static void fix(Node *n) {
        if (n) n->mx = std::max(n->r, std::max(mxOf(n->c[0]), mxOf(n->c[1])));
    }

    static void freeRec(Node *x) {
        if (!x) return;
        freeRec(x->c[0]);
        freeRec(x->c[1]);
        delete x;
    }

    Node *insertRec(Node *x, int l, int r) {
        if (!x) {
            ++size_;
            return new Node{l, r, r};
        }
        if (l < x->l) x->c[0] = insertRec(x->c[0], l, r);
        else x->c[1] = insertRec(x->c[1], l, r);  // duplicates go right
        fix(x);
        return x;
    }

    bool eraseRec(Node *&x, int l, int r) {
        if (!x) return false;
        if (l < x->l) {
            if (eraseRec(x->c[0], l, r)) fix(x);
            return true;
        }
        if (l == x->l && r == x->r) {
            Node *dead = x;
            if (!x->c[0]) x = x->c[1];
            else if (!x->c[1]) x = x->c[0];
            else {
                Node *s = x->c[1];
                while (s->c[0]) s = s->c[0];   // in-order successor
                x->l = s->l;
                x->r = s->r;
                eraseRec(x->c[1], s->l, s->r);  // always succeeds
            }
            delete dead;
            --size_;
            if (x) fix(x);
            return true;
        }
        if (eraseRec(x->c[1], l, r)) fix(x);
        return true;
    }

    void collectRec(const Node *x, int p, std::vector<Iv> &out) const {
        if (!x || x->mx < p) return;  // whole subtree lies left of p
        collectRec(x->c[0], p, out);
        if (x->l <= p && x->r >= p) out.push_back({x->l, x->r});
        collectRec(x->c[1], p, out);
    }
};

int main() {
    IntervalTree t;

    // Empty tree.
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty());
    assert(!t.erase(1, 2));

    t.insert(1, 5);
    t.insert(3, 4);
    t.insert(6, 9);
    t.insert(10, 12);
    assert(t.size() == 4 && !t.empty());

    // Plain misses.
    assert(t.query(0).empty());
    assert(t.query(-7).empty());
    assert(t.query(13).empty());

    // Touching endpoints (inclusive) and interiors.
    assert(t.query(1) == std::vector<IntervalTree::Iv>{{1, 5}});
    assert(t.query(5) == std::vector<IntervalTree::Iv>{{1, 5}});
    assert(t.query(4) == std::vector<IntervalTree::Iv>{{1, 5}, {3, 4}});
    assert(t.query(6) == std::vector<IntervalTree::Iv>{{6, 9}});
    assert(t.query(12) == std::vector<IntervalTree::Iv>{{10, 12}});
    assert(t.query(2) == std::vector<IntervalTree::Iv>{{1, 5}, {3, 4}});

    // Erase existing / missing, then re-query.
    assert(t.erase(3, 4));
    assert(t.size() == 3);
    assert(!t.erase(3, 4));
    assert(t.query(4) == std::vector<IntervalTree::Iv>{{1, 5}});

    // Duplicates and a leaf erase.
    t.insert(2, 3);
    t.insert(2, 3);
    t.insert(-4, -1);
    assert(t.size() == 6);
    assert(t.query(-4) == std::vector<IntervalTree::Iv>{{-4, -1}});
    assert(t.query(-1) == std::vector<IntervalTree::Iv>{{-4, -1}});
    assert(t.query(-5).empty());
    assert(t.query(2) == std::vector<IntervalTree::Iv>{{1, 5}, {2, 3}, {2, 3}});

    assert(t.erase(2, 3));
    assert(t.query(2) == std::vector<IntervalTree::Iv>{{1, 5}, {2, 3}});
    assert(t.erase(-4, -1));
    assert(t.query(-2).empty());
    assert(t.erase(10, 12));

    // Drain everything, including root replacements.
    assert(t.erase(6, 9));
    assert(t.erase(2, 3));
    assert(t.erase(1, 5));
    assert(t.empty());
    assert(t.query(1).empty());
    assert(!t.erase(1, 5));

    // Reuse after clear.
    t.clear();
    t.insert(0, 0);
    assert(t.query(0) == std::vector<IntervalTree::Iv>{{0, 0}});
    assert(t.query(1).empty());

    return 0;
}
