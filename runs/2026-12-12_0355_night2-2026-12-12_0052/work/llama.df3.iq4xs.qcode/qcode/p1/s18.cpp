#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>
#include <memory>

struct Interval {
    int lo, hi;
    Interval() : lo(0), hi(0) {}
    Interval(int l, int h) : lo(l), hi(h) {}
    bool operator<(const Interval& o) const {
        if (lo != o.lo) return lo < o.lo;
        return hi < o.hi;
    }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv;
    int max_hi;
    std::unique_ptr<Node> left, right;
    Node(const Interval& iv) : iv(iv), max_hi(iv.hi) {}
};

class IntervalTree {
    std::unique_ptr<Node> root_;
    int size_ = 0;

    static int maxHi(const Node* n) { return n ? n->max_hi : std::numeric_limits<int>::min(); }
    static void update(Node* n) {
        if (!n) return;
        n->max_hi = n->iv.hi;
        if (n->left)  n->max_hi = std::max(n->max_hi, n->left->max_hi);
        if (n->right) n->max_hi = std::max(n->max_hi, n->right->max_hi);
    }

    std::unique_ptr<Node> insert(std::unique_ptr<Node> node, const Interval& iv) {
        if (!node) { ++size_; return std::make_unique<Node>(iv); }
        if (iv < node->iv)
            node->left = insert(std::move(node->left), iv);
        else
            node->right = insert(std::move(node->right), iv);
        update(node.get());
        return node;
    }

    bool overlaps(const Interval& a, const Interval& b) {
        return a.lo <= b.hi && b.lo <= a.hi;
    }

    void collectOverlapping(const Node* node, int point, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->max_hi < point) return;
        collectOverlapping(node->left.get(), point, out);
        if (overlaps(node->iv, {point, point}))
            out.push_back(node->iv);
        if (point <= node->iv.lo)
            collectOverlapping(node->right.get(), point, out);
        else
            collectOverlapping(node->right.get(), point, out);
    }

    Node* findMinNode(Node* node) {
        while (node && node->left) node = node->left.get();
        return node;
    }

    std::unique_ptr<Node> erase(std::unique_ptr<Node> node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < node->iv) {
            node->left = erase(std::move(node->left), iv);
        } else if (node->right && iv < node->right->iv || (node->right && node->right->iv == iv && (!node->left || node->left->iv > iv))) {
            if (node->right->iv == iv) {
                node->right = erase(std::move(node->right), iv);
                update(node.get());
                return node;
            }
            node->left = erase(std::move(node->left), iv);
        } else if (node->iv == iv) {
            if (!node->left) { auto r = std::move(node->right); --size_; return r; }
            if (!node->right) { auto r = std::move(node->left); --size_; return r; }
            Node* minNode = findMinNode(node->right.get());
            node->iv = minNode->iv;
            node->right = erase(std::move(node->right), node->iv);
        } else {
            node->right = erase(std::move(node->right), iv);
        }
        update(node.get());
        return node;
    }

    bool removeOne(Node* node, const Interval& iv) {
        if (!node) return false;
        if (node->iv == iv) {
            erase(root_, iv);
            return true;
        }
        if (node->left && node->left->iv <= iv) return removeOne(node->left.get(), iv);
        if (node->right) return removeOne(node->right.get(), iv);
        return false;
    }

public:
    void insert(const Interval& iv) {
        root_ = insert(std::move(root_), iv);
    }

    bool erase(const Interval& iv) {
        if (!root_) return false;
        if (!contains(root_.get(), iv)) return false;
        root_ = erase(std::move(root_), iv);
        return true;
    }

    bool contains(const Node* node, const Interval& iv) const {
        if (!node) return false;
        if (node->iv == iv) return true;
        if (iv < node->iv) return contains(node->left.get(), iv);
        return contains(node->right.get(), iv);
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        collectOverlapping(root_.get(), point, result);
        return result;
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
};

int main() {
    // Empty tree tests
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        auto res = t.query(5);
        assert(res.empty());
        assert(!t.erase(Interval(1, 10)));
    }

    // Single interval tests
    {
        IntervalTree t;
        t.insert(Interval(1, 10));
        assert(t.size() == 1);
        assert(!t.empty());
        auto res = t.query(5);
        assert(res.size() == 1);
        assert(res[0] == Interval(1, 10));
    }

    // Overlapping intervals
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        t.insert(Interval(3, 8));
        t.insert(Interval(10, 15));
        t.insert(Interval(14, 20));
        assert(t.size() == 4);

        auto res = t.query(4);
        assert(res.size() == 2);

        auto res2 = t.query(15);
        assert(res2.size() == 2);

        auto res3 = t.query(0);
        assert(res3.empty());

        auto res4 = t.query(25);
        assert(res4.empty());
    }

    // Touching endpoints (inclusive overlap)
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        t.insert(Interval(5, 10));
        t.insert(Interval(10, 15));

        auto res = t.query(5);
        assert(res.size() == 2);

        auto res2 = t.query(1);
        assert(res2.size() == 1);

        auto res3 = t.query(10);
        assert(res3.size() == 2);
    }

    // Point-based overlap semantics: interval [l,h] overlaps point p if l <= p <= h
    {
        IntervalTree t;
        t.insert(Interval(2, 7));
        auto r1 = t.query(2); assert(r1.size() == 1);
        auto r2 = t.query(7); assert(r2.size() == 1);
        auto r3 = t.query(1); assert(r3.empty());
        auto r4 = t.query(8); assert(r4.empty());
        auto r5 = t.query(4); assert(r5.size() == 1);
    }

    // Erase tests
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        t.insert(Interval(3, 8));
        t.insert(Interval(10, 15));
        t.insert(Interval(14, 20));
        assert(t.size() == 4);

        assert(t.erase(Interval(3, 8)));
        assert(t.size() == 3);

        assert(t.erase(Interval(1, 5)));
        assert(t.size() == 2);

        assert(!t.erase(Interval(100, 200)));
        assert(t.size() == 2);

        auto res = t.query(12);
        assert(res.size() == 2);

        t.erase(Interval(14, 20));
        assert(t.size() == 1);
        auto res2 = t.query(12);
        assert(res2.size() == 1);
    }

    // Multiple overlapping intervals at a point
    {
        IntervalTree t;
        t.insert(Interval(1, 10));
        t.insert(Interval(2, 12));
        t.insert(Interval(3, 14));
        t.insert(Interval(4, 8));
        t.insert(Interval(5, 20));

        auto res = t.query(5);
        assert(res.size() == 5);

        auto res2 = t.query(9);
        assert(res2.size() == 4);
    }

    // Insert and erase to empty
    {
        IntervalTree t;
        t.insert(Interval(5, 10));
        assert(!t.empty());
        assert(t.erase(Interval(5, 10)));
        assert(t.empty());
        assert(t.query(5).empty());
    }

    std::cout << "All tests passed." << std::endl;
    return 0;
}
