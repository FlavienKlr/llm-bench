#include <algorithm>
#include <cassert>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    int center;
    int left;           // max hi in left subtree
    Node* lchild;
    Node* rchild;
    std::vector<std::pair<int,int>> intervals; // (lo, hi) stored here
};

class IntervalTree {
    Node* root = nullptr;
    static constexpr int NONE = -1073741824;

    static int maxHi(const std::vector<std::pair<int,int>>& vec) {
        int m = NONE;
        for (auto& [lo, hi] : vec) m = std::max(m, hi);
        return m;
    }

    // Collect all intervals at node
    static void collectNode(Node* n, std::vector<Interval>& out) {
        for (auto& [lo, hi] : n->intervals)
            out.push_back({lo, hi});
    }

    static Node* build(std::vector<std::pair<int,int>>& pts, int left, int right) {
        if (left > right) return nullptr;
        // find center: the point that splits intervals most evenly
        // Use median of centers
        int n = right - left + 1;
        if (n <= 0) return nullptr;

        // Choose center as median of interval endpoints
        std::vector<int> centers;
        for (int i = left; i <= right; i++) {
            centers.push_back(pts[i].first);
            centers.push_back(pts[i].second);
        }
        int mid = (left + right) / 2;
        std::nth_element(centers.begin(), centers.begin() + mid, centers.end());
        int center = centers[mid];

        Node* node = new Node();
        node->center = center;
        node->lchild = nullptr;
        node->rchild = nullptr;
        node->intervals.clear();

        std::vector<std::pair<int,int>> leftVec, rightVec;
        for (int i = left; i <= right; i++) {
            if (pts[i].second < center) {
                leftVec.push_back(pts[i]);
            } else if (pts[i].first > center) {
                rightVec.push_back(pts[i]);
            } else {
                node->intervals.push_back(pts[i]);
            }
        }

        if (!leftVec.empty()) {
            node->lchild = build(leftVec, 0, (int)leftVec.size() - 1);
            node->left = maxHi(leftVec);
        } else {
            node->left = NONE;
        }
        // Recompute left from child if needed
        if (node->lchild && node->lchild->left > node->left)
            node->left = node->lchild->left;

        if (!rightVec.empty()) {
            node->rchild = build(rightVec, 0, (int)rightVec.size() - 1);
        }
        return node;
    }

    void query(Node* n, int point, std::vector<Interval>& out) const {
        if (!n) return;
        for (auto& [lo, hi] : n->intervals) {
            if (lo <= point && point <= hi)
                out.push_back({lo, hi});
        }
        // Go left if point < center and left subtree might have overlapping
        if (point < n->center) {
            if (n->lchild && n->lchild->left >= point)
                query(n->lchild, point, out);
            // No need to go right (all right intervals have first > center > point)
        } else if (point > n->center) {
            if (n->rchild && n->rchild->left >= point)
                query(n->rchild, point, out);
        } else {
            // point == center: check both
            if (n->lchild && n->lchild->left >= point)
                query(n->lchild, point, out);
            if (n->rchild && n->rchild->left >= point)
                query(n->rchild, point, out);
        }
    }

    void clear(Node* n) {
        if (!n) return;
        clear(n->lchild);
        clear(n->rchild);
        delete n;
    }

public:
    // Build from a vector of intervals
    void build(const std::vector<Interval>& intervals) {
        clear(root);
        root = nullptr;
        if (intervals.empty()) return;
        std::vector<std::pair<int,int>> pts;
        pts.reserve(intervals.size());
        for (auto& iv : intervals) {
            if (iv.lo <= iv.hi)
                pts.push_back({iv.lo, iv.hi});
        }
        if (pts.empty()) return;
        root = build(pts, 0, (int)pts.size() - 1);
    }

    // Simple rebuild-based insert
    void insert(const Interval& iv) {
        data.push_back(iv);
        rebuild();
    }

    // Rebuild-based erase
    void erase(const Interval& iv) {
        for (auto it = data.begin(); it != data.end(); ++it) {
            if (it->lo == iv.lo && it->hi == iv.hi) {
                data.erase(it);
                break;
            }
        }
        rebuild();
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> out;
        query(root, point, out);
        return out;
    }

    ~IntervalTree() { clear(root); }

private:
    std::vector<Interval> data;

    void rebuild() {
        clear(root);
        root = nullptr;
        if (data.empty()) return;
        std::vector<std::pair<int,int>> pts;
        pts.reserve(data.size());
        for (auto& iv : data)
            pts.push_back({iv.lo, iv.hi});
        root = build(pts, 0, (int)pts.size() - 1);
    }
};

int main() {
    // Test 1: Basic overlaps
    {
        IntervalTree t;
        t.build({{1,10},{5,15},{20,30},{25,35}});
        auto res = t.query(7);
        // [1,10] and [5,15] overlap point 7
        assert(res.size() == 2);
        auto res2 = t.query(25);
        // [20,30] and [25,35]
        assert(res2.size() == 2);
        auto res3 = t.query(12);
        // [5,15] only
        assert(res3.size() == 1);
        auto res4 = t.query(100);
        assert(res4.empty());
    }

    // Test 2: Touching endpoints (point on boundary counts as overlap)
    {
        IntervalTree t;
        t.build({{1,5},{5,10},{10,15}});
        auto r5 = t.query(5);
        assert(r5.size() == 2); // [1,5] and [5,10]
        auto r10 = t.query(10);
        assert(r10.size() == 2); // [5,10] and [10,15]
        auto r1 = t.query(1);
        assert(r1.size() == 1);
        auto r15 = t.query(15);
        assert(r15.size() == 1);
    }

    // Test 3: Insert
    {
        IntervalTree t;
        t.build({{1,10}});
        assert(t.query(5).size() == 1);
        t.insert({5,20});
        assert(t.query(5).size() == 2);
        assert(t.query(15).size() == 1);
        t.insert({25,30});
        assert(t.query(27).size() == 1);
        assert(t.query(0).empty());
    }

    // Test 4: Erase
    {
        IntervalTree t;
        t.build({{1,10},{5,15},{20,30}});
        assert(t.query(7).size() == 2);
        t.erase({5,15});
        assert(t.query(7).size() == 1); // only [1,10]
        t.erase({1,10});
        assert(t.query(7).empty());
        assert(t.query(25).size() == 1);
    }

    // Test 5: Empty tree
    {
        IntervalTree t;
        assert(t.query(0).empty());
        t.insert({3,7});
        assert(t.query(5).size() == 1);
        assert(t.query(8).empty());
        t.erase({3,7});
        assert(t.query(5).empty());
    }

    return 0;
}
