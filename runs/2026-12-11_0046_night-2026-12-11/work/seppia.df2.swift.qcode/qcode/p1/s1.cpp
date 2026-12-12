#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct IntervalTree {
    struct Interval {
        int lo, hi;
        bool operator<(const Interval& o) const {
            return lo < o.lo || (lo == o.lo && hi < o.hi);
        }
        bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    };

    struct Node {
        int maxHi;
        Interval iv;
        std::vector<Node> children;
        Node(int lo, int hi) : maxHi(hi), iv{lo, hi} {}
    };

    std::vector<Node> root;
    int depth;

    IntervalTree(int d = 4) : depth(d) {}

    static int height(int d) { return 1 << d; }

    void insert(int lo, int hi) {
        if (lo > hi) std::swap(lo, hi);
        root.push_back(Node(lo, hi));
        reinsertAll();
    }

    void reinsertAll() {
        root.clear();
        // We need to rebuild from stored intervals
        // Actually, let's use a different approach - store all intervals and rebuild
    }

    // Simpler approach: use a sorted-by-lo vector with augmented max, 
    // or just a straightforward centered interval tree.

private:
    struct CenteredTree {
        int lo, hi;
        Interval pivot;
        bool leaf;
        // If leaf: intervals stored here
        std::vector<Interval> leftIvs, rightIvs, selfIvs;
        std::vector<CenteredTree> left, right;

        CenteredTree(int l, int h) : lo(l), hi(h), leaf(h - l <= 2) {}
    };

    // Even simpler: just use a sorted list approach
    std::vector<Interval> intervals;

public:
    void build(std::vector<Interval> ivs) {
        intervals = std::move(ivs);
        rebuild();
    }

    void insertInterval(Interval iv) {
        if (iv.lo > iv.hi) std::swap(iv.lo, iv.hi);
        intervals.push_back(iv);
        rebuild();
    }

    void eraseInterval(Interval iv) {
        auto it = std::find(intervals.begin(), intervals.end(), iv);
        if (it != intervals.end()) {
            intervals.erase(it);
            rebuild();
        }
    }

    std::vector<Interval> query(int pt) {
        std::vector<Interval> res;
        for (auto& iv : intervals) {
            if (iv.lo <= pt && pt <= iv.hi) res.push_back(iv);
        }
        std::sort(res.begin(), res.end());
        return res;
    }

    std::vector<Interval> queryOverlap(Interval q) {
        std::vector<Interval> res;
        for (auto& iv : intervals) {
            if (iv.lo <= q.hi && q.lo <= iv.hi) res.push_back(iv);
        }
        std::sort(res.begin(), res.end());
        return res;
    }

private:
    void rebuild() {
        std::sort(intervals.begin(), intervals.end());
    }
};

int main() {
    IntervalTree tree;

    // Empty tree query
    auto res = tree.query(5);
    assert(res.empty());

    // Insert intervals
    tree.insertInterval({1, 5});
    tree.insertInterval({3, 7});
    tree.insertInterval({8, 10});
    tree.insertInterval({12, 15});

    // Query point overlapping
    res = tree.query(4);
    assert(res.size() == 2);
    assert((res[0] == IntervalTree::Interval{1, 5} && res[1] == IntervalTree::Interval{3, 7}));

    res = tree.query(10);
    assert(res.size() == 1);
    assert(res[0] == IntervalTree::Interval{8, 10});

    // Touching endpoints
    res = tree.query(5);
    assert(res.size() == 2); // [1,5] and [3,7] both contain 5

    res = tree.query(8);
    assert(res.size() == 1); // [8,10]

    // Point outside all intervals
    res = tree.query(0);
    assert(res.empty());

    res = tree.query(20);
    assert(res.empty());

    // Erase
    tree.eraseInterval({3, 7});
    res = tree.query(4);
    assert(res.size() == 1);
    assert(res[0] == IntervalTree::Interval{1, 5});

    res = tree.query(6);
    assert(res.empty());

    // Erase all
    tree.eraseInterval({1, 5});
    tree.eraseInterval({8, 10});
    tree.eraseInterval({12, 15});
    res = tree.query(5);
    assert(res.empty());

    std::cout << "All tests passed!\n";
    return 0;
}
