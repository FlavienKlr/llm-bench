#include <cassert>
#include <algorithm>
#include <iostream>
#include <memory>
#include <stack>
#include <vector>

// Interval tree: each node stores [lo, hi] and maxHi of its subtree.
// Supports insert, erase, and queryPoint (all intervals containing p).
class IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node* left = nullptr;
        Node* right = nullptr;
        Node(int l, int h) : lo(l), hi(h), maxHi(h) {}
    };
    Node* root = nullptr;
    std::stack<Node*> toFree;

    static int mh(Node* n) { return n ? n->maxHi : INT32_MIN; }

    Node* insert(Node* n, int lo, int hi) {
        if (!n) { n = new Node(lo, hi); toFree.push(n); return n; }
        if (lo <= n->lo) { n->left = insert(n->left, lo, hi); }
        else             { n->right = insert(n->right, lo, hi); }
        n->maxHi = std::max(n->maxHi, hi);
        return n;
    }

    // find node with smallest key >= lo, unlink-and-splice it out
    Node* erase(Node*& n, int lo) {
        if (!n) return nullptr;
        if (lo <= n->lo) {
            if (n->lo == lo && !n->left) {
                Node* dead = n;
                n = n->right;
                dead->left = dead->right = nullptr;
                return dead;
            }
            if (Node* d = erase(n->left, lo)) {
                Node* m = n->left;
                while (m->right) m = m->right;      // in-order predecessor
                n->lo = m->lo; n->hi = m->hi;
                erase(n->left, n->lo);
                return d;
            }
            return nullptr;
        }
        if (n->right && n->right->lo == lo) {
            Node* dead = n->right;
            n->right = dead->right;
            dead->left = dead->right = nullptr;
            return dead;
        }
        return erase(n->right, lo);
    }

    void collect(Node* n, int p, std::vector<std::pair<int,int>>& out) const {
        if (!n || n->maxHi < p) return;
        collect(n->left, p, out);
        if (n->lo <= p) out.emplace_back(n->lo, n->hi);
        if (n->lo < p) collect(n->right, p, out);  // else subtree los all >= p > ... need not
    }

public:
    ~IntervalTree() { while (!toFree.empty()) { delete toFree.top(); toFree.pop(); } }

    void insert(int lo, int hi) { root = insert(root, lo, hi); }

    void erase(int lo, int hi) {
        std::unique_ptr<Node> d(erase(root, lo));
        if (d && d->hi != hi) { /* duplicate lo,hi pairs may erase either copy */ }
        if (d) toFree.erase(std::remove(toFree.begin(), toFree.end(), d.get()), toFree.end());
    }

    std::vector<std::pair<int,int>> queryPoint(int p) const {
        std::vector<std::pair<int,int>> out;
        collect(root, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(t.queryPoint(5).empty());

    t.insert(1, 10);
    t.insert(5, 7);
    t.insert(8, 20);
    t.insert(15, 16);
    t.insert(30, 40);
    assert(!t.empty());

    // Overlaps a point strictly inside
    {
        auto v = t.queryPoint(9);
        assert(v.size() == 2);
        assert((v[0] == std::make_pair(1, 10) && v[1] == std::make_pair(8, 20)));
    }
    // Touching endpoints count as overlap: [5,7] at p=5 and p=7
    assert((t.queryPoint(5) == std::vector<std::pair<int,int>>{{1,10},{5,7}}));
    assert((t.queryPoint(7) == std::vector<std::pair<int,int>>{{1,10},{5,7},{8,20}}));
    // Point beyond all intervals
    assert(t.queryPoint(100).empty());
    // Point before all intervals
    assert(t.queryPoint(0).empty());
    // Point covered by exactly one interval
    assert((t.queryPoint(35) == std::vector<std::pair<int,int>>{{30,40}}));

    // Erase removes exactly the target interval
    t.erase(5, 7);
    assert(t.queryPoint(5).size() == 1);          // [1,10] only
    assert((t.queryPoint(5) == std::vector<std::pair<int,int>>{{1,10}}));
    // Other intervals intact
    assert((t.queryPoint(15) == std::vector<std::pair<int,int>>{{1,10},{8,20},{15,16}}));

    // Erase interior node forces structural fix (in-order predecessor splice)
    t.erase(8, 20);
    assert((t.queryPoint(9) == std::vector<std::pair<int,int>>{{1,10}}));
    assert((t.queryPoint(15) == std::vector<std::pair<int,int>>{{1,10},{15,16}}));

    // Erase the maxHi-carrying root
    t.erase(1, 10);
    assert((t.queryPoint(1) .empty()));
    assert((t.queryPoint(16) == std::vector<std::pair<int,int>>{{15,16}}));

    // Empty after erasing everything
    t.erase(15, 16);
    t.erase(30, 40);
    assert(t.empty());
    assert(t.queryPoint(35).empty());
    // Reuse after full deletion
    t.insert(0, 0);
    assert((t.queryPoint(0) == std::vector<std::pair<int,int>>{{0,0}}));

    std::cout << "all tests passed\n";
    return 0;
}
