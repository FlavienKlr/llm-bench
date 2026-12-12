#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

// Interval tree: each node stores an interval [l, r] and the maximum right
// endpoint of its subtree, allowing point-overlap queries.
class IntervalTree {
public:
    struct Node {
        int l, r, maxR;
        std::unique_ptr<Node> left, right;
        Node(int a, int b) : l(a), r(b), maxR(b) {}
    };

    void insert(int l, int r) { root_ = ins(std::move(root_), l, r); }

    bool erase(int l, int r) {
        bool found = eraseRec(root_, l, r);
        if (found) update(root_.get());
        return found;
    }

    // Returns all intervals [a,b] with a <= p <= b (touching endpoints count).
    std::vector<std::pair<int, int>> query(int p) const {
        std::vector<std::pair<int, int>> out;
        queryRec(root_.get(), p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root_ == nullptr; }

private:
    std::unique_ptr<Node> root_;

    static void update(Node* n) {
        if (!n) return;
        n->maxR = n->r;
        if (n->left) n->maxR = std::max(n->maxR, n->left->maxR);
        if (n->right) n->maxR = std::max(n->maxR, n->right->maxR);
    }

    static std::unique_ptr<Node> ins(std::unique_ptr<Node> n, int l, int r) {
        if (!n) return std::make_unique<Node>(l, r);
        if (l < n->l) n->left = ins(std::move(n->left), l, r);
        else n->right = ins(std::move(n->right), l, r);
        update(n.get());
        return n;
    }

    static bool eraseRec(std::unique_ptr<Node>& cur, int l, int r) {
        if (!cur) return false;
        bool found;
        if (l < cur->l) {
            found = eraseRec(cur->left, l, r);
        } else if (l > cur->l || r != cur->r) {
            found = eraseRec(cur->right, l, r);
        } else {
            std::unique_ptr<Node> L = std::move(cur->left), R = std::move(cur->right);
            if (!L) cur = std::move(R);
            else if (!R) cur = std::move(L);
            else {
                Node* m = R.get();
                while (m->left) m = m->left.get();
                cur->l = m->l;
                cur->r = m->r;
                eraseRec(cur->right, cur->l, cur->r);
            }
            found = true;
        }
        if (found) update(cur.get());
        return found;
    }

    static void queryRec(const Node* n, int p, std::vector<std::pair<int, int>>& out) {
        if (!n || n->maxR < p) return;              // no interval here can reach p
        if (n->l > p) { queryRec(n->left.get(), p, out); return; }
        if (n->r >= p) out.push_back({n->l, n->r});
        queryRec(n->left.get(), p, out);
        queryRec(n->right.get(), p, out);
    }
};

int main() {
    IntervalTree t;

    // Empty tree.
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase(1, 5));

    t.insert(5, 10);
    t.insert(1, 6);
    t.insert(15, 20);
    t.insert(6, 6);
    t.insert(3, 19);
    assert(!t.empty());

    // Overlaps and touching endpoints.
    assert(t.query(6).size() == 4);   // (1,6) (3,19) (5,10) (6,6)
    assert(t.query(7).size() == 2);   // (3,19) (5,10)
    assert(t.query(1) == std::vector<std::pair<int,int>>{{1,6},{3,19}});
    assert(t.query(20).size() == 2);  // (3,19) (15,20)
    assert(t.query(21).empty());
    assert(t.query(0).empty());

    // Erase.
    assert(t.erase(5, 10));
    assert(t.query(7).size() == 1);
    assert(t.query(10).size() == 1);  // (3,19)
    assert(!t.erase(5, 10));          // already gone

    assert(t.erase(3, 19));
    assert(t.erase(1, 6));
    assert(t.erase(6, 6));
    assert(t.erase(15, 20));
    assert(t.empty());
    assert(t.query(6).empty());

    // Duplicates.
    t.insert(2, 2);
    t.insert(2, 2);
    assert(t.query(2).size() == 2);
    assert(t.erase(2, 2));
    assert(t.query(2).size() == 1);

    std::cout << "All tests passed\n";
    return 0;
}
