#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>
using namespace std;

// Interval tree over [lo, hi]
struct Interval {
    int lo, hi;
    int id; // to distinguish duplicates in tests
};

struct Node {
    int lo, hi, maxHi;
    vector<Interval> ints;
    Node* left;
    Node* right;
    Node(int l, int h, const Interval& iv) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {
        ints.push_back(iv);
    }
};

static int nodeMaxHi(const Node* n) {
    int m = n ? n->maxHi : INT32_MIN;
    return m;
}

static void updateMax(Node* n) {
    if (!n) return;
    n->maxHi = n->hi;
    for (auto& iv : n->ints) n->maxHi = max(n->maxHi, iv.hi);
    if (n->left)  n->maxHi = max(n->maxHi, n->left->maxHi);
    if (n->right) n->maxHi = max(n->maxHi, n->right->maxHi);
}

static Node* makeNode(const Interval& iv, vector<Node*>& pool) {
    pool.push_back(new Node(iv.lo, iv.hi, iv));
    return pool.back();
}

// Insert into subtree rooted at 'sub'. Returns (possibly new) root pointer.
static Node* insertHelper(Node* sub, const Interval& iv, int depth, vector<Node*>& pool) {
    if (!sub) return makeNode(iv, pool);

    // Decide direction: compare midpoint of sub's range
    int mid = sub->lo + (sub->hi - sub->lo) / 2;

    if (iv.lo <= mid && iv.hi >= mid) {
        // Overlaps the splitting value – store here
        sub->ints.push_back(iv);
    } else if (iv.hi < mid) {
        if (!sub->left) sub->left = makeNode(iv, pool);
        else insertHelper(sub->left, iv, depth + 1, pool);
    } else {
        if (!sub->right) sub->right = makeNode(iv, pool);
        else insertHelper(sub->right, iv, depth + 1, pool);
    }
    updateMax(sub);
    return sub;
}

class IntervalTree {
    Node* root = nullptr;
    vector<Node*> pool;
public:
    ~IntervalTree() { for (auto p : pool) delete p; }

    void insert(const Interval& iv) {
        root = insertHelper(root, iv, 0, pool);
    }

    // Collect ids of all intervals overlapping point q (inclusive)
    void queryPoint(int q, vector<int>& out) const {
        queryPointHelper(root, q, out);
    }

    // Erase: returns true if found & removed
    bool erase(const Interval& iv) {
        bool removed = false;
        root = eraseHelper(root, iv, removed);
        if (root) updateMax(root);
        return removed;
    }

    bool empty() const { return root == nullptr; }

private:
    void queryPointHelper(const Node* sub, int q, vector<int>& out) const {
        if (!sub) return;
        if (nodeMaxHi(sub) < q) return; // all intervals end before q
        for (auto& iv : sub->ints) {
            if (iv.lo <= q && iv.hi >= q) out.push_back(iv.id);
        }
        if (sub->left && sub->lo <= q) queryPointHelper(sub->left, q, out);
        if (sub->right && q >= sub->lo) queryPointHelper(sub->right, q, out);
    }

    Node* eraseHelper(Node* sub, const Interval& iv, bool& removed) {
        if (!sub) return nullptr;

        int mid = sub->lo + (sub->hi - sub->lo) / 2;

        // Try removing from this node's list first
        for (size_t i = 0; i < sub->ints.size(); ++i) {
            if (sub->ints[i].lo == iv.lo && sub->ints[i].hi == iv.hi) {
                sub->ints.erase(sub->ints.begin() + i);
                removed = true;
                break;
            }
        }
        if (removed) { updateMax(sub); return sub; }

        if (iv.hi < mid) {
            sub->left = eraseHelper(sub->left, iv, removed);
        } else if (iv.lo > mid) {
            sub->right = eraseHelper(sub->right, iv, removed);
        } else {
            // Interval overlaps mid, could be in either subtree
            sub->left = eraseHelper(sub->left, iv, removed);
            if (!removed) sub->right = eraseHelper(sub->right, iv, removed);
        }
        updateMax(sub);
        return sub;
    }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    vector<int> res;
    t.queryPoint(5, res);
    assert(res.empty());

    // Insert intervals
    t.insert({1, 5, 1});
    t.insert({2, 7, 2});
    t.insert({8, 10, 3});
    t.insert({12, 15, 4});
    t.insert({3, 4, 5});
    assert(!t.empty());

    // Query point 3: overlaps [1,5], [2,7], [3,4]
    res.clear();
    t.queryPoint(3, res);
    sort(res.begin(), res.end());
    assert((res == vector<int>{1, 2, 5}));

    // Query point 7: overlaps [2,7] (touching endpoint)
    res.clear();
    t.queryPoint(7, res);
    sort(res.begin(), res.end());
    assert((res == vector<int>{2}));

    // Query point 9: overlaps [8,10]
    res.clear();
    t.queryPoint(9, res);
    sort(res.begin(), res.end());
    assert((res == vector<int>{3}));

    // Query point 11: no overlap
    res.clear();
    t.queryPoint(11, res);
    assert(res.empty());

    // Query point 15: touching endpoint of [12,15]
    res.clear();
    t.queryPoint(15, res);
    sort(res.begin(), res.end());
    assert((res == vector<int>{4}));

    // Erase [2,7]
    bool ok = t.erase({2, 7, 2});
    assert(ok);

    // Query point 3 again: should only have [1,5] and [3,4]
    res.clear();
    t.queryPoint(3, res);
    sort(res.begin(), res.end());
    assert((res == vector<int>{1, 5}));

    // Erase non-existent
    ok = t.erase({100, 200, 99});
    assert(!ok);

    // Erase all remaining
    t.erase({1, 5, 1});
    t.erase({8, 10, 3});
    t.erase({12, 15, 4});
    t.erase({3, 4, 5});

    // All erased, tree should return nothing
    res.clear();
    t.queryPoint(5, res);
    assert(res.empty());

    cout << "All tests passed." << endl;
    return 0;
}
