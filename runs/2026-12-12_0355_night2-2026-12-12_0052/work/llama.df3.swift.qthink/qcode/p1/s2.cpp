#include <algorithm>
#include <cassert>
#include <utility>
#include <vector>
using P = std::pair<int,int>;

struct IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node *l = nullptr, *r = nullptr;
        Node(int a, int b) : lo(a), hi(b), maxHi(b) {}
    };
    Node* root = nullptr;

    static void upd(Node* n) {
        n->maxHi = n->hi;
        if (n->l) n->maxHi = std::max(n->maxHi, n->l->maxHi);
        if (n->r) n->maxHi = std::max(n->maxHi, n->r->maxHi);
    }
    Node* ins(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (P(lo, hi) < P(n->lo, n->hi)) n->l = ins(n->l, lo, hi);
        else n->r = ins(n->r, lo, hi);
        upd(n);
        return n;
    }
    Node* ersMin(Node* n) {                 // delete leftmost node
        if (!n->l) { Node* r = n->r; delete n; return r; }
        n->l = ersMin(n->l); upd(n); return n;
    }
    Node* ers(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        if (P(lo, hi) < P(n->lo, n->hi))      n->l = ers(n->l, lo, hi);
        else if (P(n->lo, n->hi) < P(lo, hi)) n->r = ers(n->r, lo, hi);
        else {
            if (!n->l) { Node* r = n->r; delete n; return r; }
            if (!n->r) { Node* l = n->l; delete n; return l; }
            Node* s = n->r; while (s->l) s = s->l;   // in-order successor
            n->lo = s->lo; n->hi = s->hi;
            n->r = ersMin(n->r);
        }
        upd(n);
        return n;
    }
    void insert(int lo, int hi) { root = ins(root, lo, hi); }
    void erase(int lo, int hi)  { root = ers(root, lo, hi); }

    void collect(Node* n, int p, std::vector<P>& out) const {
        if (!n || n->maxHi < p) return;
        collect(n->l, p, out);
        if (n->lo <= p && p <= n->hi) out.push_back({n->lo, n->hi});
        collect(n->r, p, out);
    }
    std::vector<P> query(int p) const {
        std::vector<P> out;
        collect(root, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    ~IntervalTree() {
        std::vector<Node*> st;
        if (root) st.push_back(root);
        while (!st.empty()) {
            Node* n = st.back(); st.pop_back();
            if (n->l) st.push_back(n->l);
            if (n->r) st.push_back(n->r);
            delete n;
        }
    }
};

int main() {
    IntervalTree t;

    // empty tree
    assert(t.query(0).empty());
    assert(t.query(-5).empty());

    t.insert(1, 5);
    t.insert(6, 8);
    t.insert(2, 10);
    t.insert(15, 20);

    // plain overlap / non-overlap
    assert(t.query(0).empty());                       // before all intervals
    assert((t.query(5) == std::vector<P>({ {1,5}, {2,10} })));
    assert((t.query(9) == std::vector<P>({ {2,10} })));
    assert(t.query(14).empty());                      // gap before [15,20]

    // touching endpoints are inclusive
    assert((t.query(1) == std::vector<P>({ {1,5}, {2,10} })));
    assert((t.query(8) == std::vector<P>({ {2,10}, {6,8} })));

    // erase a leaf-ish interval
    t.erase(2, 10);
    assert((t.query(3) == std::vector<P>({ {1,5} })));
    assert(t.query(9).empty());
    assert((t.query(7) == std::vector<P>({ {6,8} })));

    // erase a node with two children (tests augmentation upkeep)
    t.insert(3, 4);
    t.insert(7, 30);
    t.insert(12, 13);
    assert((t.query(12) == std::vector<P>({ {7,30}, {12,13} })));
    t.erase(7, 30);                                   // internal node
    assert(t.query(12) == std::vector<P>({ {12,13} }));
    assert(t.query(20) == std::vector<P>({ {15,20} }));

    // erase everything -> empty again
    t.erase(1, 5); t.erase(3, 4); t.erase(6, 8);
    t.erase(12, 13); t.erase(15, 20);
    for (int p = -3; p <= 40; ++p) assert(t.query(p).empty());

    return 0;
}
