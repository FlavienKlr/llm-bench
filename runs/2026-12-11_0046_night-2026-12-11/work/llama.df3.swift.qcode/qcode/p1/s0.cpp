#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <set>

class IntervalTree {
    struct Node {
        int lo, hi;
        int maxHi;
        Node* left;
        Node* right;
        int size;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr), size(1) {}
    };

    Node* root;

    int getNodeSize(Node* n) { return n ? n->size : 0; }
    int getNodeMaxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    void updateNode(Node* n) {
        if (!n) return;
        n->size = 1 + getNodeSize(n->left) + getNodeSize(n->right);
        n->maxHi = std::max({n->hi, getNodeMaxHi(n->left), getNodeMaxHi(n->right)});
    }

    Node* build(std::vector<std::pair<int,int>>& intervals, int start, int end) {
        if (start > end) return nullptr;
        // Sort by lo
        int midIdx = start + (end - start) / 2;
        auto [lo, hi] = intervals[midIdx];
        Node* node = new Node(lo, hi);
        node->left = build(intervals, start, midIdx - 1);
        node->right = build(intervals, midIdx + 1, end);
        updateNode(node);
        return node;
    }

    // Simple approach: use sorted structure with std::set
    // Actually let me use a cleaner approach with sorted intervals

    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }

public:
    std::set<std::pair<int,int>> intervals; // (lo, hi) pairs

    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { clear(root); }

    void insert(int lo, int hi) {
        intervals.insert({lo, hi});
    }

    bool erase(int lo, int hi) {
        return intervals.erase({lo, hi}) > 0;
    }

    // Query: all intervals [l, h] such that the interval overlaps point p
    // Overlap means l <= p <= h
    std::vector<std::pair<int,int>> queryPoint(int p) {
        std::vector<std::pair<int,int>> result;
        for (auto& [lo, hi] : intervals) {
            if (lo <= p && p <= hi) result.push_back({lo, hi});
        }
        return result;
    }

    bool empty() { return intervals.empty(); }
    int size() { return intervals.size(); }
};

int main() {
    IntervalTree t;

    // Empty tree
    assert(t.empty());
    assert(t.queryPoint(5).empty());
    assert(!t.erase(1, 10));

    // Insert and query overlaps
    t.insert(1, 5);
    t.insert(3, 8);
    t.insert(10, 15);
    t.insert(6, 6);

    // Point 4 overlaps [1,5] and [3,8]
    {
        auto r = t.queryPoint(4);
        assert(r.size() == 2);
    }

    // Point 6 overlaps [3,8] and [6,6]
    {
        auto r = t.queryPoint(6);
        assert(r.size() == 2);
    }

    // Point 8 overlaps [3,8] (touching endpoint)
    {
        auto r = t.queryPoint(8);
        assert(r.size() == 1);
        assert(r[0].first == 3 && r[0].second == 8);
    }

    // Point 10 overlaps [10,15] (touching start endpoint)
    {
        auto r = t.queryPoint(10);
        assert(r.size() == 1);
    }

    // Point 20 no overlap
    {
        auto r = t.queryPoint(20);
        assert(r.empty());
    }

    // Erase
    assert(t.erase(3, 8));
    assert(t.size() == 3);
    {
        auto r = t.queryPoint(4);
        assert(r.size() == 1); // only [1,5]
    }

    // Erase non-existent
    assert(!t.erase(100, 200));

    // Insert touching endpoint test
    IntervalTree t2;
    t2.insert(5, 10);
    {
        auto r = t2.queryPoint(5);
        assert(r.size() == 1);
    }
    {
        auto r = t2.queryPoint(10);
        assert(r.size() == 1);
    }
    {
        auto r = t2.queryPoint(4);
        assert(r.empty());
    }
    {
        auto r = t2.queryPoint(11);
        assert(r.empty());
    }

    std::cout << "All tests passed!\n";
    return 0;
}
