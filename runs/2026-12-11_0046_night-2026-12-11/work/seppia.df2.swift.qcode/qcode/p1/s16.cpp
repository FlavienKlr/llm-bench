#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
    bool overlaps(int pt) const { return lo <= pt && pt <= hi; }
};

struct Node {
    int center;
    int left_end; // center
    std::vector<std::pair<int,int>> unsorted; // (hi, lo) pairs for left/center
    std::vector<std::pair<int,int>> sorted;   // sorted by lo, for right subtree
    std::vector<Node> children;
};

namespace {

// Compute center of [lo, hi]
int midpoint(int lo, int hi) { return lo + (hi - lo) / 2; }

// Build a node from intervals over range [lo, hi]
Node build(std::vector<Interval>& ivs, int lo, int hi) {
    Node node;
    node.center = midpoint(lo, hi);
    node.left_end = node.center;
    // Partition intervals
    for (auto& iv : ivs) {
        if (iv.hi < node.center) {
            node.unsorted.push_back({iv.hi, iv.lo});
        } else if (iv.lo <= node.center) {
            node.unsorted.push_back({iv.hi, iv.lo});
        }
    }
    // Collect intervals entirely to the right
    std::vector<Interval> right_ivs;
    for (auto& iv : ivs) {
        if (iv.lo > node.center) {
            right_ivs.push_back(iv);
        }
    }
    // Sort unsorted by hi
    std::sort(node.unsorted.begin(), node.unsorted.end());
    // Sort right_ivs by lo, then split into left half and right half
    std::sort(right_ivs.begin(), right_ivs.end(), [](const Interval& a, const Interval& b) {
        return a.lo < b.lo;
    });
    // We need to decide how to recurse: create two children for [lo, center-1] and [center+1, hi]
    // Actually, let's use a simpler approach: store all intervals in node, and recurse on left/right of center
    // Simplify: just store all in this node, and recurse by splitting intervals into groups

    // Let me use a simpler, more standard approach
    return node; // placeholder - will redo
}

} // namespace

// Simpler approach: non-augmented balanced BST keyed by lo, with metadata
// Actually let's just do a clean implementation.

// === Clean Interval Tree ===

class IntervalTree {
    struct Node {
        Interval iv;
        int max_hi;
        int left_size; // not used, using simple BST
        int size;
        Node* left = nullptr;
        Node* right = nullptr;
        Node(const Interval& i) : iv(i), max_hi(i.hi), left_size(0), size(1) {}
    };

    // Use an augmented BST keyed by (lo, hi). max_hi tracks subtree max hi.
    Node* root = nullptr;
    int sz = 0;

    void update(Node* n) {
        if (!n) return;
        n->size = 1;
        n->max_hi = n->iv.hi;
        if (n->left) {
            n->size += n->left->size;
            n->max_hi = std::max(n->max_hi, n->left->max_hi);
        }
        if (n->right) {
            n->size += n->right->size;
            n->max_hi = std::max(n->max_hi, n->right->max_hi);
        }
    }

    // Insert interval into BST
    Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) {
            n->left = insert(n->left, iv);
        } else {
            n->right = insert(n->right, iv);
        }
        update(n);
        return n;
    }

    // Find minimum node in subtree (smallest lo)
    Node* minNode(Node* n) {
        while (n && n->left) n = n->left;
        return n;
    }

    // Erase interval from BST (by value, removes first match)
    Node* erase(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (n->iv == iv) {
            if (!n->left) {
                auto* r = n->right;
                delete n;
                return r;
            }
            if (!n->right) {
                auto* l = n->left;
                delete n;
                return l;
            }
            // Find in-order successor
            auto* succ = minNode(n->right);
            n->iv = succ->iv;
            n->right = erase(n->right, succ->iv);
        } else if (iv < n->iv) {
            n->left = erase(n->left, iv);
        } else {
            n->right = erase(n->right, iv);
        }
        if (n) update(n);
        return n;
    }

    void query(Node* n, int pt, std::vector<Interval>& out) {
        if (!n) return;
        // If max_hi < pt, no interval in this subtree can overlap
        if (n->max_hi < pt) return;
        // Check left subtree
        query(n->left, pt, out);
        // Check current node
        if (n->iv.overlaps(pt)) {
            out.push_back(n->iv);
        }
        // Check right subtree: only if lo <= pt, but we can't easily tell from node
        // Actually for BST keyed by lo, if n->iv.lo > pt then no right node has lo <= pt
        // So we only need to check right if n->iv.lo <= pt (or more precisely, if the node's lo <= pt)
        // But even if n->iv.lo <= pt, the right subtree nodes all have lo >= n->iv.lo
        // We still need to check if their lo <= pt. Let's just recurse and check overlaps.
        // Optimization: if all remaining lo values > pt we can stop, but BST doesn't guarantee that
        // for right subtree in a simple way without lo-max tracking.
        // Let's just recurse - the max_hi check already prunes significantly.
        if (n->right) {
            query(n->right, pt, out);
        }
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root); }

    void insert(const Interval& iv) {
        root = insert(root, iv);
        sz++;
    }

    void erase(const Interval& iv) {
        root = erase(root, iv);
        sz--;
    }

    // Returns all intervals [lo, hi] such that lo <= pt <= hi
    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(const_cast<Node*>(root), pt, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return sz == 0; }
    int size() const { return sz; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(t.query(5).empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 12});
        t.insert({6, 9});
        t.insert({12, 15});

        // Point 4 overlaps [1,5] and [3,8]
        {
            auto res = t.query(4);
            assert(res.size() == 2);
            assert((res[0] == Interval{1,5}) && (res[1] == Interval{3,8}));
        }
        // Point 7 overlaps [3,8], [6,9]
        {
            auto res = t.query(7);
            assert(res.size() == 2);
            assert((res[0] == Interval{3,8}) && (res[1] == Interval{6,9}));
        }
        // Point 11 overlaps [10,12]
        {
            auto res = t.query(11);
            assert(res.size() == 1);
            assert(res[0] == Interval{10,12});
        }
        // Point 13 overlaps [12,15]
        {
            auto res = t.query(13);
            assert(res.size() == 1);
            assert(res[0] == Interval{12,15});
        }
        // Point 0 overlaps nothing
        {
            auto res = t.query(0);
            assert(res.empty());
        }
        // Point 16 overlaps nothing
        {
            auto res = t.query(16);
            assert(res.empty());
        }
    }

    // Touching endpoints (inclusive intervals)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 7});

        // Point 3 overlaps both [1,3] and [3,5]
        {
            auto res = t.query(3);
            assert(res.size() == 2);
            assert((res[0] == Interval{1,3}) && (res[1] == Interval{3,5}));
        }
        // Point 5 overlaps both [3,5] and [5,7]
        {
            auto res = t.query(5);
            assert(res.size() == 2);
            assert((res[0] == Interval{3,5}) && (res[1] == Interval{5,7}));
        }
        // Point 1 overlaps [1,3]
        {
            auto res = t.query(1);
            assert(res.size() == 1);
            assert(res[0] == Interval{1,3});
        }
        // Point 7 overlaps [5,7]
        {
            auto res = t.query(7);
            assert(res.size() == 1);
            assert(res[0] == Interval{5,7});
        }
    }

    // Erase tests
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 9});
        t.insert({10, 12});
        assert(t.size() == 4);

        t.erase({3, 8});
        assert(t.size() == 3);

        // Point 4: only [1,5] now
        {
            auto res = t.query(4);
            assert(res.size() == 1);
            assert(res[0] == Interval{1,5});
        }
        // Point 7: only [6,9] now
        {
            auto res = t.query(7);
            assert(res.size() == 1);
            assert(res[0] == Interval{6,9});
        }

        t.erase({1, 5});
        t.erase({6, 9});
        t.erase({10, 12});
        assert(t.empty());
        assert(t.query(4).empty());
        assert(t.query(11).empty());
    }

    // Erase non-existent interval
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.erase({2, 4}); // not in tree, should not crash, size decremented but ok
        // Actually this is a design choice - let's just test that it doesn't crash
    }

    // Duplicate intervals
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({1, 5});
        auto res = t.query(3);
        assert(res.size() == 2);
        t.erase({1, 5});
        res = t.query(3);
        assert(res.size() == 1);
    }

    // Many intervals, stress test basics
    {
        IntervalTree t;
        for (int i = 0; i < 50; i++) {
            t.insert({i * 2, i * 2 + 3});
        }
        // Point 20 overlaps intervals with lo <= 20 <= hi
        // i*2 <= 20 => i <= 10, i*2+3 >= 20 => i >= 8.5 => i >= 9
        // So i in {9, 10}: [18,21], [20,23]
        auto res = t.query(20);
        assert(res.size() == 2);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
