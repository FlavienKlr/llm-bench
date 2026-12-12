#include <cassert>
#include <vector>
#include <algorithm>

class IntervalTree {
    struct Node {
        int low, high;
        int maxHigh;
        Node* left;
        Node* right;
        Node(int l, int h) : low(l), high(h), maxHigh(h), left(nullptr), right(nullptr) {}
    };

    Node* root;

    static int maxHighOf(Node* n) { return n ? n->maxHigh : INT_MIN; }

    void pullUp(Node* n) {
        n->maxHigh = std::max({n->high, maxHighOf(n->left), maxHighOf(n->right)});
    }

    Node* insert(Node* node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->low) {
            node->left = insert(node->left, lo, hi);
        } else {
            node->right = insert(node->right, lo, hi);
        }
        node->maxHigh = std::max(node->maxHigh, hi);
        return node;
    }

    Node* minimum(Node* node) {
        while (node->left) node = node->left;
        return node;
    }

    Node* erase(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        if (lo < node->low) {
            if (node->left) node->left = erase(node->left, lo, hi);
        } else if (lo > node->low) {
            if (node->right) node->right = erase(node->right, lo, hi);
        } else {
            if (node->high == hi) {
                if (!node->left) {
                    Node* r = node->right;
                    delete node;
                    return r;
                } else if (!node->right) {
                    Node* l = node->left;
                    delete node;
                    return l;
                } else {
                    Node* succ = minimum(node->right);
                    node->low = succ->low;
                    node->high = succ->high;
                    node->right = erase(node->right, succ->low, succ->high);
                }
            } else {
                if (lo <= node->low) {
                    if (node->left) node->left = erase(node->left, lo, hi);
                } else {
                    if (node->right) node->right = erase(node->right, lo, hi);
                }
            }
        }
        if (node) pullUp(node);
        return node;
    }

    void query(Node* node, int pt, std::vector<std::pair<int,int>>& out) const {
        if (!node) return;
        if (maxHighOf(node) < pt) return;
        if (node->left) query(node->left, pt, out);
        if (node->low <= pt && pt <= node->high)
            out.push_back({node->low, node->high});
        if (node->high >= pt)
            query(node->right, pt, out);
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void insert(int lo, int hi) { assert(lo <= hi); root = insert(root, lo, hi); }

    void erase(int lo, int hi) { root = erase(root, lo, hi); }

    std::vector<std::pair<int,int>> query(int pt) const {
        std::vector<std::pair<int,int>> res;
        query(root, pt, res);
        std::sort(res.begin(), res.end());
        return res;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Test empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(2, 8);
        t.insert(6, 10);
        assert(!t.empty());

        auto r = t.query(3);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(1,5));
        assert(r[1] == std::make_pair(2,8));

        r = t.query(7);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(2,8));
        assert(r[1] == std::make_pair(6,10));

        r = t.query(0);
        assert(r.empty());

        r = t.query(11);
        assert(r.empty());
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);

        auto r = t.query(5);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(1,5));
        assert(r[1] == std::make_pair(5,10));

        r = t.query(10);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(5,10));
        assert(r[1] == std::make_pair(10,15));

        r = t.query(1);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(1,5));

        r = t.query(15);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(10,15));
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(2, 8);
        t.insert(6, 10);
        t.insert(3, 4);

        auto r = t.query(3);
        assert(r.size() == 3); // [1,5],[2,8],[3,4]

        t.erase(3, 4);
        r = t.query(3);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(1,5));
        assert(r[1] == std::make_pair(2,8));

        t.erase(1, 5);
        r = t.query(3);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(2,8));

        t.erase(2, 8);
        r = t.query(3);
        assert(r.empty());

        t.erase(6, 10);
        assert(t.empty());
    }

    // Erase from larger set
    {
        IntervalTree t;
        for (int i = 0; i < 10; i++) t.insert(i, i + 3);
        auto r = t.query(5);
        assert(r.size() == 3); // [3,6],[4,7],[5,8]

        t.erase(4, 7);
        r = t.query(5);
        assert(r.size() == 2);

        t.erase(3, 6);
        r = t.query(5);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(5,8));

        t.erase(5, 8);
        r = t.query(5);
        assert(r.empty());
    }

    return 0;
}
