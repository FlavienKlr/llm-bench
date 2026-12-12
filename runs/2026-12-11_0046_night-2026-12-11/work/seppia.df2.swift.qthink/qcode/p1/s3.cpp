// Interval tree (closed intervals [lo,hi]) with insert, erase, and point query.
#include <cassert>
#include <climits>
#include <algorithm>
#include <vector>
#include <utility>

namespace it {

struct Node {
    int lo, hi, maxHi;
    Node *l, *r;
    explicit Node(int a, int b) : lo(a), hi(b), maxHi(b), l(nullptr), r(nullptr) {}
};

inline int maxHi(const Node* n) { return n ? n->maxHi : INT_MIN; }
inline void pull(Node* n) {
    if (n) n->maxHi = std::max(n->hi, std::max(maxHi(n->l), maxHi(n->r)));
}

Node* insert(Node* n, int lo, int hi) {
    if (!n) return new Node(lo, hi);
    if (lo < n->lo) n->l = insert(n->l, lo, hi);
    else            n->r = insert(n->r, lo, hi);
    pull(n);
    return n;
}

Node* eraseNode(Node* n, int lo, int hi, bool& found) {
    if (!n) return nullptr;
    if (lo < n->lo) {
        n->l = eraseNode(n->l, lo, hi, found);
    } else if (lo > n->lo || hi != n->hi) {
        n->r = eraseNode(n->r, lo, hi, found);
    } else {
        found = true;
        if (!n->l) { Node* r = n->r; delete n; return r; }
        if (!n->r) { Node* l = n->l; delete n; return l; }
        Node* s = n->r; while (s->l) s = s->l;   // in-order successor
        n->lo = s->lo; n->hi = s->hi;
        n->r = eraseNode(n->r, s->lo, s->hi, found);
    }
    pull(n);
    return n;
}

void collect(Node* n, int p, std::vector<std::pair<int,int>>& out) {
    if (!n || n->lo > p) return;                 // BST prune: whole subtree too far right
    if (maxHi(n->l) >= p) collect(n->l, p, out);
    if (n->hi >= p) out.emplace_back(n->lo, n->hi);  // closed: touching endpoints count
    if (n->r && n->r->lo <= p) collect(n->r, p, out);
}

void destroy(Node* n) { if (!n) return; destroy(n->l); destroy(n->r); delete n; }

struct Tree {
    Node* root = nullptr;
    void insert(int lo, int hi) { root = it::insert(root, lo, hi); }
    bool erase(int lo, int hi) { bool f = false; root = it::eraseNode(root, lo, hi, f); return f; }
    std::vector<std::pair<int,int>> query(int p) const {
        std::vector<std::pair<int,int>> out;
        it::collect(root, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    ~Tree() { it::destroy(root); }
};

} // namespace it

int main() {
    // empty tree
    it::Tree t;
    assert(t.query(0).empty());
    assert(!t.erase(1, 2));
    t.insert(5, 5);
    assert(t.query(5) == std::vector<std::pair<int,int>>({{5, 5}}));
    assert(t.query(4).empty() && t.query(6).empty());

    // build: [1,5] [2,3] [6,9] [8,10] [12,20]
    t.insert(1, 5); t.insert(2, 3); t.insert(6, 9); t.insert(8, 10); t.insert(12, 20);

    assert(t.query(0).empty());
    assert(t.query(4) == std::vector<std::pair<int,int>>({{1,5},{2,3}}));
    assert(t.query(5) == std::vector<std::pair<int,int>>({{1,5}}));      // touching endpoint
    assert(t.query(9) == std::vector<std::pair<int,int>>({{6,9},{8,10}}));
    assert(t.query(11).empty());
    assert(t.query(20) == std::vector<std::pair<int,int>>({{12,20}}));
    assert(t.query(100).empty());

    // erase
    assert(t.erase(2, 3));
    assert(!t.erase(2, 3));
    assert(t.query(4) == std::vector<std::pair<int,int>>({{1,5}}));
    assert(t.erase(6, 9));
    assert(t.query(9) == std::vector<std::pair<int,int>>({{8,10}}));
    assert(t.erase(1, 5));
    assert(t.query(5).empty());
    assert(t.erase(12, 20));
    assert(t.query(15).empty());
    assert(t.erase(8, 10));
    assert(t.query(9).empty());
    assert(t.erase(123, 456));

    // randomized cross-check against brute force
    it::Tree big;
    std::vector<std::pair<int,int>> all;
    unsigned s = 12345u;
    for (int i = 0; i < 200; ++i) {
        s = s * 1103515245u + 12345u;
        int a = static_cast<int>(s % 50);
        s = s * 1103515245u + 12345u;
        int b = a + static_cast<int>(s % 20);
        big.insert(a, b);
        all.push_back({a, b});
    }
    for (int p = -5; p <= 80; ++p) {
        std::vector<std::pair<int,int>> brute;
        for (auto& iv : all) if (iv.first <= p && p <= iv.second) brute.push_back(iv);
        std::sort(brute.begin(), brute.end());
        assert(big.query(p) == brute);
    }
    for (size_t i = 0; i < all.size(); i += 7) assert(big.erase(all[i].first, all[i].second));

    return 0;
}
