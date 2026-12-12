#include <cassert>
#include <utility>
#include <vector>
#include <algorithm>
using namespace std;

// Interval tree: BST keyed by (left, right), augmented with max right endpoint.
struct IntervalTree {
    struct Node {
        int l, r, maxR;
        Node *le, *ri;
        Node(int a, int b) : l(a), r(b), maxR(b), le(nullptr), ri(nullptr) {}
    };
    Node* root = nullptr;

    static int calcMaxR(Node* n) {
        int m = n->r;
        if (n->le) m = max(m, n->le->maxR);
        if (n->ri) m = max(m, n->ri->maxR);
        return m;
    }

    Node* ins(Node* n, int l, int r) {
        if (!n) return new Node(l, r);
        if (make_pair(l, r) < make_pair(n->l, n->r)) n->le = ins(n->le, l, r);
        else n->ri = ins(n->ri, l, r);
        n->maxR = calcMaxR(n);
        return n;
    }

    Node* del(Node* n, int l, int r) {
        if (!n) return nullptr;
        if (l < n->l) n->le = del(n->le, l, r);
        else if (l > n->l) n->ri = del(n->ri, l, r);
        else if (r == n->r) {                      // found
            if (!n->le) { Node* s = n->ri; delete n; return s; }
            if (!n->ri) { Node* s = n->le; delete n; return s; }
            Node* s = n->ri;
            while (s->le) s = s->le;
            n->l = s->l; n->r = s->r;
            n->ri = del(n->ri, s->l, s->r);
        }
        n->maxR = calcMaxR(n);
        return n;
    }

    void collect(Node* n, int p, vector<pair<int,int>>& out) const {
        if (!n || n->maxR < p) return;
        if (n->le && n->le->maxR >= p) collect(n->le, p, out);
        if (n->l <= p && p <= n->r) out.push_back({n->l, n->r});
        if (n->l <= p) collect(n->ri, p, out);
    }

public:
    void insert(int l, int r) { root = ins(root, l, r); }
    void erase(int l, int r)  { root = del(root, l, r); }
    // all intervals [a,b] with a <= p <= b, sorted by (a,b)
    vector<pair<int,int>> query(int p) const {
        vector<pair<int,int>> out;
        collect(root, p, out);
        return out;
    }
    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    t.erase(3, 7);                 // no-op on empty tree
    assert(t.empty());

    // Basic overlaps and touching endpoints
    t.insert(1, 5);
    t.insert(3, 9);
    t.insert(10, 12);
    t.insert(15, 18);
    t.insert(5, 7);                // touches (1,5) at 5 and (3,9) at 7

    auto q = t.query(4);
    assert(q == vector<pair<int,int>>({{1,5},{3,9}}));
    q = t.query(7);
    assert(q == vector<pair<int,int>>({{3,9},{5,7}}));   // touching endpoints count
    assert(t.query(5) == vector<pair<int,int>>({{1,5},{3,9},{5,7}}));
    assert(t.query(0).empty());                          // before all intervals
    assert(t.query(13).empty());                         // gap between intervals
    assert(t.query(18) == vector<pair<int,int>>({{15,18}}));

    // Erase
    t.erase(3, 9);
    assert(t.query(4) == vector<pair<int,int>>({{1,5}}));
    assert(t.query(7) == vector<pair<int,int>>({{5,7}}));
    t.erase(2, 2);                 // erase non-existent: no-op
    assert(t.query(4) == vector<pair<int,int>>({{1,5}}));
    t.erase(1, 5);
    assert(t.query(4).empty());
    t.erase(15, 18);
    t.erase(10, 12);
    assert(t.query(18) == vector<pair<int,int>>({{5,7}}));
    t.erase(5, 7);
    assert(t.empty());

    // Duplicates and point-intervals
    t.insert(4, 4);
    t.insert(4, 4);
    t.insert(2, 6);
    assert(t.query(4) == vector<pair<int,int>>({{2,6},{4,4},{4,4}}));
    t.erase(4, 4);
    assert(t.query(4) == vector<pair<int,int>>({{2,6},{4,4}}));
    assert(t.query(2) == vector<pair<int,int>>({{2,6},{4,4}}));
    assert(t.query(6) == vector<pair<int,int>>({{2,6},{4,4}}));

    return 0;
}
