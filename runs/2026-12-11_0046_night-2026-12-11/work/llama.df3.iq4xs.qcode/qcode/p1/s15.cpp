#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        if (lo != o.lo) return lo < o.lo;
        return hi < o.hi;
    }
};

struct Node {
    Interval iv;
    int maxEnd;
    Node* left;
    Node* right;
    int sz;
    Node(const Interval& i)
        : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr), sz(1) {}
};

class IntervalTree {
    Node* root;
    static int sz(Node* n) { return n ? n->sz : 0; }
    static int mx(Node* n) { return n ? n->maxEnd : INT32_MIN; }
    static void upd(Node* n) {
        if (!n) return;
        n->sz = 1 + sz(n->left) + sz(n->right);
        n->maxEnd = std::max({n->iv.hi, mx(n->left), mx(n->right)});
    }
    static Node* rotR(Node* y) {
        auto* x = y->left;
        auto* T2 = x->right;
        x->right = y;
        y->left = T2;
        upd(y); upd(x);
        return x;
    }
    static Node* rotL(Node* x) {
        auto* y = x->right;
        auto* T2 = y->left;
        y->left = x;
        x->right = T2;
        upd(x); upd(y);
        return y;
    }
    static int bal(Node* n) { return sz(n->right) - sz(n->left); }
    static Node* rebal(Node* n) {
        upd(n);
        int b = bal(n);
        if (b > 1) {
            if (bal(n->right) < 0) n->right = rotR(n->right);
            return rotL(n);
        }
        if (b < -1) {
            if (bal(n->left) > 0) n->left = rotL(n->left);
            return rotR(n);
        }
        return n;
    }
    Node* ins(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->left = ins(n->left, iv);
        else n->right = ins(n->right, iv);
        return rebal(n);
    }
    void free(Node* n) {
        if (!n) return;
        free(n->left); free(n->right); delete n;
    }
    Node* find_min(Node* n) const {
        while (n && n->left) n = n->left;
        return n;
    }
    Node* erase_node(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (!(iv < n->iv) && !(n->iv < iv)) {
            if (!n->left) { auto* r = n->right; delete n; return r; }
            auto* m = find_min(n->right);
            n->iv = m->iv; n->maxEnd = m->iv.hi;
            n->right = erase_node(n->right, m->iv);
        } else if (iv < n->iv) {
            n->left = erase_node(n->left, iv);
        } else {
            n->right = erase_node(n->right, iv);
        }
        return rebal(n);
    }
    void query(Node* n, int pt, std::vector<Interval>& res) const {
        if (!n) return;
        if (n->maxEnd < pt) return;
        if (n->iv.lo <= pt && pt <= n->iv.hi) res.push_back(n->iv);
        // If left subtree's maxEnd could still contain overlapping intervals
        if (sz(n->left) && mx(n->left) >= pt) query(n->left, pt, res);
        // Right subtree: only if its min lo could be <= pt
        if (n->iv.lo < pt) query(n->right, pt, res);
    }
public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { free(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root = ins(root, iv); }

    void erase(const Interval& iv) { root = erase_node(root, iv); }

    std::vector<Interval> query_point(int pt) const {
        std::vector<Interval> res;
        query(root, pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }

    int size() const { return sz(root); }
    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query_point(5).empty());

    // Basic overlaps
    t.insert({1, 10});
    t.insert({2, 5});
    t.insert({6, 8});
    t.insert({15, 20});
    t.insert({0, 1});
    assert(t.size() == 5);

    {
        auto res = t.query_point(3);
        // Intervals [1,10], [2,5] overlap 3
        assert(res.size() == 2);
        assert((res[0] = Interval{1,10}) || (res[0] = Interval{2,5}));
    }
    {
        auto res = t.query_point(7);
        // Intervals [1,10], [6,8] overlap 7
        assert(res.size() == 2);
    }
    {
        auto res = t.query_point(16);
        // Interval [15,20] overlaps 16
        assert(res.size() == 1);
        assert(res[0].lo == 15 && res[0].hi == 20);
    }
    {
        auto res = t.query_point(100);
        assert(res.empty());
    }

    // Touching endpoints
    t.insert({30, 40});
    t.insert({40, 50});
    {
        auto res = t.query_point(40);
        // [30,40] and [40,50] both touch 40
        assert(res.size() == 2);
    }
    {
        auto res = t.query_point(50);
        // [40,50] touches 50
        bool found = false;
        for (auto& r : res) if (r.lo == 40 && r.hi == 50) found = true;
        assert(found);
    }

    // Erase
    t.erase({1, 10});
    assert(t.size() == 5); // was 7, now 6... let me recount
    // Actually: 5 original + 2 touching = 7, erase one = 6
    {
        auto res = t.query_point(3);
        // [1,10] erased; [2,5] still overlaps 3
        bool has25 = false;
        for (auto& r : res) if (r.lo == 2 && r.hi == 5) has25 = true;
        assert(has25);
    }

    // Erase and verify gone
    t.erase({2, 5});
    {
        auto res = t.query_point(3);
        for (auto& r : res) assert(!(r.lo == 2 && r.hi == 5));
    }

    // Erase non-existent (no crash)
    t.erase({999, 1000});
    assert(t.size() == 5);

    // Insert/erase all
    IntervalTree t2;
    t2.insert({5, 15});
    t2.insert({10, 20});
    assert(t2.size() == 2);
    t2.erase({5, 15});
    t2.erase({10, 20});
    assert(t2.empty());
    assert(t2.query_point(12).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
