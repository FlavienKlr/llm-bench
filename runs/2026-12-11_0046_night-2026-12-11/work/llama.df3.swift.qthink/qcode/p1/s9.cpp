#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int l{}, r{};
    bool operator<(const Interval& o) const {
        return l != o.l ? l < o.l : r < o.r;
    }
    bool operator==(const Interval& o) const { return l == o.l && r == o.r; }
};

struct Node {
    Interval iv;
    int mx{};               // max right endpoint in this subtree
    Node* l{};
    Node* r{};
    explicit Node(Interval i) : iv(i), mx(i.r) {}
};

class IntervalTree {
public:
    void insert(Interval iv) { root_ = insert(root_, iv); }

    bool erase(const Interval& iv) {
        bool found = false;
        root_ = erase(root_, iv, found);
        return found;
    }

    // All intervals [l,r] with l <= x <= r (touching endpoints count).
    std::vector<Interval> query(int x) const {
        std::vector<Interval> out;
        collect(root_, x, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }

    void clear() {
        destroy(root_);
        root_ = nullptr;
    }

    ~IntervalTree() { clear(); }

private:
    Node* root_{};

    static int mxOf(Node* n) {
        int m = n ? n->iv.r : INT32_MIN;
        if (n && n->r) m = std::max(m, n->r->mx);
        return m;
    }

    static void pull(Node* n) {
        if (n) n->mx = std::max(n->iv.r, mxOf(n->l) == INT32_MIN ? n->iv.r : std::max(n->iv.r, n->r ? n->r->mx : n->iv.r));
    }

    static int subMax(Node* n) {
        if (!n) return INT32_MIN;
        int m = n->iv.r;
        if (n->l) m = std::max(m, n->l->mx);
        if (n->r) m = std::max(m, n->r->mx);
        return m;
    }

    static Node* insert(Node* t, Interval iv) {
        if (!t) return new Node(iv);
        if (iv < t->iv) t->l = insert(t->l, iv);
        else t->r = insert(t->r, iv);
        t->mx = subMax(t);
        return t;
    }

    static Node* minNode(Node* t) { while (t->l) t = t->l; return t; }

    static Node* erase(Node* t, const Interval& iv, bool& found) {
        if (!t) return nullptr;
        if (iv < t->iv) {
            t->l = erase(t->l, iv, found);
        } else if (t->iv < iv) {
            t->r = erase(t->r, iv, found);
        } else {  // found
            found = true;
            if (!t->l) { Node* nx = t->r; delete t; return nx; }
            if (!t->r) { Node* nx = t->l; delete t; return nx; }
            Node* succ = minNode(t->r);
            t->iv = succ->iv;
            t->r = erase(t->r, succ->iv, found);
        }
        t->mx = subMax(t);
        return t;
    }

    static void collect(const Node* t, int x, std::vector<Interval>& out) {
        if (!t || t->mx < x) return;             // subtree entirely left of x
        collect(t->l, x, out);
        if (t->iv.l <= x && x <= t->iv.r) out.push_back(t->iv);
        if (t->iv.l > x) return;                 // all in right subtree start after x
        collect(t->r, x, out);
    }

    static void destroy(Node* t) {
        if (!t) return;
        destroy(t->l);
        destroy(t->r);
        delete t;
    }
};

int main() {
    IntervalTree t;

    // empty tree
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase({1, 2}));
    assert(t.empty());

    t.insert({1, 5});
    t.insert({2, 4});
    t.insert({6, 8});
    t.insert({10, 12});
    assert(!t.empty());

    // interior overlaps
    {
        auto q = t.query(3);
        std::sort(q.begin(), q.end());
        assert(q.size() == 2);
        assert((q[0] == Interval{1, 5} && q[1] == Interval{2, 4}));
    }
    // exact endpoint hits
    {
        auto q = t.query(1);
        assert(q.size() == 1 && q[0] == Interval{1, 5});
        auto q2 = t.query(12);
        assert(q2.size() == 1 && q2[0] == Interval{10, 12});
    }
    // touching endpoints: 5 hits [1,5]; 9 hits nothing; 6 hits [6,8]
    assert(t.query(5).size() == 1);
    assert(t.query(9).empty());
    {
        auto q = t.query(6);
        assert(q.size() == 1 && q[0] == Interval{6, 8});
    }

    // erase existing
    assert(t.erase({2, 4}));
    {
        auto q = t.query(3);
        assert(q.size() == 1 && q[0] == Interval{1, 5});
    }
    // erase nonexistent
    assert(!t.erase({2, 4}));
    assert(!t.erase({7, 7}));
    // prune max pointers correctly after erase
    assert(t.erase({1, 5}));
    assert(t.query(3).empty());

    // empty again
    assert(t.erase({6, 8}));
    assert(t.erase({10, 12}));
    assert(t.empty());
    assert(t.query(0).empty());

    std::cout << "All tests passed\n";
    return 0;
}
