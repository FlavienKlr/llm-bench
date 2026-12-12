#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

struct Interval {
    int lo, hi;
    std::string label;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxEnd;
        Node* left;
        Node* right;
        Node(const Interval& i)
            : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
    };

    int computeMax(Node* n) const {
        int m = n->iv.hi;
        if (n->left) m = std::max(m, n->left->maxEnd);
        if (n->right) m = std::max(m, n->right->maxEnd);
        return m;
    }

    Node* build(std::vector<Interval>& ivs, int l, int r) {
        if (l > r) return nullptr;
        int mid = (l + r) / 2;
        Node* node = new Node(ivs[mid]);
        node->left = build(ivs, l, mid - 1);
        node->right = build(ivs, mid + 1, r);
        node->maxEnd = computeMax(node);
        return node;
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    void collectOverlapping(Node* n, int pt, std::vector<const Interval*>& out) const {
        if (!n) return;
        if (n->maxEnd < pt) return;
        collectOverlapping(n->left, pt, out);
        if (n->iv.lo <= pt && pt <= n->iv.hi)
            out.push_back(&n->iv);
        collectOverlapping(n->right, pt, out);
    }

    Node* root;
    std::vector<Interval> data;
    bool dirty;

    void rebuild() {
        std::sort(data.begin(), data.end());
        destroy(root);
        root = build(data, 0, (int)data.size() - 1);
        dirty = false;
    }

public:
    IntervalTree() : root(nullptr), dirty(false) {}
    ~IntervalTree() { destroy(root); }

    void insert(const Interval& iv) {
        data.push_back(iv);
        dirty = true;
    }

    bool erase(const Interval& iv) {
        auto it = std::find(data.begin(), data.end(), iv);
        if (it == data.end()) return false;
        data.erase(it);
        dirty = true;
        return true;
    }

    std::vector<const Interval*> query(int pt) {
        if (dirty) rebuild();
        std::vector<const Interval*> result;
        collectOverlapping(root, pt, result);
        std::sort(result.begin(), result.end(),
                  [](const Interval* a, const Interval* b) {
                      if (a->lo != b->lo) return a->lo < b->lo;
                      if (a->hi != b->hi) return a->hi < b->hi;
                      return a->label < b->label;
                  });
        return result;
    }

    bool empty() const { return data.empty(); }
    size_t size() const { return data.size(); }
};

int main() {
    // Empty tree tests
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        auto q = t.query(0);
        assert(q.empty());
        assert(t.query(5).empty());
    }

    // Single interval tests
    {
        IntervalTree t;
        t.insert({3, 7, "single"});
        assert(t.size() == 1);
        assert(!t.empty());

        auto q = t.query(3);  // left endpoint
        assert(q.size() == 1);
        assert(q[0]->label == "single");

        q = t.query(5);       // interior
        assert(q.size() == 1);

        q = t.query(7);       // right endpoint
        assert(q.size() == 1);

        q = t.query(2);       // before
        assert(q.empty());

        q = t.query(8);       // after
        assert(q.empty());
    }

    // Touching endpoint tests
    {
        IntervalTree t;
        t.insert({1, 5, "a"});
        t.insert({5, 10, "b"});
        t.insert({10, 15, "c"});

        auto q = t.query(5);  // shared endpoint of a and b
        assert(q.size() == 2);
        assert(q[0]->label == "a");
        assert(q[1]->label == "b");

        q = t.query(10);  // shared endpoint of b and c
        assert(q.size() == 2);
        assert(q[0]->label == "b");
        assert(q[1]->label == "c");
    }

    // Overlapping intervals tests
    {
        IntervalTree t;
        t.insert({1, 10, "a"});
        t.insert({2, 5, "b"});
        t.insert({6, 8, "c"});
        t.insert({9, 12, "d"});

        auto q = t.query(3);
        // [1,10], [2,5], [6,8]? no, 3 not in [6,8]
        assert(q.size() == 2); // [1,10], [2,5]

        q = t.query(7);
        assert(q.size() == 2); // [1,10], [6,8]

        q = t.query(10);
        assert(q.size() == 3); // [1,10], [6,8], [9,12]

        q = t.query(11);
        assert(q.size() == 1); // [9,12]
    }

    // Erase tests
    {
        IntervalTree t;
        t.insert({1, 10, "a"});
        t.insert({5, 15, "b"});
        t.insert({12, 20, "c"});

        auto q = t.query(10);
        assert(q.size() == 2); // [1,10], [5,15]

        // Erase an existing interval
        assert(t.erase({5, 15, "b"}));
        assert(t.size() == 2);

        q = t.query(10);
        assert(q.size() == 1); // [1,10] only

        // Erase non-existing
        assert(!t.erase({100, 200, "x"}));

        // Erase all
        assert(t.erase({1, 10, "a"}));
        assert(t.erase({12, 20, "c"}));
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Large-ish stress test
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i)
            t.insert({i, i + 10, "i" + std::to_string(i)});

        // point 25 should be covered by [15,25],[16,26],...,[25,35]
        auto q = t.query(25);
        assert(q.size() == 11); // intervals i=15..25

        // point 0: only [0,10]
        q = t.query(0);
        assert(q.size() == 1);

        // point 49: [39,49],...,[49,59]
        q = t.query(49);
        assert(q.size() == 11); // i=39..49

        // point 60: only [50,60]? No, max hi = 49+10=59
        q = t.query(59);
        assert(q.size() == 1); // [49,59]

        q = t.query(60);
        assert(q.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
