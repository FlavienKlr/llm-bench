#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct IntervalTree {
    struct Node {
        int lo, hi;
        int maxHi;
        Node *left, *right;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };

    Node* root = nullptr;

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root = insert(root, lo, hi);
    }

    void erase(int lo, int hi) {
        root = erase(root, lo, hi);
    }

    void query(int pt, std::vector<std::pair<int,int>>& out) const {
        query(root, pt, out);
    }

    bool empty() const { return root == nullptr; }

private:
    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    static void pullUp(Node* n) {
        n->maxHi = std::max({n->hi, maxHi(n->left), maxHi(n->right)});
    }

    static Node* rotateRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        pullUp(y);
        pullUp(x);
        return x;
    }

    static Node* rotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        pullUp(x);
        pullUp(y);
        return y;
    }

    static int balanceFactor(Node* n) {
        if (!n) return 0;
        int h = 0;
        Node* cur = n;
        // quick height approximation using size heuristic
        // We'll compute actual depth below
        return 0;
    }

    static int depth(Node* n) {
        if (!n) return 0;
        return 1 + std::max(depth(n->left), depth(n->right));
    }

    static Node* balance(Node* p) {
        if (!p) return nullptr;
        pullUp(p);
        int dL = depth(p->left), dR = depth(p->right);
        if (dL - dR > 1) {
            if (depth(p->left->left) < depth(p->left->right))
                p->left = rotateLeft(p->left);
            return rotateRight(p);
        }
        if (dR - dL > 1) {
            if (depth(p->right->right) < depth(p->right->left))
                p->right = rotateRight(p->right);
            return rotateLeft(p);
        }
        return p;
    }

    static Node* insert(Node* node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->lo)
            node->left = insert(node->left, lo, hi);
        else
            node->right = insert(node->right, lo, hi);
        return balance(node);
    }

    static void freeNode(Node* n) {
        if (!n) return;
        freeNode(n->left);
        freeNode(n->right);
        delete n;
    }

    static Node* minimum(Node* n) {
        while (n->left) n = n->left;
        return n;
    }

    static Node* erase(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        if (lo < node->lo) {
            node->left = erase(node->left, lo, hi);
        } else if (lo > node->lo) {
            node->right = erase(node->right, lo, hi);
        } else {
            // Found exact match on lo — erase this node if hi matches too
            if (node->hi == hi) {
                if (!node->left) {
                    Node* r = node->right;
                    delete node;
                    return r;
                }
                Node* succ = minimum(node->right);
                node->lo = succ->lo;
                node->hi = succ->hi;
                node->right = erase(node->right, succ->lo, succ->hi);
            } else {
                node->right = erase(node->right, lo, hi);
            }
        }
        return balance(node);
    }

    void query(Node* node, int pt, std::vector<std::pair<int,int>>& out) const {
        if (!node) return;
        if (node->lo <= pt && pt <= node->hi)
            out.emplace_back(node->lo, node->hi);
        if (node->left && node->left->maxHi >= pt)
            query(node->left, pt, out);
        if (node->right && node->lo <= pt)
            query(node->right, pt, out);
        else if (!node->right || node->lo > pt)
            query(node->right, pt, out);
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        std::vector<std::pair<int,int>> res;
        t.query(5, res);
        assert(res.empty());
    }

    // Basic overlap
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(3, 7);
        t.insert(15, 20);
        t.insert(7, 12);
        assert(!t.empty());

        std::vector<std::pair<int,int>> res;
        t.query(5, res);
        // [1,10] overlaps 5, [3,7] overlaps 5, [7,12] overlaps 5
        assert(res.size() == 3);
        t.query(15, res);
        // [15,20] overlaps 15
        assert(res.size() == 1);
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);

        std::vector<std::pair<int,int>> res;
        t.query(5, res);
        assert(res.size() == 2); // [1,5] and [5,10]
        t.query(10, res);
        assert(res.size() == 2); // [5,10] and [10,15]
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(3, 7);
        t.insert(15, 20);
        t.erase(3, 7);

        std::vector<std::pair<int,int>> res;
        t.query(5, res);
        assert(res.size() == 1); // only [1,10]

        t.erase(1, 10);
        t.query(5, res);
        assert(res.empty());

        t.erase(15, 20);
        assert(t.empty());
    }

    // Query on point with no overlap
    {
        IntervalTree t;
        t.insert(2, 4);
        t.insert(6, 8);
        std::vector<std::pair<int,int>> res;
        t.query(5, res);
        assert(res.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
