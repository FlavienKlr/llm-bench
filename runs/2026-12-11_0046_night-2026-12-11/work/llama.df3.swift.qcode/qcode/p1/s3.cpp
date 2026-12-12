#include <algorithm>
#include <cassert>
#include <vector>
using namespace std;

class IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node *l, *r;
        Node(int lo, int hi)
            : lo(lo), hi(hi), maxHi(hi), l(nullptr), r(nullptr) {}
    };

    Node* insert(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (lo <= n->lo) {
            n->r = insert(n->r, lo, hi);
        } else {
            n->l = insert(n->l, lo, hi);
        }
        if (hi > n->maxHi) n->maxHi = hi;
        return n;
    }

    Node* minNode(Node* n) const {
        while (n->l) n = n->l;
        return n;
    }

    Node* erase(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        if (lo < n->lo) {
            n->l = erase(n->l, lo, hi);
        } else if (lo > n->lo || hi < n->hi) {
            n->r = erase(n->r, lo, hi);
        } else {
            // found node to erase
            if (!n->l) {
                Node* r = n->r;
                delete n;
                return r;
            }
            if (!n->r) {
                Node* l = n->l;
                delete n;
                return l;
            }
            Node* succ = minNode(n->r);
            n->lo = succ->lo;
            n->hi = succ->hi;
            n->r = erase(n->r, succ->lo, succ->hi);
        }
        if (!n) return nullptr;
        n->maxHi = n->hi;
        if (n->l && n->l->maxHi > n->maxHi) n->maxHi = n->l->maxHi;
        if (n->r && n->r->maxHi > n->maxHi) n->maxHi = n->r->maxHi;
        return n;
    }

    void query(Node* n, int pt, vector<pair<int,int>>& out) const {
        if (!n) return;
        if (n->lo <= pt && pt <= n->hi)
            out.push_back({n->lo, n->hi});
        if (n->l && n->l->lo <= pt)
            query(n->l, pt, out);
        if (n->r && n->maxHi >= pt)
            query(n->r, pt, out);
    }

    void delTree(Node* n) {
        if (!n) return;
        delTree(n->l);
        delTree(n->r);
        delete n;
    }

    Node* root;

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { delTree(root); }

    void insert(int lo, int hi) { root = insert(root, lo, hi); }

    bool eraseInterval(int lo, int hi) {
        // check existence via query first
        Node* n = root;
        while (n) {
            if (n->lo == lo && n->hi == hi) break;
            if (n->l && n->l->lo <= lo) n = n->l;
            else n = n->r;
        }
        if (!n) return false;
        root = erase(root, lo, hi);
        return true;
    }

    vector<pair<int,int>> queryPoint(int pt) const {
        vector<pair<int,int>> out;
        query(root, pt, out);
        sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.queryPoint(0).empty());
    assert(!t.eraseInterval(1, 5));

    // Basic inserts
    t.insert(15, 20);
    t.insert(10, 30);
    t.insert(17, 19);
    t.insert(5, 20);
    t.insert(12, 15);
    t.insert(30, 40);
    assert(!t.empty());

    // Query at point 18: should match [15,20],[10,30],[17,19],[5,20]
    {
        auto res = t.queryPoint(18);
        assert(res.size() == 4);
    }

    // Query at point 10: [10,30],[5,20],[12,15]? no 12>10, so [10,30],[5,20]
    {
        auto res = t.queryPoint(10);
        assert(res.size() == 2);
        assert(res[0] == make_pair(5, 20));
        assert(res[1] == make_pair(10, 30));
    }

    // Touching endpoints: point 20 touches [15,20] and [5,20]
    {
        auto res = t.queryPoint(20);
        // [15,20],[10,30],[5,20],[30,40]? no 30>20. 
        // [15,20]: lo<=20 && 20<=hi yes
        // [10,30]: yes
        // [5,20]: yes
        assert(res.size() == 3);
    }

    // Point 30: touches [10,30] and [30,40]
    {
        auto res = t.queryPoint(30);
        assert(res.size() == 2);
    }

    // Point 35: only [30,40]
    {
        auto res = t.queryPoint(35);
        assert(res.size() == 1);
        assert(res[0] == make_pair(30, 40));
    }

    // Point outside: 50 -> nothing
    {
        auto res = t.queryPoint(50);
        assert(res.empty());
    }

    // Erase [15,20], then query at 18 should lose it
    assert(t.eraseInterval(15, 20));
    {
        auto res = t.queryPoint(18);
        assert(res.size() == 3); // lost [15,20]
    }

    // Erase non-existent
    assert(!t.eraseInterval(15, 20));

    // Erase [10,30]
    assert(t.eraseInterval(10, 30));
    {
        auto res = t.queryPoint(18);
        // remaining with 18: [17,19],[5,20]
        assert(res.size() == 2);
    }

    // After erases, point 25: [5,20] no, [30,40] no -> empty
    {
        auto res = t.queryPoint(25);
        assert(res.empty());
    }

    // Empty the tree
    t.eraseInterval(17, 19);
    t.eraseInterval(5, 20);
    t.eraseInterval(30, 40);
    assert(t.empty());

    // Reuse after emptying
    t.insert(1, 100);
    {
        auto res = t.queryPoint(50);
        assert(res.size() == 1);
    }

    return 0;
}
