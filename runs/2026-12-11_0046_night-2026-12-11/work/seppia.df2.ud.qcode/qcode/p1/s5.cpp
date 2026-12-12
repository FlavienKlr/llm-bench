#include <algorithm>
#include <cassert>
#include <iostream>
#include <set>
#include <vector>
#include <utility>

struct IntervalTree {
    using Interval = std::pair<int, int>; // [lo, hi]

    struct Node {
        Interval iv;
        int maxEnd;
        Node(const Interval& i) : iv(i), maxEnd(i.second) {}
    };

    // Root node; use sentinel-based approach with a set
    std::set<Interval, std::function<bool(const Interval&, const Interval&)>> intervals;

    // We'll use a simpler approach: store intervals in a set sorted by start,
    // and maintain a "max end" structure for pruning.
    // Actually let's implement a classic interval tree with a centered-point approach.

    struct ITNode {
        Interval iv;
        int maxEnd;
        int center;
        std::vector<std::unique_ptr<ITNode>> children; // left, right

        ITNode(const Interval& i, int lo, int hi)
            : iv(i), maxEnd(i.second), center((lo + hi) / 2) {}
    };

    std::unique_ptr<ITNode> root;

    void updateMax(ITNode* node) {
        if (!node) return;
        node->maxEnd = node->iv.second;
        for (auto& c : node->children) {
            if (c) node->maxEnd = std::max(node->maxEnd, c->maxEnd);
        }
    }

    void insert(ITNode*& node, const Interval& iv, int lo, int hi) {
        if (!node) {
            node = std::make_unique<ITNode>(iv, lo, hi);
            return;
        }
        node->maxEnd = std::max(node->maxEnd, iv.second);
        int mid = (lo + hi) / 2;
        // Recompute center relative to current range
        int center = mid;
        if (iv.first <= center && iv.second >= center) {
            // Overlaps center: store here
            return;
        }
        // This approach won't work well; let me use a different interval tree design.
    }
};

// Let me use a cleaner approach: augment the set-based approach
// Actually, let me implement a proper augmented BST interval tree.

struct ITR {
    using Interval = std::pair<int, int>;

    struct Node {
        Interval iv;
        int maxEnd;
        Node* left;
        Node* right;
        Node(const Interval& i) : iv(i), maxEnd(i.second), left(nullptr), right(nullptr) {}
    };

    // BST sorted by iv.first; augmented with maxEnd
    Node* root = nullptr;

    static void fix(Node* n) {
        if (!n) return;
        n->maxEnd = n->iv.second;
        if (n->left) n->maxEnd = std::max(n->maxEnd, n->left->maxEnd);
        if (n->right) n->maxEnd = std::max(n->maxEnd, n->right->maxEnd);
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv.first < node->iv.first) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxEnd = std::max(node->maxEnd, iv.second);
        return node;
    }

    Node* minimum(Node* node) {
        while (node && node->left) node = node->left;
        return node;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < node->iv) {
            node->left = erase(node->left, iv);
        } else if (node->iv < iv) {
            node->right = erase(node->right, iv);
        } else {
            // Found node to erase
            if (!node->left) {
                auto* r = node->right;
                delete node;
                return r;
            }
            if (!node->right) {
                auto* l = node->left;
                delete node;
                return l;
            }
            // Two children: find successor
            Node* succ = minimum(node->right);
            node->iv = succ->iv;
            node->maxEnd = succ->maxEnd;
            node->right = erase(node->right, succ->iv);
        }
        if (node) fix(node);
        return node;
    }

    // Query all intervals overlapping point p (interval [p,p])
    void query(Node* node, int p, std::vector<Interval>& result) {
        if (!node) return;
        if (node->maxEnd < p) return; // prune: no interval in subtree ends >= p
        query(node->left, p, result);
        if (node->iv.first <= p && p <= node->iv.second) {
            result.push_back(node->iv);
        }
        // Only go right if iv.first could still contain or be <= p
        if (!node->right || node->right->iv.first > p) {
            // We still need to check right subtree in case of intervals starting <= p
            // Actually if right->iv.first > p, no interval there has first <= p... 
            // But wait, we need intervals where first <= p and second >= p.
            // If right subtree's minimum first > p, we can prune.
            // Since BST is sorted by first, all in right subtree have first > node->iv.first.
            // We can't easily prune unless we check maxEnd.
        }
        query(node->right, p, result);
    }

    std::vector<Interval> queryPoint(int p) {
        std::vector<Interval> result;
        // Pruning: if the whole tree's maxEnd < p, nothing overlaps
        if (root && root->maxEnd >= p) {
            query(root, p, result);
        }
        std::sort(result.begin(), result.end());
        return result;
    }

    void insert(const Interval& iv) { root = insert(root, iv); }

    void erase(const Interval& iv) { root = erase(root, iv); }

    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }
    void clear() { clear(root); root = nullptr; }
};

int main() {
    // Test empty tree
    {
        ITR t;
        auto res = t.queryPoint(0);
        assert(res.empty());
    }

    // Basic insert and query
    {
        ITR t;
        t.insert({10, 20});
        t.insert({15, 25});
        t.insert({5, 12});
        t.insert({30, 40});

        // Point 10: overlaps [5,12] and [10,20] and [15,25]? No, [15,25] doesn't contain 10.
        auto res = t.queryPoint(10);
        assert(res.size() == 2); // [5,12], [10,20]

        // Point 20: overlaps [10,20] and [15,25]
        res = t.queryPoint(20);
        assert(res.size() == 2); // [10,20], [15,25]

        // Point 5: overlaps [5,12] and [10,20]? No, 5 < 10. Only [5,12]
        res = t.queryPoint(5);
        assert(res.size() == 1); // [5,12]

        // Point 25: overlaps [15,25] and [10,20]? No. Only [15,25]
        res = t.queryPoint(25);
        assert(res.size() == 1); // [15,25]

        // Point 30: overlaps [30,40]
        res = t.queryPoint(30);
        assert(res.size() == 1);

        // Point 3: no overlap
        res = t.queryPoint(3);
        assert(res.empty());

        // Point 41: no overlap
        res = t.queryPoint(41);
        assert(res.empty());
    }

    // Touching endpoints
    {
        ITR t;
        t.insert({1, 5});
        t.insert({5, 10});
        t.insert({10, 15});

        auto res = t.queryPoint(5);
        assert(res.size() == 2); // [1,5] and [5,10]

        res = t.queryPoint(10);
        assert(res.size() == 2); // [5,10] and [10,15]

        res = t.queryPoint(1);
        assert(res.size() == 1);

        res = t.queryPoint(15);
        assert(res.size() == 1);
    }

    // Erase
    {
        ITR t;
        t.insert({1, 10});
        t.insert({5, 15});
        t.insert({20, 30});

        auto res = t.queryPoint(7);
        assert(res.size() == 2);

        t.erase({5, 15});

        res = t.queryPoint(7);
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(1, 10));

        t.erase({1, 10});
        t.erase({20, 30});

        res = t.queryPoint(7);
        assert(res.empty());

        res = t.queryPoint(25);
        assert(res.empty());
    }

    // Multiple duplicates
    {
        ITR t;
        t.insert({3, 7});
        t.insert({3, 7});

        auto res = t.queryPoint(5);
        assert(res.size() == 2);

        t.erase({3, 7});
        res = t.queryPoint(5);
        assert(res.size() == 1);

        t.erase({3, 7});
        res = t.queryPoint(5);
        assert(res.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
