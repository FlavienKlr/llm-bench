#include <cassert>
#include <algorithm>
#include <vector>
#include <optional>

struct Interval {
    int lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    int center;
    std::vector<Interval> left, right;
    std::vector<Node*> children;
};

class IntervalTree {
    Node* root = nullptr;

    static int median(std::vector<Interval>& v) {
        std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end(),
            [](const Interval& a, const Interval& b) { return a.lo < b.lo; });
        return v[v.size() / 2].lo;
    }

    static void build(Node* node, std::vector<Interval>& ivs) {
        if (ivs.empty()) return;
        node->center = median(ivs);
        std::vector<Interval> left, right;
        for (auto& iv : ivs) {
            if (iv.hi < node->center) left.push_back(iv);
            else right.push_back(iv);
        }
        node->left = std::move(left);
        node->right = std::move(right);
        if (node->left.size() > 1) {
            node->children.push_back(new Node());
            build(node->children.back(), node->left);
        } else if (node->left.size() == 1) {
            // keep in list, no child
        }
        if (node->right.size() > 1) {
            node->children.push_back(new Node());
            build(node->children.back(), node->right);
        }
    }

    static void collect(Node* node, int pt, std::vector<Interval>& out) {
        if (!node) return;
        for (auto& iv : node->right)
            if (iv.lo <= pt && iv.hi >= pt) out.push_back(iv);
        // recurse into child for left-side intervals
        if (!node->children.empty() && node->left.size() > 1)
            collect(node->children[0], pt, out);
    }

    static void destroy(Node* node) {
        if (!node) return;
        for (auto* c : node->children) destroy(c);
        delete node;
    }

    // Rebuild tree from current intervals (simple approach for erase)
    std::vector<Interval> all;

public:
    void insert(Interval iv) {
        all.push_back(iv);
        rebuild();
    }

    bool erase(Interval iv) {
        auto it = std::find(all.begin(), all.end(), iv);
        if (it == all.end()) return false;
        all.erase(it);
        rebuild();
        return true;
    }

    std::vector<Interval> query(int pt) {
        std::vector<Interval> result;
        collect(root, pt, result);
        return result;
    }

    bool empty() const { return all.empty(); }

    ~IntervalTree() { destroy(root); }

private:
    void rebuild() {
        destroy(root);
        root = nullptr;
        if (all.empty()) return;
        auto copy = all;
        root = new Node();
        build(root, copy);
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
        assert(!t.empty()); // still empty
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({5, 15});
        t.insert({12, 20});
        t.insert({0, 3});
        t.insert({8, 9});

        auto r = t.query(5);
        // [1,10] overlaps, [5,15] overlaps, [8,9] overlaps
        assert(r.size() == 3);

        r = t.query(12);
        // [5,15] overlaps, [12,20] overlaps
        assert(r.size() == 2);

        r = t.query(0);
        // [1,10]? no. [0,3] yes
        assert(r.size() == 1);
        assert(r[0] == Interval{0, 3});
    }

    // Touching endpoints (closed intervals)
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});
        t.insert({10, 15});

        auto r = t.query(5);
        assert(r.size() == 2); // [1,5] and [5,10] both contain 5

        r = t.query(10);
        assert(r.size() == 2); // [5,10] and [10,15]

        r = t.query(0);
        assert(r.empty());

        r = t.query(20);
        assert(r.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({5, 15});
        t.insert({12, 20});
        t.insert({8, 9});

        auto r = t.query(5);
        assert(r.size() == 3); // [1,10],[5,15],[8,9]

        assert(t.erase({1, 10}));
        r = t.query(5);
        assert(r.size() == 2); // [5,15],[8,9]

        assert(!t.erase({100, 200})); // not present

        assert(t.erase({5, 15}));
        r = t.query(5);
        assert(r.size() == 1); // [8,9]

        assert(t.erase({8, 9}));
        r = t.query(5);
        assert(r.empty());

        assert(t.erase({12, 20}));
    }

    // Single interval
    {
        IntervalTree t;
        t.insert({7, 7});
        auto r = t.query(7);
        assert(r.size() == 1);
        assert(r[0] == Interval{7, 7});
        r = t.query(6);
        assert(r.empty());
        r = t.query(8);
        assert(r.empty());
    }

    return 0;
}
