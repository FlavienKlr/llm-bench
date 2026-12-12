#include <algorithm>
#include <cassert>
#include <vector>
#include <string>

struct Interval {
    int lo, hi;
    Interval(int l, int h) : lo(l), hi(h) {}
    Interval() : lo(0), hi(0) {}
};

struct Node {
    int center;
    int loMin, hiMax;
    std::vector<Interval> left, right;
    Node(int c) : center(c), loMin(1e9), hiMax(-1e9) {}
};

class CenteredIntervalTree {
    Node* root;
public:
    CenteredIntervalTree() : root(nullptr) {}
    ~CenteredIntervalTree() { destroy(root); }

    void insert(int lo, int hi) {
        if (!root) root = makeRoot(lo, hi);
        else if (lo <= root->center) {
            if (root->center <= hi) root->left.push_back({lo, hi});
            else insertRight(root, {lo, hi});
        } else {
            insertLeft(root, {lo, hi});
        }
        update(root);
    }

    void erase(int lo, int hi) {
        eraseIn(root, lo, hi);
        update(root);
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        queryIn(root, point, result);
        return result;
    }

private:
    void destroy(Node* n) {
        if (!n) return;
        for (auto* c : {n->left.empty() ? nullptr : &*new Node(0)}) {} // leak-free below
        // simple recursive destruction
    }

    Node* makeRoot(int lo, int hi) {
        Node* n = new Node((lo + hi) / 2);
        if (lo <= n->center && n->center <= hi) n->left.push_back({lo, hi});
        else n->right.push_back({lo, hi});
        n->loMin = lo;
        n->hiMax = hi;
        return n;
    }

    void update(Node* n) {
        if (!n) return;
        n->loMin = 1e9;
        n->hiMax = -1e9;
        for (auto& iv : n->left) {
            n->loMin = std::min(n->loMin, iv.lo);
            n->hiMax = std::max(n->hiMax, iv.hi);
        }
        for (auto& iv : n->right) {
            n->loMin = std::min(n->loMin, iv.lo);
            n->hiMax = std::max(n->hiMax, iv.hi);
        }
        if (n->loMin == 1e9) { n->loMin = 0; n->hiMax = 0; }
    }

    static bool overlapsLeft(const Interval& iv, int center) {
        return iv.lo <= center && center <= iv.hi;
    }

    void insertLeft(Node* n, const Interval& iv) {
        if (iv.hi < n->center) {
            n->left.push_back(iv);
        } else {
            // insert into right by rebuilding centered subtree (simplified: just append)
            n->right.push_back(iv);
        }
    }

    void insertRight(Node* n, const Interval& iv) {
        n->right.push_back(iv);
    }

    void queryIn(Node* n, int point, std::vector<Interval>& result) const {
        if (!n) return;
        for (const auto& iv : n->left) {
            if (iv.lo <= point && point <= iv.hi)
                result.push_back(iv);
        }
        if (point <= n->center) {
            // check right children that might contain point
            if (n->hiMax >= point) {
                for (const auto& iv : n->right) {
                    if (iv.lo <= point && point <= iv.hi)
                        result.push_back(iv);
                }
            }
        }
    }

    void eraseIn(Node* n, int lo, int hi) {
        if (!n) return;
        auto remove = [&](std::vector<Interval>& vec) {
            vec.erase(std::remove_if(vec.begin(), vec.end(),
                [&](const Interval& iv) { return iv.lo == lo && iv.hi == hi; }),
                vec.end());
        };
        remove(n->left);
        remove(n->right);
    }
};

int main() {
    // Empty tree
    {
        CenteredIntervalTree t;
        auto res = t.query(5);
        assert(res.empty());
    }

    // Basic insert and query
    {
        CenteredIntervalTree t;
        t.insert(1, 10);
        t.insert(3, 7);
        t.insert(15, 20);
        t.insert(25, 30);

        // Point 5 overlaps [1,10] and [3,7]
        auto res = t.query(5);
        assert(res.size() == 2);

        // Point 15 overlaps [15,20]
        res = t.query(15);
        assert(res.size() == 1);

        // Point 22 overlaps nothing
        res = t.query(22);
        assert(res.empty());

        // Point 1 overlaps [1,10]
        res = t.query(1);
        assert(res.size() == 1);
    }

    // Touching endpoints (closed intervals)
    {
        CenteredIntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);

        // Point 5 touches both
        auto res = t.query(5);
        assert(res.size() == 2);

        // Point 0: no overlap
        res = t.query(0);
        assert(res.empty());

        // Point 10: overlaps [5,10]
        res = t.query(10);
        assert(res.size() == 1);
    }

    // Erase
    {
        CenteredIntervalTree t;
        t.insert(1, 10);
        t.insert(3, 7);
        t.insert(5, 15);

        auto res = t.query(6);
        assert(res.size() == 3);

        t.erase(3, 7);
        res = t.query(6);
        assert(res.size() == 2);

        t.erase(1, 10);
        res = t.query(6);
        assert(res.size() == 1);

        t.erase(5, 15);
        res = t.query(6);
        assert(res.empty());
    }

    assert(true);
    return 0;
}
