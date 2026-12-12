#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>
#include <sstream>

struct Interval {
    int lo, hi;
    Interval(int l = 0, int h = 0) : lo(l), hi(h) {}
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

namespace std {
    template<> struct hash<Interval> {
        size_t operator()(const Interval& iv) const {
            return hash<long>()((long)iv.lo * 1000003LL + iv.hi);
        }
    };
}

class IntervalTree {
    struct Node {
        Interval iv;
        int maxEnd;
        Node* left;
        Node* right;
        Node(const Interval& i) : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
    };

    Node* root;
    size_t sz;

    static int maxEndOf(Node* n) { return n ? n->maxEnd : INT32_MIN; }

    static void updateMax(Node* n) {
        if (!n) return;
        n->maxEnd = n->iv.hi;
        if (n->left)  n->maxEnd = std::max(n->maxEnd, n->left->maxEnd);
        if (n->right) n->maxEnd = std::max(n->maxEnd, n->right->maxEnd);
    }

    Node* build(std::vector<Node*>& nodes, size_t lo, size_t hi) {
        if (lo > hi) return nullptr;
        size_t mid = lo + (hi - lo) / 2;
        Node* n = nodes[mid];
        n->left = build(nodes, lo, mid - 1);
        n->right = build(nodes, mid + 1, hi);
        updateMax(n);
        return n;
    }

    Node* rebuild(Node* node) {
        if (!node) return nullptr;
        std::vector<Node*> nodes;
        flatten(node, nodes);
        std::sort(nodes.begin(), nodes.end(),
                  [](Node* a, Node* b) { return a->iv < b->iv; });
        return build(nodes, 0, nodes.size() - 1);
    }

    void flatten(Node* n, std::vector<Node*>& out) {
        if (!n) return;
        flatten(n->left, out);
        out.push_back(n);
        flatten(n->right, out);
    }

    Node* eraseNode(Node* node, const Interval& target) {
        if (!node) return nullptr;
        if (node->iv.lo == target.lo && node->iv.hi == target.hi) {
            Node* l = node->left;
            Node* r = node->right;
            delete node;
            if (!l) { delete r; return r; }
            if (!r) { delete l; return l; }
            // find successor (smallest in right subtree)
            Node* succ = r;
            while (succ->left) succ = succ->left;
            Interval sIv = succ->iv;
            succ->left = eraseNode(succ->left, sIv);
            succ->right = eraseNode(r, sIv);
            updateMax(succ);
            return succ;
        }
        if (node->iv < target)
            node->right = eraseNode(node->right, target);
        else
            node->left = eraseNode(node->left, target);
        updateMax(node);
        return node;
    }

    void queryHelper(Node* node, int point, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxEnd < point) return;
        queryHelper(node->left, point, out);
        if (node->iv.lo <= point && point <= node->iv.hi)
            out.push_back(node->iv);
        if (!node->right || node->right->iv.lo > point) return;
        queryHelper(node->right, point, out);
    }

    bool contains(Node* node, const Interval& target) const {
        if (!node) return false;
        if (node->iv.lo == target.lo && node->iv.hi == target.hi) return true;
        if (node->iv < target) return contains(node->right, target);
        return contains(node->left, target);
    }

    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }

public:
    IntervalTree() : root(nullptr), sz(0) {}

    ~IntervalTree() { clear(root); }

    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) {
        std::vector<Node*> nodes;
        nodes.push_back(new Node(iv));
        flatten(root, nodes);
        root = build(nodes, 0, nodes.size() - 1);
        ++sz;
    }

    bool erase(const Interval& iv) {
        if (!contains(root, iv)) return false;
        root = eraseNode(root, iv);
        --sz;
        return true;
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        queryHelper(root, point, result);
        std::sort(result.begin(), result.end(),
                  [](const Interval& a, const Interval& b) {
                      return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
                  });
        return result;
    }

    size_t size() const { return sz; }
    bool empty() const { return sz == 0; }
};

int main() {
    // --- empty tree ---
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        assert(t.query(5).empty());
        assert(!t.erase({3, 7}));
    }

    // --- single interval ---
    {
        IntervalTree t;
        t.insert({1, 10});
        assert(t.size() == 1);

        auto r = t.query(1);
        assert(r.size() == 1 && r[0].lo == 1 && r[0].hi == 10);

        r = t.query(10);
        assert(r.size() == 1);

        r = t.query(5);
        assert(r.size() == 1);

        r = t.query(0);
        assert(r.empty());

        r = t.query(11);
        assert(r.empty());

        // touching endpoint: point == lo and point == hi already covered
        assert(t.erase({1, 10}));
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // --- multiple intervals, overlaps ---
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({6, 12});
        t.insert({0, 1});
        assert(t.size() == 5);

        // point 4: [1,5] and [3,8]
        auto r = t.query(4);
        assert(r.size() == 2);
        assert(r[0] == Interval(1, 5));
        assert(r[1] == Interval(3, 8));

        // point 3: [1,5], [3,8] (touching start of [3,8])
        r = t.query(3);
        assert(r.size() == 2);

        // point 10: [10,15], [6,12]
        r = t.query(10);
        assert(r.size() == 2);

        // point 0: [0,1]
        r = t.query(0);
        assert(r.size() == 1 && r[0] == Interval(0, 1));

        // point 1 (touching endpoint of [0,1] hi and [1,5] lo)
        r = t.query(1);
        assert(r.size() == 2);

        // point 15: [10,15]
        r = t.query(15);
        assert(r.size() == 1);

        // point 16: nothing
        r = t.query(16);
        assert(r.empty());

        // point -1: nothing
        r = t.query(-1);
        assert(r.empty());
    }

    // --- erase and re-query ---
    {
        IntervalTree t;
        t.insert({2, 6});
        t.insert({4, 9});
        t.insert({7, 14});
        t.insert({11, 20});

        assert(!t.erase({3, 3}));  // non-existent
        assert(t.size() == 4);

        assert(t.erase({4, 9}));
        assert(t.size() == 3);

        // point 5: only [2,6] now
        auto r = t.query(5);
        assert(r.size() == 1 && r[0] == Interval(2, 6));

        // point 8: nothing (removed [4,9], [7,14] doesn't cover 8... wait yes it does)
        r = t.query(8);
        assert(r.size() == 1 && r[0] == Interval(7, 14));

        assert(t.erase({2, 6}));
        assert(t.erase({7, 14}));
        assert(t.erase({11, 20}));
        assert(t.empty());
        assert(t.query(10).empty());
    }

    // --- touching endpoints specifically ---
    {
        IntervalTree t;
        t.insert({5, 10});
        t.insert({10, 15});
        t.insert({15, 20});

        // point 10: both [5,10] and [10,15]
        auto r = t.query(10);
        assert(r.size() == 2);

        // point 15: [10,15] and [15,20]
        r = t.query(15);
        assert(r.size() == 2);

        // point 5: [5,10]
        r = t.query(5);
        assert(r.size() == 1);

        // point 20: [15,20]
        r = t.query(20);
        assert(r.size() == 1);
    }

    // --- larger stress-like test ---
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i) {
            t.insert({i * 2, i * 2 + 3});
        }
        assert(t.size() == 50);

        // point 10: intervals covering 10 => [i*2, i*2+3] where i*2<=10<=i*2+3
        // i*2 <= 10 => i <= 5; i*2+3 >= 10 => i >= 3.5 => i >= 4
        // so i in {4,5}: [8,11], [10,13]
        auto r = t.query(10);
        assert(r.size() == 2);

        // point 0: i*2<=0 and i*2+3>=0 => i=0 => [0,3]
        r = t.query(0);
        assert(r.size() == 1 && r[0] == Interval(0, 3));

        // point 101: i*2<=101 => i<=50, i*2+3>=101 => i>=49 => i=49: [98,101], i=50 would be 100..103 but we have 0..49
        // i=49: [98,101] covers 101. i=50 not inserted.
        r = t.query(101);
        assert(r.size() == 1 && r[0] == Interval(98, 101));

        // Erase all
        for (int i = 0; i < 50; ++i) {
            assert(t.erase({i * 2, i * 2 + 3}));
        }
        assert(t.empty());
        assert(t.query(10).empty());
    }

    std::cerr << "All tests passed.\n";
    return 0;
}
