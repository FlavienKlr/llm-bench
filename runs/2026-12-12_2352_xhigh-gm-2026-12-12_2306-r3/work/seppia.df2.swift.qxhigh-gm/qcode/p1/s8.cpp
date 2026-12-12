#include <algorithm>
#include <cassert>
#include <vector>

struct Interval {
    int l, r;
    friend bool operator<(const Interval& a, const Interval& b) {
        return a.l < b.l || (a.l == b.l && a.r < b.r);
    }
    friend bool operator==(const Interval& a, const Interval& b) {
        return a.l == b.l && a.r == b.r;
    }
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxR;
        Node* left;
        Node* right;
        explicit Node(Interval i) : iv(i), maxR(i.r), left(nullptr), right(nullptr) {}
    };
    Node* root_ = nullptr;

    static void pull(Node* n) {
        n->maxR = n->iv.r;
        if (n->left && n->left->maxR > n->maxR) n->maxR = n->left->maxR;
        if (n->right && n->right->maxR > n->maxR) n->maxR = n->right->maxR;
    }

    static Node* insert(Node* t, const Interval& iv) {
        if (!t) return new Node(iv);
        if (iv < t->iv) t->left = insert(t->left, iv);
        else if (t->iv < iv) t->right = insert(t->right, iv);
        pull(t);
        return t;
    }

    static Node* erase(Node* t, const Interval& iv) {
        if (!t) return nullptr;
        if (iv < t->iv) {
            t->left = erase(t->left, iv);
        } else if (t->iv < iv) {
            t->right = erase(t->right, iv);
        } else {
            if (!t->left) { Node* nr = t->right; delete t; return nr; }
            if (!t->right) { Node* nl = t->left; delete t; return nl; }
            Node* s = t->right;
            while (s->left) s = s->left;
            t->iv = s->iv;
            t->right = erase(t->right, s->iv);
        }
        pull(t);
        return t;
    }

    void collect(Node* t, int p, std::vector<Interval>& out) const {
        if (!t || t->maxR < p) return;              // no interval here reaches p
        collect(t->left, p, out);
        if (t->iv.l <= p && p <= t->iv.r) out.push_back(t->iv);
        if (t->iv.l <= p) collect(t->right, p, out);
    }

    static void destroy(Node* t) {
        if (t) { destroy(t->left); destroy(t->right); delete t; }
    }

public:
    ~IntervalTree() { destroy(root_); }
    void insert(const Interval& iv) { root_ = insert(root_, iv); }
    bool erase(const Interval& iv) {                 // true if removed
        Node* before = root_;
        root_ = erase(root_, iv);
        return root_ != before;
    }
    void query(int p, std::vector<Interval>& out) const { collect(root_, p, out); }
    bool empty() const { return root_ == nullptr; }
};

static void check(const IntervalTree& tr, int p, std::vector<Interval> expected) {
    std::vector<Interval> got;
    tr.query(p, got);
    std::sort(got.begin(), got.end());
    std::sort(expected.begin(), expected.end());
    assert(got == expected);
}

int main() {
    // empty tree
    IntervalTree empty;
    assert(empty.empty());
    check(empty, 0, {});
    assert(!empty.erase({1, 2}));

    // basic construction
    IntervalTree tr;
    const Interval A{1, 4}, B{3, 6}, C{8, 10}, D{0, 0}, E{5, 5}, F{-2, -1};
    for (Interval iv : {A, B, C, D, E, F}) tr.insert(iv);
    assert(!tr.empty());

    // overlaps, including touching endpoints (closed intervals)
    check(tr, 3,  {A, B});          // 3 inside [1,4] and [3,6]
    check(tr, 4,  {A, B});          // endpoint: 4 touches [1,4]
    check(tr, 5,  {B, E});          // 5 inside [3,6], and equals [5,5]
    check(tr, 0,  {D});             // point interval [0,0]
    check(tr, -1, {F});             // right endpoint of [-2,-1]
    check(tr, -2, {F});             // left endpoint of [-2,-1]
    check(tr, 7,  {});              // gap: [3,6] ends, [8,10] not started
    check(tr, 100, {});             // beyond everything

    // erase existing intervals
    assert(tr.erase(E));
    check(tr, 5, {B});
    assert(tr.erase(C));
    check(tr, 9, {});

    // erase of a missing interval: no effect
    Interval G{2, 3};
    assert(!tr.erase(G));
    tr.insert(G);
    assert(tr.erase(G));
    check(tr, 2, {A, B, G});        // [2,3] also overlaps point 2

    // maxR maintenance: removing a wide root must not leave stale maxima
    IntervalTree t2;
    t2.insert({0, 100});
    t2.insert({1, 2});
    t2.insert({3, 4});
    assert(t2.erase({0, 100}));
    check(t2, 3, {{3, 4}});
    check(t2, 50, {});              // would falsely match if maxR stayed 100
    assert(t2.erase({3, 4}));
    check(t2, 1, {{1, 2}});
    assert(t2.erase({1, 2}));
    assert(t2.empty());

    return 0;
}
