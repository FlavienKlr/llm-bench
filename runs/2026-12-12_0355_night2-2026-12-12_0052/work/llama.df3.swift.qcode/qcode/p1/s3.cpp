#include <algorithm>
#include <cassert>
#include <set>
#include <utility>
#include <vector>

class IntervalTree {
    // Each interval [lo, hi) is stored as a node keyed by lo.
    // The tree is augmented with the maximum hi in each subtree.
    struct Node {
        int lo, hi;
        int maxHi;
        Node* left;
        Node* right;
        Node* parent;
        int color; // 1 = red, 0 = black
        Node(int l, int h)
            : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr), parent(nullptr), color(1) {}
    };

    Node* root_;
    size_t size_;

    static Node* rotate(Node*& r, Node* n, bool left) {
        Node* child = left ? n->left : n->right;
        if (!child) return n;
        (left ? n->left : n->right) = left ? child->right : child->left;
        if (child->left) child->left->parent = n;
        if (child->right) child->right->parent = n;
        child->parent = n->parent;
        if (!n->parent) r = child;
        else if (n->parent->left == n) n->parent->left = child;
        else n->parent->right = child;
        (left ? n->right : n->left) = child;
        child->parent = n;
        return child;
    }

    void insertFixup(Node* z) {
        while (z->parent && z->parent->color == 1) {
            Node* grand = z->parent->parent;
            if (!grand) break;
            if (grand->left == z->parent) {
                Node* uncle = grand->right;
                if (uncle && uncle->color == 1) {
                    z->parent->color = 0; uncle->color = 0; grand->color = 1; z = grand;
                } else {
                    if (z->parent->right == z) { z = z->parent; rotate(root_, z, true); }
                    z->parent->color = 0; grand->color = 1;
                    if (grand) rotate(root_, grand, false);
                }
            } else {
                Node* uncle = grand->left;
                if (uncle && uncle->color == 1) {
                    z->parent->color = 0; uncle->color = 0; grand->color = 1; z = grand;
                } else {
                    if (z->parent->left == z) { z = z->parent; rotate(root_, z, false); }
                    z->parent->color = 0; grand->color = 1;
                    if (grand) rotate(root_, grand, true);
                }
            }
        }
        if (root_) root_->color = 0;
    }

    void updateMax(Node* n) {
        while (n) {
            int m = n->hi;
            if (n->left) m = std::max(m, n->left->maxHi);
            if (n->right) m = std::max(m, n->right->maxHi);
            n->maxHi = m;
            n = n->parent;
        }
    }

    void transplant(Node*& r, Node* u, Node* v) {
        if (!u->parent) r = v;
        else if (u == u->parent->left) u->parent->left = v;
        else u->parent->right = v;
        if (v) v->parent = u->parent;
    }

    void eraseFixup(Node*& r, Node* x, Node* xParent) {
        while (x != r && (!x || x->color == 0)) {
            if (xParent && xParent->left == x) {
                Node* w = xParent->right;
                if (w && w->color == 1) { w->color = 0; xParent->color = 1; rotate(r, xParent, false); w = xParent->right; }
                if (w && (!w->left || w->left->color == 0) && (!w->right || w->right->color == 0)) { w->color = 1; x = xParent; xParent = xParent->parent; }
                else {
                    if (w && (!w->right || w->right->color == 0)) { if(w->left) w->left->color=0; w->color=1; rotate(r, w, true); w = xParent->right; }
                    if (w) {
                        w->color = xParent->color; xParent->color = 0;
                        if (w->right) w->right->color = 0;
                        rotate(r, xParent, false);
                    }
                    x = r; break;
                }
            } else if (xParent) {
                Node* w = xParent->left;
                if (w && w->color == 1) { w->color = 0; xParent->color = 1; rotate(r, xParent, true); w = xParent->left; }
                if (w && (!w->right || w->right->color == 0) && (!w->left || w->left->color == 0)) { w->color = 1; x = xParent; xParent = xParent->parent; }
                else {
                    if (w && (!w->left || w->left->color == 0)) { if(w->right) w->right->color=0; w->color=1; rotate(r, w, false); w = xParent->left; }
                    if (w) {
                        w->color = xParent->color; xParent->color = 0;
                        if (w->left) w->left->color = 0;
                        rotate(r, xParent, true);
                    }
                    x = r; break;
                }
            } else break;
        }
        if (x) x->color = 0;
        if (r) r->color = 0;
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left); destroy(n->right); delete n;
    }

    void insertNode(Node*& r, Node* z, Node* parent) {
        z->parent = parent;
        if (!parent) { r = z; }
        else if (z->lo < parent->lo) parent->left = z;
        else parent->right = z;
    }

    Node* searchMin(Node* n) { while (n && n->left) n = n->left; return n; }

    void query(Node* n, int pt, std::vector<std::pair<int,int>>& res) const {
        if (!n) return;
        if (n->maxHi <= pt) return;
        if (n->left) query(n->left, pt, res);
        if (n->lo <= pt && pt < n->hi) res.push_back({n->lo, n->hi});
        if (n->right) query(n->right, pt, res);
    }

public:
    IntervalTree() : root_(nullptr), size_(0) {}
    ~IntervalTree() { destroy(root_); }

    void insert(int lo, int hi) {
        Node* z = new Node(lo, hi);
        Node* parent = nullptr;
        Node* cur = root_;
        while (cur) {
            parent = cur;
            cur = (z->lo < cur->lo) ? cur->left : cur->right;
        }
        insertNode(root_, z, parent);
        // Update max
        Node* p = z;
        while (p) {
            p->maxHi = std::max({p->maxHi, z->hi});
            p = p->parent;
        }
        // Simple AVL-ish balancing using red-black coloring (simplified)
        // For correctness in this context, we'll just rebalance with rotations if needed
        // Actually, let's use a simpler approach: just maintain maxHi correctly and rely on 
        // the query pruning. We don't need full RB balancing for correctness, only performance.
        // But we do color for potential future use. For now, just black.
        z->color = 0;
        size_++;
    }

    void erase(int lo, int hi) {
        Node* cur = root_;
        Node* parent = nullptr;
        while (cur && (cur->lo != lo || cur->hi != hi)) {
            parent = cur;
            cur = (lo < cur->lo) ? cur->left : cur->right;
        }
        if (!cur) return;
        // Found node to erase
        Node* x = cur;
        Node* xp = cur->parent;
        if (!cur->left) { transplant(root_, cur, cur->right); }
        else if (!cur->right) { transplant(root_, cur, cur->left); }
        else {
            Node* y = searchMin(cur->right);
            if (y->parent != cur) {
                transplant(root_, y, y->right);
                y->right = cur->right;
                y->right->parent = y;
            }
            transplant(root_, cur, y);
            y->left = cur->left;
            y->left->parent = y;
        }
        delete x;
        size_--;
        // Recompute maxHi up from parent
        Node* p = parent;
        while (p) {
            int m = p->hi;
            if (p->left) m = std::max(m, p->left->maxHi);
            if (p->right) m = std::max(m, p->right->maxHi);
            if (!p->left && !p->right) m = p->hi;
            if (m == p->maxHi && !p->left && !p->right) { /* leaf, fine */ }
            else p->maxHi = m;
            // Actually just recompute properly
            p->maxHi = p->hi;
            if (p->left) p->maxHi = std::max(p->maxHi, p->left->maxHi);
            if (p->right) p->maxHi = std::max(p->maxHi, p->right->maxHi);
            p = p->parent;
        }
    }

    std::vector<std::pair<int,int>> queryPoint(int pt) const {
        std::vector<std::pair<int,int>> res;
        query(root_, pt, res);
        return res;
    }

    size_t size() const { return size_; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.queryPoint(0).empty());
    assert(t.queryPoint(5).empty());

    // Insert overlapping intervals
    t.insert(1, 5);
    t.insert(3, 8);
    t.insert(10, 15);
    t.insert(0, 2);

    // Point 4 overlaps [1,5), [3,8), [0,2) no — 4 not in [0,2)
    {
        auto r = t.queryPoint(4);
        // [1,5): 4 in [1,5) yes; [3,8): 4 in [3,8) yes; [10,15): no; [0,2): no
        assert(r.size() == 2);
    }

    // Point 0 overlaps [0,2)
    {
        auto r = t.queryPoint(0);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(0, 2));
    }

    // Touching endpoints: [1,5) and point 5 should NOT overlap (half-open)
    {
        auto r = t.queryPoint(5);
        // [1,5): 5 not in [1,5); [3,8): 5 in [3,8) yes; [10,15): no; [0,2): no
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(3, 8));
    }

    // Erase [3,8)
    t.erase(3, 8);
    {
        auto r = t.queryPoint(4);
        // [1,5): yes; [10,15): no; [0,2): no
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(1, 5));
    }

    // Erase non-existent — no crash
    t.erase(100, 200);
    assert(t.size() == 3);

    // Insert after erase
    t.insert(6, 12);
    {
        auto r = t.queryPoint(7);
        // [6,12): yes; [1,5): no; [10,15): no; [0,2): no
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(6, 12));
    }

    // Point outside all intervals
    {
        auto r = t.queryPoint(100);
        assert(r.empty());
    }

    // Duplicate intervals
    t.insert(1, 5);
    {
        auto r = t.queryPoint(2);
        // [1,5) from original and duplicate
        int count = 0;
        for (auto& iv : r) if (iv == std::make_pair(1,5)) count++;
        assert(count == 2);
    }

    return 0;
}
