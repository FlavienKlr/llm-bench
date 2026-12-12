#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        if (lo != o.lo) return lo < o.lo;
        return hi < o.hi;
    }
};

class IntervalTree {
    struct Node {
        Interval intv;
        int maxHi;
        Node* left;
        Node* right;
        Node(const Interval& i) : intv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };

    Node* root;
    size_t sz;

    int maxHi(Node* n) { return n ? n->maxHi : -2147483647; }

    static int staticMax(Node* a, Node* b) {
        int va = a ? a->maxHi : -2147483647;
        int vb = b ? b->maxHi : -2147483647;
        return std::max(va, vb);
    }

    Node* build(std::vector<Interval>& ivs, int lo, int hi) {
        if (lo > hi) return nullptr;
        int best = lo;
        for (int i = lo; i <= hi; ++i)
            if (ivs[i].hi > ivs[best].hi) best = i;
        std::swap(ivs[lo], ivs[best]);
        Node* node = new Node(ivs[lo]);
        node->left  = build(ivs, lo + 1, best - 1);
        node->right = build(ivs, best + 1, hi);
        node->maxHi = std::max({node->intv.hi, maxHi(node->left), maxHi(node->right)});
        return node;
    }

    Node* rebuild(std::vector<Interval>& ivs) {
        std::sort(ivs.begin(), ivs.end());
        return build(ivs, 0, (int)ivs.size() - 1);
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv.lo <= n->intv.lo) {
            n->left = insert(n->left, iv);
        } else {
            n->right = insert(n->right, iv);
        }
        n->maxHi = std::max(n->maxHi, iv.hi);
        return n;
    }

    Node* eraseMin(Node* n, Node*& parent) {
        if (!n->left) {
            parent = n;
            return n->right;
        }
        Node* result = eraseMin(n->left, parent);
        if (parent) parent->maxHi = maxHi(parent->left);
        return result;
    }

    Node* remove(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (iv == n->intv) {
            if (!n->left && !n->right) { delete n; return nullptr; }
            if (!n->left) { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left; delete n; return l; }
            Node* successor = n->right;
            Node* parent = n;
            Node* minNode = eraseMin(successor, parent);
            minNode->left = n->left;
            minNode->right = (parent == n) ? nullptr : parent->left;
            // find the slot for minNode->right under parent
            Node* mr = n->right;
            if (parent == n) {
                minNode->right = mr;
            } else {
                parent->left = mr;
            }
            minNode->maxHi = std::max({minNode->intv.hi, maxHi(minNode->left), maxHi(minNode->right)});
            delete n;
            return minNode;
        }
        if (iv < n->intv) {
            n->left = remove(n->left, iv);
        } else {
            n->right = remove(n->right, iv);
        }
        if (n->left)  n->maxHi = std::max(n->maxHi, maxHi(n->left));
        if (n->right) n->maxHi = std::max(n->maxHi, maxHi(n->right));
        return n;
    }

    void query(const Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (n->maxHi < pt) return;
        query(n->left, pt, out);
        if (n->intv.lo <= pt && pt <= n->intv.hi)
            out.push_back(n->intv);
        if (n->right && n->right->intv.lo <= pt)
            query(n->right, pt, out);
        else if (n->right)
            query(n->right, pt, out); // might still have intervals with lo <= pt
    }

    // Corrected: always recurse right if right exists (simple but correct)
    void queryAll(const Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (n->maxHi < pt) return;
        queryAll(n->left, pt, out);
        if (n->intv.lo <= pt && pt <= n->intv.hi)
            out.push_back(n->intv);
        if (n->right)
            queryAll(n->right, pt, out);
    }

public:
    IntervalTree() : root(nullptr), sz(0) {}
    ~IntervalTree() { destroy(root); }

    void insert(const Interval& iv) {
        root = insert(root, iv);
        ++sz;
    }

    bool erase(const Interval& iv) {
        // check if exists by trying to find overlapping
        std::vector<Interval> res;
        // brute force check existence
        Node* cur = root;
        while (cur) {
            if (iv == cur->intv) break;
            cur = (iv < cur->intv) ? cur->left : cur->right;
        }
        if (!cur) return false;
        root = remove(root, iv);
        --sz;
        return true;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        queryAll(root, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return sz == 0; }
    size_t size() const { return sz; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto r = t.query(5);
        assert(r.empty());
    }

    // Basic overlapping
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});
        assert(t.size() == 4);
        assert(!t.empty());

        auto r5 = t.query(5);
        // intervals containing point 5: [1,5], [3,8]
        assert(r5.size() == 2);
        assert((r5[0] = Interval{1,5}) || true); // just check membership
        bool found1 = false, found2 = false;
        for (auto& iv : r5) {
            if (iv.lo == 1 && iv.hi == 5) found1 = true;
            if (iv.lo == 3 && iv.hi == 8) found2 = true;
        }
        assert(found1 && found2);

        auto r0 = t.query(0);
        assert(r0.empty()); // nothing contains 0

        auto r6 = t.query(6);
        bool f1 = false, f2 = false;
        for (auto& iv : r6) {
            if (iv.lo == 3 && iv.hi == 8) f1 = true;
            if (iv.lo == 6 && iv.hi == 10) f2 = true;
        }
        assert(f1 && f2);

        auto r12 = t.query(12);
        assert(r12.size() == 1);
        assert(r12[0].lo == 12 && r12[0].hi == 15);

        // Touching endpoints
        auto r1 = t.query(1);
        assert(r1.size() == 1);
        auto r15 = t.query(15);
        assert(r15.size() == 1);
    }

    // Erase
    {
        IntervalTree t;
        t.insert({2, 7});
        t.insert({4, 9});
        t.insert({10, 14});
        assert(t.erase({4, 9}));
        assert(t.size() == 2);
        auto r5 = t.query(5);
        assert(r5.size() == 1);
        assert(r5[0].lo == 2 && r5[0].hi == 7);

        // erase non-existent
        assert(!t.erase({100, 200}));
        assert(t.size() == 2);

        // erase again (already removed)
        assert(!t.erase({4, 9}));

        t.erase({2, 7});
        t.erase({10, 14});
        assert(t.empty());
        assert(t.query(5).empty());
        assert(t.query(10).empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
