#include <bits/stdc++.h>
using namespace std;

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
};

class IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        vector<Interval> ints;
        vector<unique_ptr<Node>> children;
        Node(int l, int h) : lo(l), hi(h), maxHi(h) {}
    };
    unique_ptr<Node> root;

    static void insert(Node*& node, const Interval& iv) {
        if (!node) {
            node = make_unique<Node>(iv.lo, iv.hi);
            node->ints.push_back(iv);
            return;
        }
        node->maxHi = max(node->maxHi, iv.hi);
        // If the interval is fully contained within this node's range, store here
        if (iv.lo >= node->lo && iv.hi <= node->hi) {
            node->ints.push_back(iv);
            return;
        }
        // Determine which children to recurse into
        // Children split at midpoint of [lo, hi]
        int mid = node->lo + (node->hi - node->lo) / 2;
        if (iv.hi <= mid) {
            insert(node->children.empty() ? (node->children.push_back(make_unique<Node>(node->lo, mid)), node->children[0]) : findChild(node, node->lo, mid, iv), iv);
        } else if (iv.lo > mid) {
            insert(node->children.empty() ? (node->children.push_back(make_unique<Node>(mid + 1, node->hi)), node->children[0]) : findChild(node, mid + 1, node->hi, iv), iv);
        } else {
            // Spans across midpoint - store at this node
            node->ints.push_back(iv);
        }
    }

    static Node* findChild(Node* node, int lo, int hi, const Interval& iv) {
        for (auto& c : node->children) {
            if (iv.lo <= c->hi && iv.hi >= c->lo) {
                // Check which child this interval belongs to
                int cmid = c->lo + (c->hi - c->lo) / 2;
                if (hi <= cmid) return c.get();
                if (lo > cmid) return c.get();
            }
        }
        // Should not reach here in correct usage
        return node->children[0].get();
    }

    static void query(const Node* node, int pt, vector<Interval>& out) {
        if (!node) return;
        if (node->maxHi < pt) return; // no interval in subtree can overlap
        for (auto& iv : node->ints) {
            if (iv.lo <= pt && pt <= iv.hi) out.push_back(iv);
        }
        for (auto& c : node->children) {
            if (c && c->maxHi >= pt && pt >= c->lo && pt <= c->hi) {
                query(c.get(), pt, out);
            }
        }
    }

    static bool removeInterval(Node*& node, const Interval& target) {
        if (!node) return false;
        bool removed = false;
        auto it = find(node->ints.begin(), node->ints.end(), target);
        if (it != node->ints.end()) {
            node->ints.erase(it);
            removed = true;
        }
        for (auto& c : node->children) {
            if (removeInterval(c.get(), target)) removed = true;
        }
        // Recompute maxHi
        int mx = node->lo == node->hi ? node->hi : (node->ints.empty() ? numeric_limits<int>::min() : *max_element(node->ints.begin(), node->ints.end(), [](const Interval& a, const Interval& b){ return a.hi < b.hi; }));
        if (!node->ints.empty()) mx = max(mx, (*max_element(node->ints.begin(), node->ints.end(), [](const Interval& a, const Interval& b){ return a.hi < b.hi; })).hi);
        for (auto& c : node->children) {
            if (c) mx = max(mx, c->maxHi);
        }
        node->maxHi = mx;
        return removed;
    }

    static void pruneEmpty(Node*& node) {
        if (!node) return;
        for (auto& c : node->children) pruneEmpty(c.get());
        // Remove empty children
        node->children.erase(
            remove_if(node->children.begin(), node->children.end(),
                      [](const unique_ptr<Node>& c) { return c->ints.empty() && c->children.empty(); }),
            node->children.end());
        // Recompute maxHi
        int mx = numeric_limits<int>::min();
        if (!node->ints.empty())
            mx = max(mx, (*max_element(node->ints.begin(), node->ints.end(), [](const Interval& a, const Interval& b){ return a.hi < b.hi; })).hi);
        for (auto& c : node->children) mx = max(mx, c->maxHi);
        node->maxHi = mx;
    }

public:
    IntervalTree() = default;

    void insert(const Interval& iv) {
        if (!root) {
            root = make_unique<Node>(iv.lo, iv.hi);
            root->ints.push_back(iv);
        } else {
            insert(root.get(), iv);
        }
    }

    void erase(const Interval& iv) {
        if (!root) return;
        removeInterval(root.get(), iv);
        pruneEmpty(root);
        if (root->ints.empty() && root->children.empty()) root.reset();
    }

    vector<Interval> query(int pt) const {
        vector<Interval> result;
        query(root.get(), pt, result);
        return result;
    }
};

int main() {
    // Empty tree query
    {
        IntervalTree t;
        auto r = t.query(5);
        assert(r.empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 8});
        t.insert({10, 15});
        t.insert({3, 4});

        auto r = t.query(3);
        // [1,5], [2,8], [3,4] overlap point 3
        assert(r.size() == 3);

        auto r2 = t.query(10);
        // [10,15] overlaps point 10
        assert(r2.size() == 1);

        auto r3 = t.query(6);
        // [2,8] overlaps point 6
        assert(r3.size() == 1);

        auto r4 = t.query(100);
        assert(r4.empty());
    }

    // Touching endpoints (closed intervals)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 6});
        t.insert({6, 10});

        auto r = t.query(3);
        // [1,3] and [3,6] both contain point 3
        assert(r.size() == 2);

        auto r2 = t.query(6);
        assert(r2.size() == 2);
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 8});
        t.insert({3, 4});

        auto r = t.query(4);
        assert(r.size() == 3);

        t.erase({3, 4});

        auto r2 = t.query(4);
        assert(r2.size() == 2);

        t.erase({1, 5});
        t.erase({2, 8});
        auto r3 = t.query(4);
        assert(r3.empty());
    }

    // Many intervals
    {
        IntervalTree t;
        for (int i = 0; i < 50; i++) {
            t.insert({i, i + 10});
        }
        // Point 5 should be covered by [0,10]..[5,15] => intervals with lo<=5 and hi>=5
        auto r = t.query(5);
        int expected = 0;
        for (int i = 0; i < 50; i++) {
            if (i <= 5 && i + 10 >= 5) expected++;
        }
        assert((int)r.size() == expected);
    }

    // Erase all, then query empty
    {
        IntervalTree t;
        t.insert({5, 10});
        t.erase({5, 10});
        assert(t.query(7).empty());
    }

    assert(true);
    cout << "All tests passed.\n";
    return 0;
}
