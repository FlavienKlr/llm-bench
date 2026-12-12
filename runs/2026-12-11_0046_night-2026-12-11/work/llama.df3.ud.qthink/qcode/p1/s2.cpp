#include <cassert>
#include <algorithm>
#include <vector>

using namespace std;

struct Interval {
    long long start, end;
};

// Augmented interval tree (BST keyed by start, each node stores the
// maximum 'end' in its subtree). Querying a point p prunes any subtree
// whose max end is < p, then collects every interval with start <= p <= end.
class IntervalTree {
    struct Node {
        Interval iv;
        long long maxEnd;                 // max end among this subtree
        Node* left;
        Node* right;
        explicit Node(const Interval& i)
            : iv(i), maxEnd(i.end), left(nullptr), right(nullptr) {}
    };
    Node* root = nullptr;

    void insertRec(Node*& x, const Interval& iv) {
        if (!x) { x = new Node(iv); return; }
        if (x->iv.start < iv.start) insertRec(x->right, iv);
        else insertRec(x->left, iv);       // equal start -> left (stable)
        x->maxEnd = max(x->maxEnd, iv.end);
    }

    Node* eraseRec(Node* x, const Interval& iv, bool& removed) {
        if (!x) return nullptr;
        if (iv.start < x->iv.start) {
            x->left = eraseRec(x->left, iv, removed);
        } else if (x->iv.start < iv.start) {
            x->right = eraseRec(x->right, iv, removed);
        } else {                           // this node matches iv
            removed = true;
            if (!x->left)  { Node* r = x->right; delete x; return r; }
            if (!x->right) { Node* l = x->left;  delete x; return l; }
            Node* s = x->right;            // in-order successor splice
            while (s->left) s = s->left;
            x->iv = s->iv;
            x->right = eraseRec(x->right, s->iv, removed);
        }
        x->maxEnd = x->iv.end;
        if (x->left)  x->maxEnd = max(x->maxEnd, x->left->maxEnd);
        if (x->right) x->maxEnd = max(x->maxEnd, x->right->maxEnd);
        return x;
    }

    void queryRec(Node* x, long long p, vector<Interval>& out) const {
        if (!x || x->maxEnd < p) return;   // prune
        queryRec(x->left, p, out);
        if (x->iv.start <= p && p <= x->iv.end) out.push_back(x->iv);
        if (x->iv.start <= p) queryRec(x->right, p, out);
    }

    void destroy(Node* x) {
        if (!x) return;
        destroy(x->left);
        destroy(x->right);
        delete x;
    }

public:
    ~IntervalTree() { destroy(root); }

    void insert(long long s, long long e) { insertRec(root, Interval{s, e}); }

    bool erase(long long s, long long e) {
        bool removed = false;
        root = eraseRec(root, Interval{s, e}, removed);
        return removed;
    }

    // All intervals [a,b] with a <= p <= b.
    vector<Interval> query(long long p) const {
        vector<Interval> out;
        queryRec(root, p, out);
        return out;
    }
};

static vector<Interval> byStart(vector<Interval> v) {
    sort(v.begin(), v.end(),
         [](const Interval& a, const Interval& b) { return a.start < b.start; });
    return v;
}

int main() {
    // ---- empty tree ----
    {
        IntervalTree t;
        assert(t.query(0).empty());
        assert(t.query(-5).empty());
        assert(!t.erase(1, 2));            // erase from empty tree
    }

    IntervalTree t;
    t.insert(1, 5);
    t.insert(2, 3);
    t.insert(6, 9);
    t.insert(8, 10);
    t.insert(12, 15);
    t.insert(0, 1);

    // ---- overlaps ----
    {
        auto r = byStart(t.query(3));      // [1,5] and [2,3]
        assert(r.size() == 2);
        assert(r[0].start == 1 && r[0].end == 5);
        assert(r[1].start == 2 && r[1].end == 3);
    }
    // ---- touching endpoints ----
    {
        auto r = byStart(t.query(5));      // p == end of [1,5]
        assert(r.size() == 1 && r[0].start == 1 && r[0].end == 5);
    }
    {
        auto r = byStart(t.query(6));      // p == start of [6,9]
        assert(r.size() == 1 && r[0].start == 6 && r[0].end == 9);
    }
    {
        auto r = byStart(t.query(1));      // [0,1] end==1 and [1,5] start==1
        assert(r.size() == 2);
        assert(r[0].start == 0 && r[0].end == 1);
        assert(r[1].start == 1 && r[1].end == 5);
    }
    {
        auto r = byStart(t.query(15));     // p == end of [12,15]
        assert(r.size() == 1 && r[0].start == 12 && r[0].end == 15);
    }
    // ---- no overlap ----
    assert(t.query(100).empty());
    assert(t.query(-1000).empty());

    // ---- erase ----
    assert(t.erase(2, 3));
    {
        auto r = byStart(t.query(3));      // [2,3] gone
        assert(r.size() == 1 && r[0].start == 1 && r[0].end == 5);
    }
    assert(!t.erase(50, 60));              // missing interval

    assert(t.erase(1, 5));                 // root removal -> successor splice
    {
        auto r = byStart(t.query(1));      // [0,1] still covers 1
        assert(r.size() == 1 && r[0].start == 0 && r[0].end == 1);
    }
    assert(t.query(5).empty());
    {
        auto r = byStart(t.query(10));     // [8,10]
        assert(r.size() == 1 && r[0].start == 8 && r[0].end == 10);
    }
    {
        auto r = byStart(t.query(13));     // [12,15]
        assert(r.size() == 1 && r[0].start == 12 && r[0].end == 15);
    }

    return 0;
}
