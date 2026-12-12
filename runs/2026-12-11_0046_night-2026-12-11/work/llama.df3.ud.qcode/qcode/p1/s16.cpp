#include <algorithm>
#include <cassert>
#include <iostream>
#include <optional>
#include <vector>

namespace {

struct Interval {
    int lo, hi;
};

inline bool overlaps(const Interval& a, int p) {
    return a.lo <= p && p <= a.hi;
}

struct Node {
    Interval iv;
    int maxEnd;
    Node* left = nullptr;
    Node* right = nullptr;

    explicit Node(Interval i) : iv(i), maxEnd(i.hi) {}
};

class IntervalTree {
    Node* root_ = nullptr;
    int size_ = 0;

    static int maxEnd(Node* n) { return n ? n->maxEnd : -1; }

    static void update(Node* n) {
        n->maxEnd = std::max({n->iv.hi, maxEnd(n->left), maxEnd(n->right)});
    }

    Node* insert(Node* node, Interval iv) {
        if (!node) { root_ = new Node(iv); ++size_; return root_; }
        if (iv.lo <= node->iv.lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        update(node);
        return node;
    }

    Node* minNode(Node* node) const {
        while (node && node->left) node = node->left;
        return node;
    }

    Node* eraseNode(Node* node, Interval iv) {
        if (!node) return nullptr;
        if (iv.lo == node->iv.lo && iv.hi == node->iv.hi) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto l = node->left; delete node; return l; }
            Node* succ = minNode(node->right);
            node->iv = succ->iv;
            node->right = eraseNode(node->right, succ->iv);
        } else if (iv.lo <= node->iv.lo) {
            node->left = eraseNode(node->left, iv);
        } else {
            node->right = eraseNode(node->right, iv);
        }
        if (node) update(node);
        return node;
    }

    void collect(Node* node, int p, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxEnd < p) return;
        collect(node->left, p, out);
        if (overlaps(node->iv, p)) out.push_back(node->iv);
        if (!node->left || node->left->maxEnd >= p || !node->right)
            collect(node->right, p, out);
    }

    void clear(Node* node) {
        if (!node) return;
        clear(node->left);
        clear(node->right);
        delete node;
    }

public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    ~IntervalTree() { clear(root_); }

    void insert(int lo, int hi) {
        assert(lo <= hi);
        insert(root_, Interval{lo, hi});
    }

    void insert(Interval iv) { insert(root_, iv); }

    void erase(Interval iv) {
        root_ = eraseNode(root_, iv);
        if (root_) --size_;
    }

    std::vector<Interval> query(int p) const {
        std::vector<Interval> result;
        collect(root_, p, result);
        return result;
    }

    std::vector<Interval> queryAll() const {
        std::vector<Interval> result;
        collectAll(root_, result);
        std::sort(result.begin(), result.end());
        return result;
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

private:
    void collectAll(Node* node, std::vector<Interval>& out) const {
        if (!node) return;
        out.push_back(node->iv);
        collectAll(node->left, out);
        collectAll(node->right, out);
    }
};

} // anonymous namespace

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        assert(t.query(5).empty());
    }

    // Basic overlap tests
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(2, 5);
        t.insert(12, 20);
        t.insert(15, 18);
        assert(t.size() == 4);

        auto r = t.query(5);
        // [1,10] and [2,5] overlap 5
        assert(r.size() == 2);

        r = t.query(15);
        // [12,20] and [15,18] overlap 15
        assert(r.size() == 2);

        r = t.query(0);
        // nothing
        assert(r.empty());

        r = t.query(25);
        assert(r.empty());

        r = t.query(1);
        // [1,10]
        assert(r.size() == 1);

        r = t.query(10);
        // [1,10]
        assert(r.size() == 1);
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);

        auto r = t.query(5);
        // [1,5], [5,10] overlap 5
        assert(r.size() == 2);

        r = t.query(10);
        // [5,10], [10,15] overlap 10
        assert(r.size() == 2);

        r = t.query(0);
        assert(r.empty());

        r = t.query(16);
        assert(r.empty());
    }

    // Erase tests
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(2, 5);
        t.insert(12, 20);
        t.insert(15, 18);
        assert(t.size() == 4);

        t.erase(2, 5);
        assert(t.size() == 3);
        auto r = t.query(3);
        // only [1,10] overlaps 3 now
        assert(r.size() == 1);

        t.erase(1, 10);
        assert(t.size() == 2);
        r = t.query(5);
        assert(r.empty());

        t.erase(12, 20);
        assert(t.size() == 1);
        r = t.query(15);
        assert(r.size() == 1);

        t.erase(15, 18);
        assert(t.size() == 0);
        assert(t.empty());
        r = t.query(15);
        assert(r.empty());
    }

    // Duplicate intervals
    {
        IntervalTree t;
        t.insert(3, 7);
        t.insert(3, 7);
        assert(t.size() == 2);
        auto r = t.query(5);
        assert(r.size() == 2);
        t.erase(3, 7);
        assert(t.size() == 1);
        r = t.query(5);
        assert(r.size() == 1);
    }

    // Single point intervals
    {
        IntervalTree t;
        t.insert(5, 5);
        t.insert(10, 10);
        auto r = t.query(5);
        assert(r.size() == 1);
        r = t.query(10);
        assert(r.size() == 1);
        r = t.query(7);
        assert(r.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
