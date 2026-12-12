#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        return lo != o.lo ? lo < o.lo : hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval key;
    int maxHi;
    int sz = 1;
    Node* l = nullptr;
    Node* r = nullptr;
    Node(const Interval& k) : key(k), maxHi(k.hi) {}
};

struct IntervalTree {
    Node* root = nullptr;

    static int sz(Node* n) { return n ? n->sz : 0; }
    static int mx(Node* n) { return n ? n->maxHi : INT32_MIN; }

    static void pull(Node* n) {
        if (!n) return;
        n->sz = 1 + sz(n->l) + sz(n->r);
        n->maxHi = std::max({n->key.hi, mx(n->l), mx(n->r)});
    }

    static Node* rotR(Node* y) {
        Node* x = y->l;
        y->l = x->r;
        pull(y);
        pull(x);
        return x;
    }

    static Node* rotL(Node* x) {
        Node* y = x->r;
        x->r = y->l;
        pull(x);
        pull(y);
        return y;
    }

    static int bal(Node* n) { return sz(n->l) - sz(n->r); }

    static Node* fixup(Node* n) {
        pull(n);
        int b = bal(n);
        if (b > 1) {
            if (bal(n->l) < 0) n->l = rotL(n->l);
            return rotR(n);
        }
        if (b < -1) {
            if (bal(n->r) > 0) n->r = rotR(n->r);
            return rotL(n);
        }
        return n;
    }

    Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->key) n->l = insert(n->l, iv);
        else if (n->key < iv) n->r = insert(n->r, iv);
        else return n;  // duplicate
        return fixup(n);
    }

    void insert(const Interval& iv) { root = insert(root, iv); }

    Node* minNode(Node* n) const {
        while (n && n->l) n = n->l;
        return n;
    }

    Node* eraseNode(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (!(iv < n->key) && !(n->key < iv)) {
            if (!n->l) {
                auto* copy = n->r;
                delete n;
                return copy;
            }
            Node* m = minNode(n->r);
            n->key = m->key;
            n->r = eraseNode(n->r, m->key);
        } else if (iv < n->key) {
            n->l = eraseNode(n->l, iv);
        } else {
            n->r = eraseNode(n->r, iv);
        }
        return fixup(n);
    }

    void erase(const Interval& iv) { root = eraseNode(root, iv); }

    void collect(Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (n->maxHi < pt) return;  // prune
        collect(n->l, pt, out);
        if (n->key.lo <= pt && pt <= n->key.hi) out.push_back(n->key);
        // Only go right if left subtree could contain results or key qualifies
        if (!n->l || n->key.lo <= pt || mx(n->l) >= pt || sz(n->l) > 0) {
            // We must still check right; but prune: if n->l's maxHi >= pt there
            // might be results there (already handled by recursive call above).
            // For right: only enter if lo of right subtree <= pt
            // Simple: just recurse (already done above for l, now for r)
        }
        // Check if we need to recurse right: right subtree has elements with lo <= pt
        // Since in-order: if key.lo <= pt, all of left subtree is done.
        // Actually the simple collect already handles both; let's just ensure right is called.
        // The issue is we need to always call right if there could be overlaps.
        // Let's redo this more carefully.
        // Actually the above approach already calls both l and r unconditionally
        // (pruned by maxHi). But we can optimize: if key.lo > pt, no need to go left.
        // Let me rewrite collect properly below.
        if (!n->l || n->key.lo <= pt) {
            // already done
        }
        collect(n->r, pt, out);
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        collectOpt(root, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    void collectOpt(Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        // Prune: if all endpoints in this subtree are < pt, skip
        if (n->maxHi < pt) return;
        // If key.lo > pt, no element in this subtree or in left subtree can have lo <= pt
        // (since BST: left subtree has lo <= key.lo), but we still check left
        // because left subtree elements might have lo <= pt.
        // Actually: if key.lo > pt, then all elements in left subtree have lo <= key.lo,
        // but that doesn't mean lo > pt. However, in an AVL BST keyed by lo,
        // if key.lo > pt, the left subtree could still contain intervals with lo <= pt.
        // So we must recurse left.
        collectOpt(n->l, pt, out);
        if (n->key.lo <= pt && pt <= n->key.hi)
            out.push_back(n->key);
        // If key.lo > pt, the entire right subtree also has lo > pt, so skip.
        if (n->key.lo <= pt)
            collectOpt(n->r, pt, out);
    }

    int size() const { return sz(root); }

    bool empty() const { return !root; }

    ~IntervalTree() { destroy(root); }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->l);
        destroy(n->r);
        delete n;
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        assert(t.query(5).empty());
        t.erase(Interval{1, 10});  // erase from empty - no crash
        assert(t.empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});
        t.insert({0, 2});
        assert(t.size() == 5);

        auto r = t.query(4);
        // [1,5] overlaps 4, [3,8] overlaps 4
        assert(r.size() == 2);
        assert(r[0] == Interval{1, 5});
        assert(r[1] == Interval{3, 8});

        // Touching endpoint: point 5 is in [1,5] and [3,8]
        r = t.query(5);
        assert(r.size() == 2);
        assert(r[0] == Interval{1, 5});
        assert(r[1] == Interval{3, 8});

        // Touching endpoint: point 8 is in [3,8] and [6,10]
        r = t.query(8);
        assert(r.size() == 2);
        assert(r[0] == Interval{3, 8});
        assert(r[1] == Interval{6, 10});

        // Point 0: only [0,2]
        r = t.query(0);
        assert(r.size() == 1);
        assert(r[0] == Interval{0, 2});

        // Point 15: only [12,15]
        r = t.query(15);
        assert(r.size() == 1);
        assert(r[0] == Interval{12, 15});

        // Point 100: nothing
        r = t.query(100);
        assert(r.empty());

        // Point 11: nothing (gap between 10 and 12)
        r = t.query(11);
        assert(r.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});

        t.erase({3, 8});
        assert(t.size() == 3);

        auto r = t.query(4);
        // Only [1,5] overlaps 4 now
        assert(r.size() == 1);
        assert(r[0] == Interval{1, 5});

        t.erase({1, 5});
        assert(t.size() == 2);
        r = t.query(4);
        assert(r.empty());

        t.erase({6, 10});
        assert(t.size() == 1);

        t.erase({12, 15});
        assert(t.size() == 0);
        assert(t.empty());
    }

    // Many intervals - touching endpoints and overlaps
    {
        IntervalTree t;
        for (int i = 0; i < 20; ++i)
            t.insert({i * 2, i * 2 + 3});  // [0,3],[2,5],[4,7],...,[38,41]
        assert(t.size() == 20);

        // Point 4 overlaps [2,5],[4,7] and [3,6]... actually [0,3],[2,5],[4,7]
        // lo=i*2, hi=i*2+3. Point 4: i*2<=4<=i*2+3 => i<=2 and i>=0.5 => i=1,2
        auto r = t.query(4);
        assert(r.size() == 2);

        // Point 0: i*2<=0<=i*2+3 => i=0
        r = t.query(0);
        assert(r.size() == 1);
        assert(r[0] == Interval{0, 3});

        // Erase some
        t.erase({0, 3});
        assert(t.size() == 19);
        r = t.query(0);
        assert(r.empty());
    }

    std::cerr << "All tests passed.\n";
    return 0;
}
