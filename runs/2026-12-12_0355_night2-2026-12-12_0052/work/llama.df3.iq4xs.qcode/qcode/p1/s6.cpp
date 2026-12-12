#include <iostream>
#include <vector>
#include <algorithm>
#include <cassert>
#include <queue>
#include <limits>

// Interval tree node for a centred interval tree
struct Node {
    int center;
    int low, high;
    std::vector<int> intervals; // [low, high] pairs stored as start in intervals, end encoded as intervals[i]*2 + side (side: 0 = left, 1 = right)
    // We store intervals as encoded values to simplify
    // Actually let's store pairs directly
    std::vector<std::pair<int,int>> ivs;
    std::vector<Node*> left, right;
    int size; // number of intervals in subtree

    Node(int c) : center(c), low(std::numeric_limits<int>::max()),
                  high(std::numeric_limits<int>::min()), size(0) {}
};

class IntervalTree {
    Node* root;
    std::vector<int> points;

    // Find the median point to center subtrees around
    int findCenter(std::vector<std::pair<int,int>>& ivs, const std::vector<int>& pts, int lo, int hi) {
        int mid = (lo + hi) / 2;
        return pts[mid];
    }

    Node* build(std::vector<std::pair<int,int>>& ivs, int lo, int hi) {
        if (lo > hi) return nullptr;
        // Sort by left endpoint
        std::sort(ivs.begin() + lo, ivs.begin() + hi + 1);
        int center = findCenter(ivs, points, lo, hi);

        Node* node = new Node(center);
        node->ivs.reserve(hi - lo + 1);

        std::vector<std::pair<int,int>> leftIvs, rightIvs;

        for (int i = lo; i <= hi; i++) {
            auto& iv = ivs[i];
            if (iv.second < center) {
                leftIvs.push_back(iv);
            } else if (iv.first > center) {
                rightIvs.push_back(iv);
            } else {
                // straddles center
                node->ivs.push_back(iv);
                node->low = std::min(node->low, iv.first);
                node->high = std::max(node->high, iv.second);
            }
        }

        node->size = node->ivs.size();
        node->left.push_back(build(leftIvs, 0, (int)leftIvs.size() - 1));
        node->right.push_back(build(rightIvs, 0, (int)rightIvs.size() - 1));
        return node;
    }

    void insertNode(Node*& node, int l, int r) {
        if (!node) return;
        if (l > node->center) {
            insertNode(node->right[0], l, r);
        } else if (r < node->center) {
            insertNode(node->left[0], l, r);
        } else {
            node->ivs.push_back({l, r});
            node->low = std::min(node->low, l);
            node->high = std::max(node->high, r);
            node->size++;
        }
    }

    // For a simpler dynamic approach, we just rebuild on insert
    // Let's use a different approach: store all intervals and rebuild

    std::vector<std::pair<int,int>> allIvs;
    Node* buildTree() {
        if (allIvs.empty()) return nullptr;
        // Collect all distinct endpoints
        points.clear();
        for (auto& p : allIvs) {
            points.push_back(p.first);
            points.push_back(p.second);
        }
        std::sort(points.begin(), points.end());
        points.erase(std::unique(points.begin(), points.end()), points.end());

        std::vector<std::pair<int,int>> sorted = allIvs;
        return build(sorted, 0, (int)sorted.size() - 1);
    }

    void free(Node* n) {
        if (!n) return;
        for (auto* c : n->left) free(c);
        for (auto* c : n->right) free(c);
        delete n;
    }

    void queryNode(Node* node, int pt, std::vector<std::pair<int,int>>& result) {
        if (!node) return;
        // Check intervals stored at this node
        for (auto& iv : node->ivs) {
            if (iv.first <= pt && pt <= iv.second) {
                result.push_back(iv);
            }
        }
        // Search left subtree: only if pt < center, intervals there can overlap pt
        // Intervals in left subtree have high < center, but we need those with high >= pt
        for (auto* child : node->left) {
            if (child && child->high >= pt) {
                querySubtree(child, pt, result);
            }
        }
        // Search right subtree: intervals with low > center
        for (auto* child : node->right) {
            if (child && child->low <= pt) {
                querySubtree(child, pt, result);
            }
        }
    }

    void querySubtree(Node* node, int pt, std::vector<std::pair<int,int>>& result) {
        if (!node) return;
        if (node->low > pt || node->high < pt) return;
        for (auto& iv : node->ivs) {
            if (iv.first <= pt && pt <= iv.second) {
                result.push_back(iv);
            }
        }
        for (auto* child : node->left) querySubtree(child, pt, result);
        for (auto* child : node->right) querySubtree(child, pt, result);
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { free(root); }

    void insert(int l, int r) {
        allIvs.push_back({l, r});
        free(root);
        root = buildTree();
    }

    void erase(int l, int r) {
        auto it = std::find(allIvs.begin(), allIvs.end(), std::make_pair(l, r));
        if (it != allIvs.end()) {
            allIvs.erase(it);
        }
        free(root);
        root = buildTree();
    }

    std::vector<std::pair<int,int>> query(int pt) {
        std::vector<std::pair<int,int>> result;
        queryNode(root, pt, result);
        std::sort(result.begin(), result.end());
        return result;
    }

    bool empty() { return allIvs.empty(); }
    size_t size() { return allIvs.size(); }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(5).empty());

    // Insert some intervals
    t.insert(1, 10);
    t.insert(3, 7);
    t.insert(8, 15);
    t.insert(20, 25);

    // Query overlapping point 5: should get [1,10] and [3,7]
    auto res = t.query(5);
    assert(res.size() == 2);
    assert(res[0] == std::make_pair(1, 10));
    assert(res[1] == std::make_pair(3, 7));

    // Query point 10: [1,10] and [8,15] (touching endpoint)
    res = t.query(10);
    assert(res.size() == 2);

    // Query point 8: [1,10], [3,7] no, [8,15]
    // [3,7] does NOT contain 8
    res = t.query(8);
    assert(res.size() == 2); // [1,10] and [8,15]
    // Check [8,15] is present
    bool found815 = false, found110 = false;
    for (auto& p : res) {
        if (p == std::make_pair(8,15)) found815 = true;
        if (p == std::make_pair(1,10)) found110 = true;
    }
    assert(found815 && found110);

    // Query point 20: [20,25] (touching endpoint)
    res = t.query(20);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(20, 25));

    // Query point 100: nothing
    res = t.query(100);
    assert(res.empty());

    // Erase [3,7]
    t.erase(3, 7);
    assert(t.size() == 3);
    res = t.query(5);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(1, 10));

    // Erase [20,25]
    t.erase(20, 25);
    res = t.query(22);
    assert(res.empty());

    // Touching endpoint: single-point interval
    IntervalTree t2;
    t2.insert(5, 5);
    res = t2.query(5);
    assert(res.size() == 1);
    res = t2.query(4);
    assert(res.empty());
    res = t2.query(6);
    assert(res.empty());

    std::cout << "All tests passed." << std::endl;
    return 0;
}
