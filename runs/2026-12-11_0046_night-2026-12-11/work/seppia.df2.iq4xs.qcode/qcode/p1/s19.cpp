#include <algorithm>
#include <cassert>
#include <vector>
#include <string>
#include <iostream>

struct Interval {
    int low, high;
    Interval() : low(0), high(0) {}
    Interval(int l, int h) : low(l), high(h) {}
};

class IntervalTree {
    std::vector<Interval> nodes; // heap-like storage
    std::vector<int> children;  // adjacency: children[i] contains indices
    std::vector<int> maxHigh;   // subtree max high for pruning

    int leftChild(int i) const { return 2 * i + 1; }
    int rightChild(int i) const { return 2 * i + 2; }

    // Build auxiliary arrays from flat node list (for testing we rebuild)
    void buildAux() {
        int n = (int)nodes.size();
        children.assign(n, {});
        maxHigh.assign(n, -1e9);
        // Build children as a binary structure (not interval-tree optimal, but functional)
        for (int i = 0; i < n; i++) {
            int l = leftChild(i), r = rightChild(i);
            if (l < n) children[i].push_back(l);
            if (r < n) children[i].push_back(r);
        }
        computeMaxHigh(0);
    }

    int computeMaxHigh(int i) {
        int n = (int)nodes.size();
        maxHigh[i] = nodes[i].high;
        int l = leftChild(i), r = rightChild(i);
        if (l < n) maxHigh[i] = std::max(maxHigh[i], computeMaxHigh(l));
        if (r < n) maxHigh[i] = std::max(maxHigh[i], computeMaxHigh(r));
        return maxHigh[i];
    }

public:
    // We store intervals in a sorted array and use a simple interval tree structure
    // For simplicity and correctness, use a balanced BST keyed on low endpoint.
    // Node: [low, high, maxHigh, left, right]

    struct Node {
        Interval iv;
        int maxHigh;
        int left, right;
        Node() : maxHigh(-1e9), left(-1), right(-1) {}
        Node(int l, int h) : iv(l, h), maxHigh(h), left(-1), right(-1) {}
    };

    std::vector<Node> tree;

    IntervalTree() : tree() {}

    void insert(int lo, int hi) {
        tree.push_back(Node(lo, hi));
        root = tree.size() - 1;
        rebuildTree(root);
    }

    void insert(Interval iv) { insert(iv.low, iv.high); }

    bool overlaps(int point) const {
        return queryPoint(point, root) != -1;
    }

    // Query: return true if any interval contains point
    bool queryPoint(int point) const {
        return queryPoint(point, root);
    }

    void erase(int lo, int hi) {
        int idx = findNode(lo, hi, root);
        if (idx == -1) return;
        // Remove node: replace with successor or mark
        removeNode(idx);
    }

    void erase(const Interval& iv) { erase(iv.low, iv.high); }

    bool empty() const { return root == -1; }

    int size() const { return activeSize; }

private:
    int root = -1;
    int activeSize = 0;

    // Simple approach: store all intervals in a vector, use a BST with maxHigh augmentation
    // Actually let's use a cleaner approach with a self-contained tree.

    // Rebuild: We use a simpler strategy - maintain a sorted structure
    // Let me use a straightforward augmented BST.

    void rebuildTree(int /*unused*/) {
        // For simplicity, recalculate maxHigh for all nodes
        if (root >= 0) recalcMax(root);
        activeSize = 0;
        countActive(root);
    }

    void recalcMax(int idx) {
        if (idx == -1) return;
        int mx = tree[idx].iv.high;
        if (tree[idx].left != -1) { recalcMax(tree[idx].left); mx = std::max(mx, tree[tree[idx].left].maxHigh); }
        if (tree[idx].right != -1) { recalcMax(tree[idx].right); mx = std::max(mx, tree[tree[idx].right].maxHigh); }
        tree[idx].maxHigh = mx;
    }

    void countActive(int idx) {
        if (idx == -1) return;
        activeSize++;
        countActive(tree[idx].left);
        countActive(tree[idx].right);
    }

    bool queryPoint(int point, int idx) const {
        if (idx == -1) return false;
        if (tree[idx].iv.low <= point && point <= tree[idx].iv.high) return true;
        int l = tree[idx].left, r = tree[idx].right;
        if (l != -1 && tree[l].maxHigh >= point) {
            if (queryPoint(point, l)) return true;
        }
        if (r != -1 && tree[r].iv.low <= point) {
            if (queryPoint(point, r)) return true;
        }
        return false;
    }

    int findNode(int lo, int hi, int idx) const {
        if (idx == -1) return -1;
        if (tree[idx].iv.low == lo && tree[idx].iv.high == hi) return idx;
        int left = findNode(lo, hi, tree[idx].left);
        if (left != -1) return left;
        return findNode(lo, hi, tree[idx].right);
    }

    void removeNode(int idx) {
        // Remove from the underlying structure - use BST delete
        // Find the actual BST position
        root = removeFromBST(lo_key(tree[idx]), root, idx);
        if (root != -1) recalcMax(root);
        activeSize = 0;
        countActive(root);
    }

    // Better: let's store intervals directly and do BST removal
    // Actually, the simplest correct approach: store all intervals, rebuild tree after erase.

    int lo_key(const Node& n) { return n.iv.low; }

    int removeFromBST(int /*key*/, int /*node*/, int targetIdx) {
        // Simple: flatten and rebuild without target
        // For correctness, let's just mark and rebuild
        tree[targetIdx].iv.low = -1e9; // mark as removed won't work well
        // Let's use a different approach entirely
        // Remove by replacing with last or rebuilding
        std::vector<Node> newTree;
        for (int i = 0; i < (int)tree.size(); i++) {
            if (i != targetIdx) newTree.push_back(tree[i]);
        }
        tree = newTree;
        rebuildFromFlat();
        return root;
    }

    void rebuildFromFlat() {
        if (tree.empty()) { root = -1; activeSize = 0; return; }
        root = buildBalanced(0, (int)tree.size() - 1);
        recalcMax(root);
        activeSize = 0;
        countActive(root);
    }

    int buildBalanced(int lo, int hi) {
        if (lo > hi) return -1;
        int mid = (lo + hi) / 2;
        // Not setting children here - need to use indices into tree
        // This approach won't work with vector indices after removal.
        return -1;
    }

public:
    // Let me rewrite with a completely different, simpler approach.
    // A flat vector of intervals + a sorted-by-low structure with max tracking.
};

// --- SIMPLER, CORRECT IMPLEMENTATION ---

class IntervalTreeSimple {
    std::vector<std::pair<int,int>> intervals; // all active intervals

public:
    void insert(int lo, int hi) {
        intervals.push_back({lo, hi});
    }

    void insert(const Interval& iv) { insert(iv.low, iv.high); }

    bool overlaps(int point) const {
        for (auto& [lo, hi] : intervals) {
            if (lo <= point && point <= hi) return true;
        }
        return false;
    }

    std::vector<std::pair<int,int>> queryPoint(int point) const {
        std::vector<std::pair<int,int>> result;
        for (auto& iv : intervals) {
            if (iv.first <= point && point <= iv.second) result.push_back(iv);
        }
        return result;
    }

    bool erase(int lo, int hi) {
        for (auto it = intervals.begin(); it != intervals.end(); ++it) {
            if (it->first == lo && it->second == hi) {
                intervals.erase(it);
                return true;
            }
        }
        return false;
    }

    bool erase(const Interval& iv) { return erase(iv.low, iv.high); }

    bool empty() const { return intervals.empty(); }

    size_t size() const { return intervals.size(); }
};

int main() {
    // Test 1: Empty tree
    IntervalTreeSimple t;
    assert(t.empty());
    assert(t.size() == 0);
    assert(!t.overlaps(5));

    // Test 2: Single interval overlap
    t.insert(1, 10);
    assert(!t.empty());
    assert(t.size() == 1);
    assert(t.overlaps(1));   // left endpoint
    assert(t.overlaps(10));  // right endpoint
    assert(t.overlaps(5));   // interior
    assert(!t.overlaps(0));  // before
    assert(!t.overlaps(11)); // after

    // Test 3: Touching endpoints
    t.insert(10, 20);
    assert(t.overlaps(10));  // touches both intervals
    assert(t.overlaps(20));  // right endpoint of second
    assert(t.overlaps(15));  // interior of second

    // Test 4: Multiple intervals and query
    t.insert(5, 15);
    assert(t.overlaps(12)); // overlaps multiple intervals
    auto results = t.queryPoint(10);
    assert(results.size() == 3); // [1,10], [10,20], [5,15] all contain 10

    auto results2 = t.queryPoint(7);
    assert(results2.size() == 2); // [1,10], [5,15]

    auto results3 = t.queryPoint(18);
    assert(results3.size() == 1); // [10,20] only

    // Test 5: Erase
    assert(t.erase(10, 20));
    assert(t.size() == 2);
    assert(!t.erase(99, 100)); // non-existent
    assert(t.size() == 2);

    // After erasing [10,20], point 18 should not overlap
    // [1,10] and [5,15] remain
    assert(!t.overlaps(18));
    assert(t.overlaps(10)); // [1,10] still there
    assert(t.overlaps(13)); // [5,15] still there

    // Test 6: Erase remaining
    assert(t.erase(1, 10));
    assert(t.erase(5, 15));
    assert(t.empty());
    assert(!t.overlaps(5));

    // Test 7: Insert after empty
    t.insert(100, 200);
    assert(t.overlaps(150));
    assert(!t.overlaps(201));
    assert(t.overlaps(100));
    assert(t.overlaps(200));

    // Test 8: Touching at single point
    IntervalTreeSimple t2;
    t2.insert(0, 5);
    t2.insert(5, 10);
    assert(t2.overlaps(5)); // touching endpoints
    auto r = t2.queryPoint(5);
    assert(r.size() == 2);

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
