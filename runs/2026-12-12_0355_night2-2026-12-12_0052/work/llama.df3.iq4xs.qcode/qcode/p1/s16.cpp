#include <algorithm>
#include <cassert>
#include <vector>
#include <string>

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

    static int getHi(Node* n) { return n ? n->hi : -2000000000; }
    static int getMaxHi(Node* n) { return n ? n->maxHi : -2000000000; }
    static int getMinLo(Node* n) { return n ? n->lo : 2000000000; }
    static int sz(Node* n) { return n ? n->sz : 0; }

    void update(Node* n) {
        n->sz = 1 + sz(n->left) + sz(n->right);
        n->maxHi = n->hi;
        if (n->left) n->maxHi = std::max(n->maxHi, getMaxHi(n->left));
        if (n->right) n->maxHi = std::max(n->maxHi, getMaxHi(n->right));
    }

    Node* insert(Node* node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->lo) {
            auto* r = new Node(0, 0);
            r->lo = node->lo; r->hi = node->hi; r->maxHi = node->maxHi;
            r->sz = node->sz; r->left = node; r->right = nullptr;
            // re-insert
            delete node;
            node = r;
            node->right = insert(node->right, lo, hi);
        } else {
            if (lo <= node->lo) {
                node->right = insert(node->right, lo, hi);
            } else {
                node->right = insert(node->right, lo, hi);
            }
        }
        update(node);
        return node;
    }

    // BST keyed by lo; insert new interval
    Node* insertBST(Node* node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->lo) {
            node->left = insertBST(node->left, lo, hi);
        } else {
            node->right = insertBST(node->right, lo, hi);
        }
        update(node);
        return node;
    }

    void collectOverlap(Node* node, int pt, std::vector<std::pair<int,int>>& out) const {
        if (!node) return;
        if (node->lo <= pt && pt <= node->hi) {
            out.emplace_back(node->lo, node->hi);
        }
        // If left subtree's min lo is <= pt, explore it
        if (node->left && getMinLo(node->left) <= pt) {
            collectOverlap(node->left, pt, out);
        }
        // If max hi in right subtree >= pt, there might be overlaps
        if (node->right && getMaxHi(node->right) >= pt) {
            collectOverlap(node->right, pt, out);
        }
    }

    void collectAll(Node* node, std::vector<std::pair<int,int>>& out) const {
        if (!node) return;
        collectAll(node->left, out);
        out.emplace_back(node->lo, node->hi);
        collectAll(node->right, out);
    }

    Node* eraseBST(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        if (lo < node->lo) {
            node->left = eraseBST(node->left, lo, hi);
        } else if (lo > node->lo) {
            node->right = eraseBST(node->right, lo, hi);
        } else if (hi != node->hi) {
            // same lo, different hi: find which child has it
            if (node->left && node->left->lo == lo && node->left->hi == hi) {
                node->left = eraseBST(node->left, lo, hi);
            } else if (node->right && node->right->lo == lo && node->right->hi == hi) {
                node->right = eraseBST(node->right, lo, hi);
            }
        } else {
            // found exact match
            if (!node->left) {
                auto* r = node->right;
                delete node;
                return r;
            }
            if (!node->right) {
                auto* r = node->left;
                delete node;
                return r;
            }
            // find in-order successor (min in right subtree)
            Node* succ = node->right;
            while (succ->left) succ = succ->left;
            int slo = succ->lo, shi = succ->hi;
            node->right = eraseMin(node->right);
            node->lo = slo;
            node->hi = shi;
        }
        if (node) update(node);
        return node;
    }

    Node* eraseMin(Node* node) {
        if (!node->left) return node->right;
        node->left = eraseMin(node->left);
        update(node);
        return node;
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }

    void insert(int lo, int hi) {
        root_ = insertBST(root_, lo, hi);
    }

    void erase(int lo, int hi) {
        root_ = eraseBST(root_, lo, hi);
    }

    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> out;
        collectOverlap(root_, pt, out);
        return out;
    }

    std::vector<std::pair<int,int>> allIntervals() const {
        std::vector<std::pair<int,int>> out;
        collectAll(root_, out);
        return out;
    }

    bool empty() const { return root_ == nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
        assert(t.allIntervals().empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(6, 10);
        t.insert(3, 8);
        assert(!t.empty());

        auto res = t.query(4);
        // [1,5] and [3,8] overlap point 4
        assert(res.size() == 2);
        bool has15 = false, has38 = false;
        for (auto& [l, h] : res) {
            if (l == 1 && h == 5) has15 = true;
            if (l == 3 && h == 8) has38 = true;
        }
        assert(has15 && has38);

        // Point 7 overlaps [6,10] and [3,8]
        res = t.query(7);
        assert(res.size() == 2);
    }

    // Touching endpoints (closed intervals: [1,5] and [5,10] overlap at point 5)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        auto res = t.query(5);
        assert(res.size() == 2);

        res = t.query(4);
        assert(res.size() == 1); // only [1,5]

        res = t.query(6);
        assert(res.size() == 1); // only [5,10]
    }

    // Point not covered
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(10, 15);
        auto res = t.query(7);
        assert(res.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(6, 10);

        t.erase(3, 8);

        auto res = t.query(4);
        assert(res.size() == 1);
        assert(res[0].first == 1 && res[0].second == 5);

        res = t.query(7);
        assert(res.size() == 1);
        assert(res[0].first == 6 && res[0].second == 10);

        assert(t.allIntervals().size() == 2);
    }

    // Erase all, then empty
    {
        IntervalTree t;
        t.insert(1, 10);
        t.erase(1, 10);
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Duplicate intervals
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(1, 5);
        t.insert(1, 5);
        assert(t.allIntervals().size() == 3);
        t.erase(1, 5);
        assert(t.allIntervals().size() == 2);
    }

    // Larger test
    {
        IntervalTree t;
        t.insert(10, 20);
        t.insert(15, 25);
        t.insert(5, 12);
        t.insert(30, 40);
        t.insert(0, 5);

        auto res = t.query(5);
        // [10,20] no, [15,25] no, [5,12] yes, [30,40] no, [0,5] yes
        assert(res.size() == 2);

        auto res2 = t.query(17);
        // [10,20] yes, [15,25] yes
        assert(res2.size() == 2);

        auto res3 = t.query(35);
        assert(res3.size() == 1);

        auto res4 = t.query(100);
        assert(res4.empty());
    }

    return 0;
}
