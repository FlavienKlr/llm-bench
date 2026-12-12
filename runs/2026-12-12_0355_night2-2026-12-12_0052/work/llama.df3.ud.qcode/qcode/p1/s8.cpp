#include <vector>
#include <algorithm>
#include <cassert>
#include <iostream>

struct IntervalTree {
    struct Node {
        int lo, hi;
        int maxHi;
        Node* left;
        Node* right;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };

    Node* root;

    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    static void pullUp(Node* n) {
        if (n) n->maxHi = std::max(n->hi, std::max(maxHi(n->left), maxHi(n->right)));
    }

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root = insert(root, lo, hi);
    }

    static Node* insert(Node* node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->lo) {
            node->left = insert(node->left, lo, hi);
        } else {
            node->right = insert(node->right, lo, hi);
        }
        pullUp(node);
        return node;
    }

    bool erase(int lo, int hi) {
        bool found = erase(root, lo, hi);
        return found;
    }

    static bool erase(Node*& node, int lo, int hi) {
        if (!node) return false;
        if (node->lo == lo && node->hi == hi) {
            Node* toDelete = node;
            if (!node->left) {
                node = node->right;
            } else if (!node->right) {
                node = node->left;
            } else {
                // Find in-order successor (min of right subtree)
                Node* parent = node;
                Node* succ = node->right;
                while (succ->left) { parent = succ; succ = succ->left; }
                node->lo = succ->lo;
                node->hi = succ->hi;
                if (parent == node) {
                    node->right = erase(node->right, succ->lo, succ->hi);
                } else {
                    parent->left = erase(parent->left, succ->lo, succ->hi);
                }
            }
            delete toDelete;
            if (node) pullUp(node);
            return true;
        }
        if (lo <= node->lo) {
            bool r = erase(node->left, lo, hi);
            pullUp(node);
            return r;
        }
        bool r = erase(node->right, lo, hi);
        pullUp(node);
        return r;
    }

    // Find all intervals [lo, hi] that overlap with point p
    // Overlap definition: lo <= p <= hi (closed intervals)
    void query(int p, std::vector<std::pair<int,int>>& results) const {
        query(root, p, results);
    }

    static void query(Node* node, int p, std::vector<std::pair<int,int>>& results) {
        if (!node) return;
        if (maxHi(node) < p) return; // no interval in subtree can contain p
        if (node->lo <= p) {
            // node's interval [lo,hi] contains p since lo<=p and we need hi>=p
            // but we need hi >= p, which is always true here because we didn't prune
            // Actually: interval is [node->lo, node->hi], overlaps p if node->lo <= p && node->hi >= p
            if (node->hi >= p) {
                results.emplace_back(node->lo, node->hi);
            }
            query(node->left, p, results);
        }
        if (node->lo <= p || maxHi(node->left) >= p) {
            // need to check left subtree too — already done above
        }
        // Check right subtree only if p >= node->lo is false or there might be overlaps
        // Actually simpler: check right if there could be something
        if (p <= node->lo || true) {
            // Just always try right subtree (the maxHi prune handles it)
            query(node->right, p, results);
        }
    }

    void clear() {
        destroy(root);
        root = nullptr;
    }

private:
    static void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        std::vector<std::pair<int,int>> res;
        t.query(5, res);
        assert(res.empty());
        assert(!t.erase(1, 3));
    }

    // Basic insert and overlap
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 7);
        t.insert(8, 10);
        t.insert(12, 15);

        std::vector<std::pair<int,int>> res;
        t.query(4, res);
        // [1,5] and [3,7] overlap 4
        assert(res.size() == 2);

        res.clear();
        t.query(7, res);
        // [3,7] overlaps 7 (touching endpoint), [1,5] does not
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(3, 7));

        res.clear();
        t.query(5, res);
        // [1,5] and [3,7] overlap 5 (touching endpoint)
        assert(res.size() == 2);

        res.clear();
        t.query(0, res);
        // nothing overlaps 0 (all start >= 1)
        assert(res.empty());

        res.clear();
        t.query(15, res);
        // [12,15] overlaps 15 (touching endpoint)
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(12, 15));

        // Erase
        assert(t.erase(3, 7));
        res.clear();
        t.query(4, res);
        // only [1,5] now
        assert(res.size() == 1);
        assert(res[0] == std::make_pair(1, 5));

        assert(!t.erase(100, 200));

        res.clear();
        t.query(5, res);
        // [1,5] overlaps 5
        assert(res.size() == 1);
    }

    // Erase with rebuild
    {
        IntervalTree t;
        for (int i = 0; i < 10; i++) t.insert(i*2, i*2 + 3);
        assert(t.erase(0, 3));
        assert(t.erase(4, 7));
        std::vector<std::pair<int,int>> res;
        t.query(3, res);
        // [2,5] and [6,9] don't cover 3... [2,5] covers 3
        assert(res.size() == 1);
        t.query(5, res);
        assert(res.size() == 1);
        t.query(6, res);
        assert(res.size() == 1);
        t.query(1, res);
        assert(res.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
