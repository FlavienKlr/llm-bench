#include <cassert>
#include <algorithm>
#include <vector>
#include <climits>

struct Interval {
    int lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        Node* left;
        Node* right;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };

    static int maxHi(Node* n) { return n ? n->maxHi : INT_MIN; }

    void update(Node* n) {
        if (n)
            n->maxHi = std::max(n->iv.hi, std::max(maxHi(n->left), maxHi(n->right)));
    }

    Node* insertRec(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv.lo < n->iv.lo) n->left = insertRec(n->left, iv);
        else n->right = insertRec(n->right, iv);
        update(n);
        return n;
    }

    static Node* minNode(Node* n) {
        while (n && n->left) n = n->left;
        return n;
    }

    Node* eraseRec(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (iv == n->iv) {
            if (!n->left) { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left; delete n; return l; }
            Node* s = minNode(n->right);
            n->iv = s->iv;
            n->right = eraseRec(n->right, s->iv);
            update(n);
            return n;
        }
        if (iv.lo < n->iv.lo) n->left = eraseRec(n->left, iv);
        else n->right = eraseRec(n->right, iv);
        update(n);
        return n;
    }

    void queryRec(Node* n, int p, std::vector<Interval>& out) const {
        if (!n || maxHi(n) < p) return;               // subtree cannot reach p
        queryRec(n->left, p, out);                    // left keys <= n->iv.lo
        if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
        if (n->iv.lo <= p) queryRec(n->right, p, out); // right keys > p: no overlap
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    Node* root = nullptr;

public:
    ~IntervalTree() { destroy(root); }

    void insert(const Interval& iv) { root = insertRec(root, iv); }

    bool erase(const Interval& iv) {
        Node* orig = root;
        root = eraseRec(root, iv);
        // crude existence check: tree changed only if the value was present
        return contains(orig, iv);
    }

    std::vector<Interval> queryPoint(int p) const {
        std::vector<Interval> out;
        queryRec(root, p, out);
        std::sort(out.begin(), out.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        return out;
    }

    bool empty() const { return root == nullptr; }

private:
    static bool contains(Node* n, const Interval& iv) {
        while (n) {
            if (iv == n->iv) return true;
            n = (iv.lo < n->iv.lo) ? n->left : n->right;
        }
        return false;
    }
};

int main() {
    IntervalTree t;

    // Empty tree behavior.
    assert(t.empty());
    assert(t.queryPoint(0).empty());
    assert(t.queryPoint(5).empty());
    assert(!t.erase(Interval{1, 2}));

    // Build a tree.
    const Interval a{1, 5}, b{2, 3}, c{6, 9}, d{8, 10}, e{0, 1}, f{5, 5};
    t.insert(a); t.insert(b); t.insert(c); t.insert(d); t.insert(e); t.insert(f);
    assert(!t.empty());

    auto has = [](const std::vector<Interval>& v, const Interval& iv) {
        return std::find(v.begin(), v.end(), iv) != v.end();
    };

    // Interior point: [1,5] and [2,3] contain 3.
    auto r = t.queryPoint(3);
    assert(r.size() == 2 && has(r, a) && has(r, b));

    // Touching endpoints: point 5 is covered by [1,5] and [5,5], not [6,9].
    r = t.queryPoint(5);
    assert(r.size() == 2 && has(r, a) && has(r, f) && !has(r, c));

    // Point 0: only [0,1].
    r = t.queryPoint(0);
    assert(r.size() == 1 && has(r, e));

    // Point 1 is shared by [0,1] and [1,5] (touching at endpoint).
    r = t.queryPoint(1);
    assert(r.size() == 2 && has(r, e) && has(r, a));

    // Rightmost endpoint.
    r = t.queryPoint(10);
    assert(r.size() == 1 && has(r, d));

    // Outside the range.
    assert(t.queryPoint(-1).empty());
    assert(t.queryPoint(11).empty());
    assert(t.queryPoint(4).empty() == false); // 4 in [1,5]

    // Erase existing intervals.
    assert(t.erase(b));
    r = t.queryPoint(3);
    assert(r.size() == 1 && has(r, a) && !has(r, b));

    assert(t.erase(a));
    r = t.queryPoint(1);
    assert(r.size() == 1 && has(r, e) && !has(r, a));

    // Erasing a non-existent interval does nothing.
    assert(!t.erase(Interval{2, 3}));
    assert(!t.erase(Interval{0, 0}));

    // Erase the last remaining interval -> empty tree.
    assert(t.erase(e));
    assert(t.erase(f));
    assert(t.empty());
    assert(t.queryPoint(0).empty());
    assert(t.queryPoint(100).empty());

    return 0;
}
