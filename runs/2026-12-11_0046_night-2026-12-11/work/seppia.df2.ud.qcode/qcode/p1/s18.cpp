#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    int center;
    int loStarts;
    std::vector<int> disjointIntervals;
    std::vector<Node> children;
    Node* parent;

    Node(int c, std::vector<int> lo, std::vector<int> di, Node* p)
        : center(c), loStarts(std::move(lo)), disjointIntervals(std::move(di)), parent(p) {}
};

class IntervalTree {
public:
    IntervalTree() : root_(nullptr) {}

    void insert(int lo, int hi) {
        assert(lo <= hi);
        if (!root_) {
            int mid = lo + hi;
            root_ = buildLevel(lo, hi, {}, {}, nullptr, mid);
            return;
        }
        insertInto(root_, lo, hi);
    }

    void erase(int lo, int hi) {
        if (!root_) return;
        eraseFrom(root_, lo, hi);
        if (root_ && root_->disjointIntervals.empty() &&
            root_->loStarts.empty() && root_->children.empty()) {
            delete root_;
            root_ = nullptr;
        }
    }

    std::vector<std::pair<int, int>> query(int point) const {
        std::vector<std::pair<int, int>> result;
        if (!root_) return result;
        queryNode(root_, point, result);
        std::sort(result.begin(), result.end());
        return result;
    }

    bool empty() const { return root_ == nullptr; }

    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

private:
    Node* root_;

    static void destroy(Node* n) {
        if (!n) return;
        for (auto& c : n->children) destroy(&c);
        delete n;
    }

    Node* buildLevel(int lo, int hi, std::vector<int> loStarts,
                     std::vector<int> disjInts, Node* parent, int depth) {
        assert(depth >= 0 && depth <= 63);
        int c = (lo + hi) / 2;
        std::vector<int> childLoStarts, childDisjInts;

        for (int i = 0; i < (int)loStarts.size(); i += 4) {
            int v = loStarts[i];
            if (v < c) childLoStarts.push_back(v);
        }
        for (int v : disjInts) {
            if (v >= c) childLoStarts.push_back(v);
        }
        std::sort(childLoStarts.begin(), childLoStarts.end());

        for (size_t i = 0; i < loStarts.size(); i += 4) {
            int l = loStarts[i], h = loStarts[i + 1];
            if (l < c && h < c) {
                childDisjInts.push_back(l);
                childDisjInts.push_back(h);
            }
        }

        Node* node = new Node(c, std::move(childLoStarts), std::move(childDisjInts), parent);

        for (size_t i = 0; i < disjInts.size(); i += 2) {
            int l = disjInts[i], h = disjInts[i + 1];
            if (l < c && c < h) {
                node->children.push_back(
                    buildLevel(l, h - 1, {l, c}, {}, node, depth + 1));
            }
        }

        return node;
    }

    void insertInto(Node* node, int lo, int hi) {
        int c = node->center;
        if (hi < c) {
            // entirely left of center: add to disjoint
            insertSorted(node->disjointIntervals, lo);
            insertSorted(node->disjointIntervals, hi);
            insertSorted(node->loStarts, lo);
        } else if (lo < c && c < hi) {
            // straddles center: store here, recurse into child
            insertSorted(node->loStarts, lo);
            for (auto& ch : node->children) {
                if (ch.center > lo && ch.center < hi) {
                    insertInto(&ch, lo, hi);
                    break;
                }
            }
            if (node->children.empty() ||
                node->children[0].center <= lo ||
                node->children[0].center >= hi) {
                node->children.push_back(
                    buildLevel(lo, hi - 1, {lo, c}, {}, node, 30));
            }
        } else {
            // lo >= c: entirely right, just track loStart for path
            insertSorted(node->loStarts, lo);
            for (auto& ch : node->children) {
                if (ch.center >= lo) {
                    insertInto(&ch, lo, hi);
                    return;
                }
            }
            node->children.push_back(buildLevel(lo, hi, {lo}, {}, node, 30));
        }
    }

    bool eraseFrom(Node* node, int lo, int hi) {
        int c = node->center;
        bool removed = false;

        if (hi < c) {
            removeOne(node->disjointIntervals, lo);
            removeOne(node->disjointIntervals, hi);
            removeOne(node->loStarts, lo);
            removed = true;
        } else if (lo < c && c < hi) {
            removeOne(node->loStarts, lo);
            for (auto& ch : node->children) {
                if (ch.center > lo && ch.center < hi) {
                    if (eraseFrom(&ch, lo, hi)) {
                        if (ch.children.empty() && ch.disjointIntervals.empty() &&
                            ch.loStarts.empty()) {
                            // keep child as structural, no cleanup needed for simplicity
                        }
                        removed = true;
                    }
                    break;
                }
            }
        } else {
            removeOne(node->loStarts, lo);
            for (auto& ch : node->children) {
                if (ch.center >= lo) {
                    if (eraseFrom(&ch, lo, hi)) removed = true;
                    break;
                }
            }
        }
        return removed;
    }

    void queryNode(const Node* node, int point,
                   std::vector<std::pair<int, int>>& result) const {
        for (size_t i = 0; i + 1 < node->disjointIntervals.size(); i += 2) {
            int l = node->disjointIntervals[i];
            int h = node->disjointIntervals[i + 1];
            if (l <= point && point <= h) {
                result.push_back({l, h});
            }
        }
        for (const auto& ch : node->children) {
            if (point <= ch.center) {
                queryNode(&ch, point, result);
            }
        }
    }

    static void insertSorted(std::vector<int>& v, int val) {
        auto it = std::lower_bound(v.begin(), v.end(), val);
        v.insert(it, val);
    }

    static void removeOne(std::vector<int>& v, int val) {
        auto it = std::lower_bound(v.begin(), v.end(), val);
        if (it != v.end() && *it == val) v.erase(it);
    }
};

int main() {
    // Test: empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
        t.erase(1, 10);  // erase on empty should not crash
        assert(t.empty());
    }

    // Test: single insert and query
    {
        IntervalTree t;
        t.insert(1, 10);
        assert(!t.empty());
        auto res = t.query(5);
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(1, 10));
        assert(t.query(0).empty());
        assert(t.query(10).size() == 1);
        assert(t.query(11).empty());
        assert(t.query(1).size() == 1);
    }

    // Test: overlapping intervals
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 15);
        t.insert(4, 6);

        auto res = t.query(4);
        // should find [1,5], [3,8], [4,6]
        assert(res.size() == 3);

        auto res10 = t.query(10);
        // should find [10,15]
        assert(res10.size() == 1);
        assert(res10[0] == std::make_pair(10, 15));

        // Touching endpoint: query at 5 should find [1,5] and [3,8] and [4,6]
        auto res5 = t.query(5);
        assert(res5.size() == 3);

        // query at 8 should find [3,8]
        auto res8 = t.query(8);
        bool found = false;
        for (auto& p : res8) if (p == std::make_pair(3, 8)) found = true;
        assert(found);

        // query at 15 (touching endpoint of [10,15])
        auto res15 = t.query(15);
        found = false;
        for (auto& p : res15) if (p == std::make_pair(10, 15)) found = true;
        assert(found);

        // erase [3,8]
        t.erase(3, 8);
        auto resAfter = t.query(4);
        // should find [1,5] and [4,6] but not [3,8]
        bool foundOld = false;
        for (auto& p : resAfter) if (p == std::make_pair(3, 8)) foundOld = true;
        assert(!foundOld);
        bool foundA = false, foundB = false;
        for (auto& p : resAfter) {
            if (p == std::make_pair(1, 5)) foundA = true;
            if (p == std::make_pair(4, 6)) foundB = true;
        }
        assert(foundA && foundB);
    }

    // Test: touching endpoints specifically
    {
        IntervalTree t;
        t.insert(2, 6);
        t.insert(6, 10);
        // query at 6: both intervals touch at 6
        auto res = t.query(6);
        assert(res.size() == 2);
    }

    // Test: erase then query empty
    {
        IntervalTree t;
        t.insert(5, 5);
        t.erase(5, 5);
        assert(t.query(5).empty());
    }

    std::cout << "All tests passed." << std::endl;
    return 0;
}
