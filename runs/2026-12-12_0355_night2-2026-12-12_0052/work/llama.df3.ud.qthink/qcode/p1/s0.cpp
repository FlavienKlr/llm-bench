#include <algorithm>
#include <cassert>
#include <limits>
#include <utility>
#include <vector>

using LL = long long;

struct Node {
    LL low, high, maxHigh;
    Node *left, *right;
    explicit Node(LL l, LL r) : low(l), high(r), maxHigh(r), left(nullptr), right(nullptr) {}
};

class IntervalTree {
public:
    // Closed interval [low, high]; returns false if it already exists.
    bool insert(LL low, LL high) {
        assert(low <= high);
        inserted_ = false;
        root_ = ins(root_, low, high);
        return inserted_;
    }

    bool erase(LL low, LL high) {
        removed_ = false;
        root_ = eraseNode(root_, low, high);
        return removed_;
    }

    bool contains(LL low, LL high) const { return find(root_, low, high) != nullptr; }

    // All intervals overlapping the point p (touching endpoints count).
    std::vector<std::pair<LL, LL>> query(LL p) const {
        std::vector<std::pair<LL, LL>> out;
        collect(root_, p, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }

private:
    static LL maxHigh(const Node* n) {
        return n ? n->maxHigh : std::numeric_limits<LL>::min();
    }
    static bool keyLess(LL a1, LL a2, LL b1, LL b2) {
        return a1 < b1 || (a1 == b1 && a2 < b2);
    }

    Node* ins(Node* x, LL low, LL high) {
        if (!x) { inserted_ = true; return new Node(low, high); }
        if (keyLess(low, high, x->low, x->high)) x->left = ins(x->left, low, high);
        else if (keyLess(x->low, x->high, low, high)) x->right = ins(x->right, low, high);
        else return x;  // duplicate: not inserted
        x->maxHigh = std::max(x->high, std::max(maxHigh(x->left), maxHigh(x->right)));
        return x;
    }

    const Node* find(const Node* x, LL low, LL high) const {
        while (x) {
            if (!keyLess(low, high, x->low, x->high) && !keyLess(x->low, x->high, low, high))
                return x;
            x = keyLess(low, high, x->low, x->high) ? x->left : x->right;
        }
        return nullptr;
    }

    Node* eraseMin(Node* x) {  // removes smallest node of subtree
        if (!x->left) { Node* r = x->right; delete x; return r; }
        x->left = eraseMin(x->left);
        x->maxHigh = std::max(x->high, std::max(maxHigh(x->left), maxHigh(x->right)));
        return x;
    }

    Node* eraseNode(Node* x, LL low, LL high) {
        if (!x) return nullptr;
        if (keyLess(low, high, x->low, x->high)) {
            x->left = eraseNode(x->left, low, high);
        } else if (keyLess(x->low, x->high, low, high)) {
            x->right = eraseNode(x->right, low, high);
        } else {
            removed_ = true;
            if (!x->left) { Node* r = x->right; delete x; return r; }
            if (!x->right) { Node* l = x->left; delete x; return l; }
            Node* s = x->right;               // in-order successor
            while (s->left) s = s->left;
            x->low = s->low; x->high = s->high;
            x->right = eraseMin(x->right);
        }
        x->maxHigh = std::max(x->high, std::max(maxHigh(x->left), maxHigh(x->right)));
        return x;
    }

    void collect(const Node* x, LL p, std::vector<std::pair<LL, LL>>& out) const {
        if (!x || x->maxHigh < p) return;
        collect(x->left, p, out);
        if (x->low <= p && p <= x->high) out.push_back({x->low, x->high});
        if (p >= x->low) collect(x->right, p, out);  // right subtree keys all > p otherwise
    }

    Node* root_ = nullptr;
    bool inserted_ = false;
    bool removed_ = false;
};

static void checkAllOverlap(const std::vector<std::pair<LL, LL>>& v, LL p) {
    for (const auto& iv : v) assert(iv.first <= p && p <= iv.second);
}

int main() {
    IntervalTree t;

    // Empty tree.
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.contains(1, 2));
    assert(!t.erase(1, 2));  // erase from empty is a no-op

    // Overlapping / touching / non-touching queries.
    assert(t.insert(5, 10));
    assert(t.insert(1, 3));
    assert(t.insert(6, 8));
    assert(t.insert(10, 10));
    assert(t.insert(-20, 21));
    assert(!t.insert(5, 10));  // duplicate rejected
    assert(t.contains(5, 10) && !t.contains(5, 9));
    assert(t.insert(0, 100));  // extra interval touching the big one

    auto v = t.query(7);
    checkAllOverlap(v, 7);
    assert(v.size() == 3);  // [-20,21], [0,100], [6,8]

    v = t.query(1);  // touches low endpoint of [1,3]
    checkAllOverlap(v, 1);
    assert(v.size() == 2);

    v = t.query(10);  // touches high endpoint of [5,10] and low of [10,10]
    checkAllOverlap(v, 10);
    assert(v.size() == 3);

    v = t.query(21);  // touches high endpoint of [-20,21]
    checkAllOverlap(v, 21);
    assert(v.size() == 1);

    assert(t.query(4).size() == 1);   // only the huge interval
    assert(t.query(22).empty());      // past every endpoint
    assert(t.query(-21).empty());     // before every endpoint

    // Erase: success, duplicate erase, and query updates.
    assert(t.erase(5, 10));
    assert(!t.erase(5, 10));
    assert(!t.contains(5, 10));
    assert(!t.erase(1, 4));  // nonexistent
    v = t.query(7);
    checkAllOverlap(v, 7);
    assert(v.size() == 2);  // [-20,21], [6,8]

    // Erase deep nodes (two-child and one-child cases).
    assert(t.erase(6, 8));
    assert(t.erase(-20, 21));
    assert(t.contains(0, 100) && t.contains(1, 3) && t.contains(10, 10));
    v = t.query(7);
    assert(v.size() == 0);  // nothing left covers 7

    // Empty the tree completely; queries stay correct.
    assert(t.erase(0, 100));
    assert(t.erase(1, 3));
    assert(t.erase(10, 10));
    assert(t.empty());
    assert(t.query(0).empty() && t.query(100).empty());
    assert(!t.contains(50, 60));

    // Rebuild after full teardown.
    assert(t.insert(3, 4));
    assert(t.query(3).size() == 1 && t.query(4).size() == 1 && t.query(5).empty());

    return 0;
}
