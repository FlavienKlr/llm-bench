#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <iostream>
#include <random>
#include <tuple>
#include <vector>

// Augmented binary-search-tree interval tree over closed integer intervals.
// Each node caches the largest `hi` of its subtree so point queries can prune
// whole subtrees.  A point p is covered by [lo, hi] iff lo <= p <= hi, so an
// interval that merely touches p at an endpoint counts as overlapping it.
struct IntervalTree {
    struct Interval {
        int lo = 0;
        int hi = 0;
        bool operator<(const Interval& o) const { return std::tie(lo, hi) < std::tie(o.lo, o.hi); }
        bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    };

   private:
    struct Node {
        Interval iv;
        int maxHi;  // largest hi inside this subtree
        int cnt;    // number of stored intervals in this subtree
        Node* left;
        Node* right;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi), cnt(1), left(nullptr), right(nullptr) {}
    };

    Node* root_ = nullptr;

    static int cntOf(const Node* n) { return n ? n->cnt : 0; }
    static int maxOf(const Node* n) { return n ? n->maxHi : INT_MIN; }

    static void pull(Node* n) {
        n->cnt = 1 + cntOf(n->left) + cntOf(n->right);
        n->maxHi = std::max(n->iv.hi, std::max(maxOf(n->left), maxOf(n->right)));
    }

    Node* insertRec(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->left = insertRec(n->left, iv);
        else n->right = insertRec(n->right, iv);  // equal intervals go right
        pull(n);
        return n;
    }

    static Node* minNode(Node* n) { while (n->left) n = n->left; return n; }

    Node* eraseMinRec(Node* n) {
        if (!n->left) { Node* r = n->right; delete n; return r; }
        n->left = eraseMinRec(n->left);
        pull(n);
        return n;
    }

    Node* eraseRec(Node* n, const Interval& iv, bool& found) {
        if (!n) { found = false; return nullptr; }
        if (iv < n->iv) n->left = eraseRec(n->left, iv, found);
        else if (n->iv < iv) n->right = eraseRec(n->right, iv, found);
        else {
            found = true;
            if (!n->left) { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left; delete n; return l; }
            Node* s = minNode(n->right);  // in-order successor takes over this node
            n->iv = s->iv;
            n->right = eraseMinRec(n->right);
        }
        pull(n);
        return n;
    }

    void collectRec(const Node* n, int p, std::vector<Interval>& out) const {
        if (!n || n->maxHi < p) return;  // nothing in this subtree reaches p
        collectRec(n->left, p, out);     // left subtree keys are <= n->iv.lo
        if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
        if (n->iv.lo <= p) collectRec(n->right, p, out);  // right subtree keys are > p
    }

    static void clearRec(Node* n) {
        if (!n) return;
        clearRec(n->left);
        clearRec(n->right);
        delete n;
    }

   public:
    ~IntervalTree() { clearRec(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insertRec(root_, iv); }

    bool erase(const Interval& iv) {  // removes one matching interval
        bool found = false;
        root_ = eraseRec(root_, iv, found);
        return found;
    }

    // Every stored interval [lo, hi] with lo <= p <= hi, sorted by (lo, hi).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collectRec(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    int size() const { return cntOf(root_); }
    bool empty() const { return root_ == nullptr; }
    int maxHi() const { return maxOf(root_); }
};

using Iv = IntervalTree::Interval;

int main() {
    // ---- empty tree ----
    IntervalTree t;
    assert(t.empty() && t.size() == 0 && t.maxHi() == INT_MIN);
    assert(t.query(0).empty() && t.query(-1000).empty() && t.query(1000).empty());
    assert(!t.erase(Iv{3, 7}));  // erasing from an empty tree reports failure

    // ---- overlaps and touching endpoints ----
    const Iv boxes[] = {Iv{1, 5}, Iv{6, 7}, Iv{3, 19}, Iv{12, 12}, Iv{20, 30}};
    for (Iv b : boxes) t.insert(b);
    assert(t.size() == 5 && t.maxHi() == 30);
    assert(t.query(0).empty() && t.query(-1).empty() && t.query(31).empty());
    assert(t.query(1) == std::vector<Iv>({Iv{1, 5}}));                 // p == lo
    assert(t.query(5) == std::vector<Iv>({Iv{1, 5}, Iv{3, 19}}));      // p == hi
    assert(t.query(4) == std::vector<Iv>({Iv{1, 5}, Iv{3, 19}}));      // strict overlap
    assert(t.query(6) == std::vector<Iv>({Iv{3, 19}, Iv{6, 7}}));      // p == lo
    assert(t.query(8) == std::vector<Iv>({Iv{3, 19}}));                // only the wide one
    assert(t.query(12) == std::vector<Iv>({Iv{3, 19}, Iv{12, 12}}));   // degenerate one
    assert(t.query(19) == std::vector<Iv>({Iv{3, 19}}));               // p == hi
    assert(t.query(20) == std::vector<Iv>({Iv{20, 30}}) && t.query(30) == std::vector<Iv>({Iv{20, 30}}));

    // ---- erase ----
    bool ok = t.erase(Iv{6, 7}); assert(ok);
    assert(!t.erase(Iv{6, 7}));  // already removed
    assert(t.size() == 4 && t.query(6) == std::vector<Iv>({Iv{3, 19}}));
    ok = t.erase(Iv{1, 5}); assert(ok);
    assert(t.query(1).empty() && t.query(5) == std::vector<Iv>({Iv{3, 19}}));
    ok = t.erase(Iv{3, 19}); assert(ok && t.maxHi() == 30);  // node with two children
    assert(t.query(4).empty() && t.query(10).empty() && t.query(19).empty());
    assert(t.size() == 2 && t.query(12) == std::vector<Iv>({Iv{12, 12}}));
    assert(t.query(20) == std::vector<Iv>({Iv{20, 30}}));
    ok = t.erase(Iv{12, 12}); assert(ok);
    ok = t.erase(Iv{20, 30}); assert(ok && t.empty() && t.query(25).empty() && t.size() == 0);

    // ---- duplicated intervals ----
    t.insert(Iv{4, 4});
    t.insert(Iv{4, 4});
    t.insert(Iv{4, 9});
    assert(t.size() == 3 && t.query(4) == std::vector<Iv>({Iv{4, 4}, Iv{4, 4}, Iv{4, 9}}));
    ok = t.erase(Iv{4, 4}); assert(ok && t.size() == 2);
    assert(t.query(4) == std::vector<Iv>({Iv{4, 4}, Iv{4, 9}}));
    ok = t.erase(Iv{4, 9}); assert(ok && t.size() == 1 && t.maxHi() == 4);
    ok = t.erase(Iv{4, 4}); assert(ok && t.empty());

    // ---- sorted (degenerate) input ----
    IntervalTree chain;
    for (int i = 0; i < 300; ++i) chain.insert(Iv{i, i});
    assert(chain.size() == 300 && chain.query(-1).empty() && chain.query(300).empty());
    assert(chain.query(0) == std::vector<Iv>({Iv{0, 0}}) && chain.query(299) == std::vector<Iv>({Iv{299, 299}}));

    // ---- randomized cross-check against a brute-force list ----
    std::mt19937 rng(20240517u);
    std::uniform_int_distribution<int> loD(0, 60), lenD(0, 8), coin(0, 1);
    IntervalTree rnd;
    std::vector<Iv> model;
    for (int step = 0; step < 4000; ++step) {
        if (!model.empty() && coin(rng) == 1) {
            std::size_t k = std::uniform_int_distribution<std::size_t>(0, model.size() - 1)(rng);
            ok = rnd.erase(model[k]);
            model.erase(model.begin() + static_cast<std::ptrdiff_t>(k));
        } else {
            int a = loD(rng), b = a + lenD(rng);
            rnd.insert(Iv{a, b});
            model.push_back(Iv{a, b});
        }
        assert(rnd.size() == static_cast<int>(model.size()));
        if (step % 53 == 0) {
            int p = loD(rng) - 2;  // also probe points just outside the range
            std::vector<Iv> want;
            for (const Iv& iv : model) if (iv.lo <= p && p <= iv.hi) want.push_back(iv);
            std::sort(want.begin(), want.end());
            assert(rnd.query(p) == want);
        }
    }
    for (const Iv& iv : model) ok = rnd.erase(iv);
    assert(ok && rnd.empty() && rnd.size() == 0 && rnd.maxHi() == INT_MIN);

    std::cout << "all interval tree tests passed\n";
    return 0;
}
