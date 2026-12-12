#include <algorithm>
#include <cassert>
#include <vector>
#include <string>
#include <iostream>
#include <sstream>

class IntervalTree {
    struct Node {
        int lo, hi;
        int maxHi;
        Node* left;
        Node* right;
        int sz;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr), sz(1) {}
    };

    Node* root_ = nullptr;
    int size_ = 0;

    static int nodeSize(Node* n) { return n ? n->sz : 0; }
    static int nodeMaxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    void pull(Node* n) {
        if (!n) return;
        n->sz = 1 + nodeSize(n->left) + nodeSize(n->right);
        n->maxHi = std::max({n->hi, nodeMaxHi(n->left), nodeMaxHi(n->right)});
    }

    Node* insert(Node* node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->lo) {
            node->left = insert(node->left, lo, hi);
        } else {
            node->right = insert(node->right, lo, hi);
        }
        pull(node);
        return node;
    }

    Node* minValue(Node* node) {
        while (node->left) node = node->left;
        return node;
    }

    Node* eraseMin(Node* node) {
        if (!node->left) return node->right;
        node->left = eraseMin(node->left);
        pull(node);
        return node;
    }

    void removeNode(Node*& node) {
        delete node;
        node = nullptr;
    }

    Node* erase(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        if (lo < node->lo) {
            node->left = erase(node->left, lo, hi);
        } else if (lo > node->lo) {
            node->right = erase(node->right, lo, hi);
        } else {
            // node->lo == lo, find and erase this node (first match on lo)
            if (node->hi == hi || true) { // erase node with matching lo (and first hi found)
                if (!node->left) {
                    Node* r = node->right;
                    removeNode(node);
                    return r;
                }
                Node* succ = minValue(node->right);
                node->lo = succ->lo;
                node->hi = succ->hi;
                node->right = eraseMin(node->right);
                pull(node);
                return node;
            }
        }
        pull(node);
        return node;
    }

    bool contains(Node* node, int lo, int hi) {
        if (!node) return false;
        if (node->lo == lo && node->hi == hi) return true;
        if (lo < node->lo) return contains(node->left, lo, hi);
        return contains(node->right, lo, hi);
    }

    void collectOverlap(Node* node, int pt, std::vector<std::pair<int,int>>& out) const {
        if (!node) return;
        if (nodeMaxHi(node->left) >= pt)
            collectOverlap(node->left, pt, out);
        if (node->lo <= pt && node->hi >= pt)
            out.push_back({node->lo, node->hi});
        if (node->lo <= pt)
            collectOverlap(node->right, pt, out);
    }

    void clear(Node* node) {
        if (!node) return;
        clear(node->left);
        clear(node->right);
        delete node;
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { clear(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root_ = insert(root_, lo, hi);
        ++size_;
    }

    bool erase(int lo, int hi) {
        if (!contains(root_, lo, hi)) return false;
        root_ = erase(root_, lo, hi);
        --size_;
        return true;
    }

    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> res;
        collectOverlap(root_, pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        auto r = t.query(0);
        assert(r.empty());
        assert(!t.erase(1, 2));
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(6, 10);
        t.insert(12, 15);
        assert(t.size() == 4);

        // Point 4: [1,5] and [3,8] overlap
        auto r = t.query(4);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(1, 5));
        assert(r[1] == std::make_pair(3, 8));

        // Point 7: [3,8] and [6,10] overlap
        r = t.query(7);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(3, 8));
        assert(r[1] == std::make_pair(6, 10));

        // Point 13: only [12,15]
        r = t.query(13);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(12, 15));

        // Point 0: nothing
        r = t.query(0);
        assert(r.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 3);
        t.insert(3, 5);
        t.insert(5, 7);
        t.insert(7, 9);

        // Point 3: [1,3] and [3,5]
        auto r = t.query(3);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(1, 3));
        assert(r[1] == std::make_pair(3, 5));

        // Point 5: [3,5] and [5,7]
        r = t.query(5);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(3, 5));
        assert(r[1] == std::make_pair(5, 7));

        // Point 9: [7,9]
        r = t.query(9);
        assert(r.size() == 1);

        // Point 1: [1,3]
        r = t.query(1);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(1, 3));
    }

    // Single-point intervals
    {
        IntervalTree t;
        t.insert(2, 2);
        t.insert(4, 4);
        t.insert(2, 6);

        auto r = t.query(2);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(2, 2));
        assert(r[1] == std::make_pair(2, 6));

        r = t.query(4);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(2, 6));
        assert(r[1] == std::make_pair(4, 4));

        r = t.query(3);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(2, 6));
    }

    // Erase tests
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(2, 5);
        t.insert(3, 8);
        t.insert(12, 20);
        assert(t.size() == 4);

        // Erase existing
        assert(t.erase(2, 5));
        assert(t.size() == 3);

        // Erase non-existing
        assert(!t.erase(2, 5));
        assert(!t.erase(99, 100));
        assert(t.size() == 3);

        // Query after erase
        auto r = t.query(4);
        assert(r.size() == 2); // [1,10] and [3,8]
        assert(r[0] == std::make_pair(1, 10));
        assert(r[1] == std::make_pair(3, 8));

        // Erase more
        assert(t.erase(1, 10));
        assert(t.erase(3, 8));
        assert(t.size() == 1);

        r = t.query(4);
        assert(r.empty());

        r = t.query(15);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(12, 20));

        // Erase last
        assert(t.erase(12, 20));
        assert(t.empty());
        r = t.query(15);
        assert(r.empty());
    }

    // Erase and re-query correctness
    {
        IntervalTree t;
        for (int i = 0; i < 20; ++i) {
            t.insert(i, i + 5);
        }
        assert(t.size() == 20);

        // Point 10: intervals [5,10], [6,11], ..., [10,15] overlap
        auto r = t.query(10);
        // [max(0,10-5)..min(19,10)] = intervals [lo,hi] where lo<=10 and hi>=10
        // lo in {5..10}, hi = lo+5 >= 10 => lo >= 5. lo in {5,6,7,8,9,10}
        assert(r.size() == 6);

        // Erase some
        for (int i = 5; i <= 10; ++i) {
            assert(t.erase(i, i + 5));
        }
        assert(t.size() == 14);

        r = t.query(10);
        // lo in {0..4} and 11..19: hi=lo+5>=10 => lo>=5, but 5..10 erased
        // lo=11..19: lo<=10 is false for lo>10, so no overlap at point 10
        assert(r.empty());
    }

    // Nested intervals
    {
        IntervalTree t;
        t.insert(1, 100);
        t.insert(10, 20);
        t.insert(30, 40);
        t.insert(50, 60);

        auto r = t.query(35);
        // [1,100], [30,40]
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(1, 100));
        assert(r[1] == std::make_pair(30, 40));

        r = t.query(55);
        // [1,100], [50,60]
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(1, 100));
        assert(r[1] == std::make_pair(50, 60));
    }

    std::cout << "All tests passed." << std::endl;
    return 0;
}
