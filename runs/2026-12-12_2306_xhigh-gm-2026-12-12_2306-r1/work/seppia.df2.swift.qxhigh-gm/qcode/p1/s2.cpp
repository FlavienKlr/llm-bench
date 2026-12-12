// Interval tree: a BST keyed by the low endpoint, augmented with the maximum
// high endpoint stored in each subtree.  Supports insert, erase and
// "all intervals containing a point" queries in O(log n + k) time.
#include <algorithm>
#include <cassert>
#include <limits>
#include <random>
#include <utility>
#include <vector>

struct IntervalTree {
  private:
    struct Node {
        int low, high, maxHigh;
        Node *left, *right;
        Node(int l, int h) : low(l), high(h), maxHigh(h), left(nullptr), right(nullptr) {}
    };
    using Iv = std::pair<int, int>;
    static constexpr int NEG = std::numeric_limits<int>::lowest();

    Node *root = nullptr;

    static int mx(const Node *n) { return n ? n->maxHigh : NEG; }
    static void refresh(Node *n) { n->maxHigh = std::max({n->high, mx(n->left), mx(n->right)}); }
    static void destroy(Node *n) {
        if (n) { destroy(n->left); destroy(n->right); delete n; }
    }
    static int count(const Node *n) { return n ? 1 + count(n->left) + count(n->right) : 0; }

    static Node *insertRec(Node *n, int low, int high) {
        if (!n) return new Node(low, high);
        if (low < n->low) n->left = insertRec(n->left, low, high);
        else n->right = insertRec(n->right, low, high);  // duplicates go right
        refresh(n);
        return n;
    }

    static Node *eraseRec(Node *n, int low, int high, bool &removed) {
        if (!n) return nullptr;
        if (!removed && n->low == low && n->high == high) {
            if (!n->left)  { Node *r = n->right; n->right = nullptr; delete n; return r; }
            if (!n->right) { Node *l = n->left;  n->left  = nullptr; delete n; return l; }
            Node *s = n->right;                 // successor = leftmost of right subtree
            while (s->left) s = s->left;
            n->low = s->low; n->high = s->high; // transplant its key, then delete it
            n->right = eraseRec(n->right, s->low, s->high, removed);
            refresh(n);
            return n;
        }
        if (low < n->low) n->left = eraseRec(n->left, low, high, removed);
        else n->right = eraseRec(n->right, low, high, removed);
        refresh(n);
        return n;
    }

    static void queryRec(const Node *n, int point, std::vector<Iv> &out) {
        if (!n) return;
        if (mx(n->left) >= point) queryRec(n->left, point, out);
        if (n->low <= point && n->high >= point) out.push_back({n->low, n->high});
        if (n->low <= point) queryRec(n->right, point, out);  // else no right key <= point
    }

  public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree &) = delete;
    IntervalTree &operator=(const IntervalTree &) = delete;
    ~IntervalTree() { destroy(root); }

    void insert(int low, int high) { assert(low <= high); root = insertRec(root, low, high); }
    bool erase(int low, int high) {
        bool removed = false;
        root = eraseRec(root, low, high, removed);
        return removed;
    }
    std::vector<Iv> query(int point) const {
        std::vector<Iv> out;
        queryRec(root, point, out);
        return out;
    }
    bool empty() const { return root == nullptr; }
    int size() const { return count(root); }
};

static bool has(const std::vector<std::pair<int, int>> &v, int lo, int hi) {
    return std::find(v.begin(), v.end(), std::make_pair(lo, hi)) != v.end();
}

int main() {
    IntervalTree t;                       // --- empty tree ---
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty() && t.query(-1000000).empty());
    assert(!t.erase(1, 2));

    t.insert(-5, -1); t.insert(1, 3);     // --- overlaps / touching endpoints ---
    t.insert(3, 5);  t.insert(10, 12);
    assert(t.size() == 4);
    auto q = t.query(3);                  // endpoint shared by two intervals
    assert(q.size() == 2 && has(q, 1, 3) && has(q, 3, 5));
    q = t.query(1);  assert(q.size() == 1 && has(q, 1, 3));    // closed low end
    q = t.query(-1); assert(q.size() == 1 && has(q, -5, -1));  // closed high end
    assert(t.query(0).empty() && t.query(13).empty() && t.query(-6).empty());
    q = t.query(12); assert(q.size() == 1 && has(q, 10, 12));

    assert(!t.erase(2, 2));              // --- erase ---
    assert(t.erase(3, 5) && !t.erase(3, 5));
    assert(t.size() == 3);
    q = t.query(3); assert(q.size() == 1 && has(q, 1, 3));
    assert(t.query(4).empty());
    assert(t.erase(-5, -1) && t.size() == 2);
    assert(t.query(-5).empty() && t.query(-1).empty());

    t.insert(2, 2); t.insert(2, 2);      // --- duplicates ---
    assert(t.size() == 4 && t.query(2).size() == 2);
    assert(t.erase(2, 2) && t.size() == 3 && t.query(2).size() == 1);
    assert(t.erase(2, 2) && !t.erase(2, 2) && t.size() == 2);

    {                                    // --- maxHigh refresh after erase ---
        IntervalTree u;
        u.insert(0, 0); u.insert(0, 10);
        assert(u.query(5).size() == 1 && u.erase(0, 10));
        assert(u.query(5).empty());      // a stale maxHigh would still report a hit
        q = u.query(0); assert(q.size() == 1 && has(q, 0, 0));
    }
    {                                    // --- erase of node with two children ---
        IntervalTree v;
        for (auto iv : {std::pair<int,int>{5,7}, {3,9}, {4,5}, {6,6}, {8,8}})
            v.insert(iv.first, iv.second);
        assert(v.query(6).size() == 3);
        assert(v.erase(3, 9));
        q = v.query(6); assert(q.size() == 2 && has(q, 5, 7) && has(q, 6, 6));
        q = v.query(8); assert(q.size() == 1 && has(q, 8, 8));
        assert(v.query(9).empty() && v.size() == 4);
    }

    std::mt19937 rng(20240607u);         // --- randomized brute-force check ---
    for (int trial = 0; trial < 60; ++trial) {
        IntervalTree r;
        std::vector<std::pair<int, int>> ref;
        for (int step = 0; step < 60; ++step) {
            int a = static_cast<int>(rng() % 15) - 2;
            int b = a + static_cast<int>(rng() % 5);
            auto it = std::find(ref.begin(), ref.end(), std::make_pair(a, b));
            if (rng() % 3 == 0 && it != ref.end()) { assert(r.erase(a, b)); ref.erase(it); }
            else { r.insert(a, b); ref.push_back({a, b}); }
            assert(r.size() == static_cast<int>(ref.size()));
        }
        for (int p = -3; p <= 21; ++p) {
            std::vector<std::pair<int, int>> expected;
            for (const auto &iv : ref) if (iv.first <= p && p <= iv.second) expected.push_back(iv);
            auto got = r.query(p);
            std::sort(expected.begin(), expected.end());
            std::sort(got.begin(), got.end());
            assert(expected == got);
        }
    }
    return 0;
}
