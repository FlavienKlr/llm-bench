#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        return lo < o.lo || (lo == o.lo && hi < o.hi);
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv;
    int maxEnd;
    Node* left;
    Node* right;
    Node(const Interval& i)
        : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root_;
    int maxEnd(Node* n) { return n ? n->maxEnd : INT32_MIN; }
    void pull(Node* n) {
        n->maxEnd = std::max({n->iv.hi, maxEnd(n->left), maxEnd(n->right)});
    }
    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxEnd = std::max(node->maxEnd, iv.hi);
        return node;
    }
    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (node->iv == iv && !(iv < node->iv)) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto l = node->left; delete node; return l; }
            Node* succ = node->right;
            while (succ->left) succ = succ->left;
            node->iv = succ->iv;
            node->right = erase(node->right, succ->iv);
        } else if (iv < node->iv) {
            node->left = erase(node->left, iv);
        } else {
            node->right = erase(node->right, iv);
        }
        if (node) pull(node);
        return node;
    }
    void query(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxEnd < pt) return;
        query(node->left, pt, out);
        if (node->iv.lo <= pt && pt <= node->iv.hi)
            out.push_back(node->iv);
        if (node->iv.lo <= pt)
            query(node->right, pt, out);
    }
    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insert(root_, iv); }

    bool erase(const Interval& iv) {
        if (contains(root_, iv)) { root_ = erase(root_, iv); return true; }
        return false;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root_, pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root_ == nullptr; }

private:
    static bool contains(Node* n, const Interval& iv) {
        while (n) {
            if (n->iv == iv) return true;
            if (iv < n->iv) n = n->left;
            else n = n->right;
        }
        return false;
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(!t.erase(Interval{1, 5}));
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});
        t.insert({0, 1});

        // Point 4: [1,5] and [3,8] overlap
        {
            auto r = t.query(4);
            assert(r.size() == 2);
            assert(r[0] == Interval{1, 5});
            assert(r[1] == Interval{3, 8});
        }
        // Point 0: [0,1] and [1,5] overlap (touching endpoint at 1)
        {
            auto r = t.query(0);
            assert(r.size() == 2);
            assert(r[0] == Interval{0, 1});
            assert(r[1] == Interval{1, 5});
        }
        // Point 1: [0,1], [1,5], [3,8] — [3,8] doesn't cover 1
        {
            auto r = t.query(1);
            assert(r.size() == 2);
            assert(r[0] == Interval{0, 1});
            assert(r[1] == Interval{1, 5});
        }
        // Point 11: no interval covers it
        {
            auto r = t.query(11);
            assert(r.empty());
        }
        // Point 7: [3,8] and [6,10]
        {
            auto r = t.query(7);
            assert(r.size() == 2);
        }
        // Touching endpoint: point 15 is right endpoint of [12,15]
        {
            auto r = t.query(15);
            assert(r.size() == 1);
            assert(r[0] == Interval{12, 15});
        }
        // Touching endpoint: point 5 is right endpoint of [1,5]
        {
            auto r = t.query(5);
            // [1,5], [3,8] both cover 5
            assert(r.size() == 2);
        }
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({2, 5});
        t.insert({4, 8});

        // Query point 6 before erase
        {
            auto r = t.query(6);
            // [1,10], [4,8] cover 6; [2,5] does not
            assert(r.size() == 2);
        }

        // Erase non-existent
        assert(!t.erase({3, 7}));

        // Erase [2,5]
        assert(t.erase(Interval{2, 5}));

        // Query point 3 after erase: [1,10] and [4,8] — [4,8] doesn't cover 3
        {
            auto r = t.query(3);
            assert(r.size() == 1);
            assert(r[0] == Interval{1, 10});
        }

        // Query point 5 after erase
        {
            auto r = t.query(5);
            assert(r.size() == 2);
        }

        // Erase all remaining
        assert(t.erase(Interval{1, 10}));
        assert(t.erase(Interval{4, 8}));
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Single-point intervals
    {
        IntervalTree t;
        t.insert({5, 5});
        t.insert({5, 5});  // duplicate
        assert(t.query(5).size() == 2);
        assert(t.query(4).empty());
        assert(t.query(6).empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
