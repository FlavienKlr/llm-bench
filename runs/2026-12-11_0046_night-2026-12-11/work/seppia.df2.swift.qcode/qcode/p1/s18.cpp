#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    int max_end;
    std::vector<Interval> ints;
    Node* left;
    Node* right;
    Node(const Interval& iv) : max_end(iv.hi), ints{iv}, left(nullptr), right(nullptr) {}
    ~Node() { delete left; delete right; }
};

class IntervalTree {
    Node* root_;
    static int maxEnd(const Node* n) { return n ? n->max_end : -2147483647; }
    static void update(Node* n) {
        n->max_end = maxEnd(n->left);
        n->max_end = std::max(n->max_end, maxEnd(n->right));
        for (auto& iv : n->ints) n->max_end = std::max(n->max_end, iv.hi);
    }
    Node* insert_(Node* node, Interval iv) {
        if (!node) return new Node(iv);
        int mid = node->ints[node->ints.size() / 2].lo;
        if (iv.lo <= mid) {
            node->left = insert_(node->left, iv);
        } else {
            node->right = insert_(node->right, iv);
        }
        update(node);
        return node;
    }
    Node* erase_(Node* node, Interval iv) {
        if (!node) return nullptr;
        int mid = node->ints[node->ints.size() / 2].lo;
        if (iv.lo <= mid) {
            node->left = erase_(node->left, iv);
        } else {
            node->right = erase_(node->right, iv);
        }
        for (auto& ex : node->ints) {
            if (ex == iv) {
                node->ints.erase(std::find(node->ints.begin(), node->ints.end(), ex));
                break;
            }
        }
        if (!node->left && !node->right && node->ints.empty()) {
            delete node;
            return nullptr;
        }
        update(node);
        return node;
    }
    void query_(const Node* node, int point, std::vector<Interval>& res) const {
        if (!node) return;
        if (node->max_end < point) return;
        for (auto& iv : node->ints) {
            if (iv.lo <= point && iv.hi >= point) res.push_back(iv);
        }
        if (!node->left || point <= node->ints[node->ints.size() / 2].lo) query_(node->left, point, res);
        if (!node->right || point > node->ints[node->ints.size() / 2].lo) query_(node->right, point, res);
    }
    void clear_(Node* n) { delete n; }

public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { clear_(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) { root_ = insert_(root_, iv); }
    void erase(Interval iv) { root_ = erase_(root_, iv); }
    std::vector<Interval> query(int point) const {
        std::vector<Interval> res;
        query_(root_, point, res);
        std::sort(res.begin(), res.end());
        return res;
    }
    bool empty() const { return !root_; }
    void clear() { clear_(root_); root_ = nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({0, 2});
        assert(!t.empty());

        auto q = t.query(4);
        // [1,5] and [3,8] overlap 4
        assert(q.size() == 2);
        assert((q[0] == Interval{1,5} && q[1] == Interval{3,8}));

        q = t.query(7);
        // [3,8] and [6,10]
        assert(q.size() == 2);
        assert((q[0] == Interval{3,8} && q[1] == Interval{6,10}));

        q = t.query(0);
        // [0,2] and [1,5]
        assert(q.size() == 2);
        assert((q[0] == Interval{0,2} && q[1] == Interval{1,5}));
    }

    // Touching endpoints (closed intervals: [1,5] overlaps point 5)
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 9});
        auto q = t.query(5);
        assert(q.size() == 2);

        q = t.query(6);
        assert(q.size() == 1);
        assert(q[0] == Interval{5,9});
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.erase({3, 8});
        auto q = t.query(4);
        assert(q.size() == 1);
        assert(q[0] == Interval{1,5});

        q = t.query(7);
        assert(q.size() == 1);
        assert(q[0] == Interval{6,10});
    }

    // No results
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({10, 20});
        assert(t.query(7).empty());
    }

    // Clear
    {
        IntervalTree t;
        t.insert({1, 10});
        t.clear();
        assert(t.empty());
        assert(t.query(5).empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
