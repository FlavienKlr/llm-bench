#include <vector>
#include <algorithm>
#include <cassert>

struct IntervalTree {
    struct Node {
        int low, high, maxHigh;
        Node *left, *right;
        Node(int l, int h) : low(l), high(h), maxHigh(h), left(nullptr), right(nullptr) {}
    };

    Node* root;

    IntervalTree() : root(nullptr) {}

    Node* insert(Node* node, int low, int high) {
        if (!node) return new Node(low, high);
        if (low <= node->low) {
            node->left = insert(node->left, low, high);
        } else {
            node->right = insert(node->right, low, high);
        }
        if (high > node->maxHigh) node->maxHigh = high;
        return node;
    }

    void insert(int low, int high) { root = insert(root, low, high); }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, int low, int high) {
        if (!node) return nullptr;
        if (low < node->low) {
            node->left = erase(node->left, low, high);
        } else if (low > node->low) {
            node->right = erase(node->right, low, high);
        } else if (high == node->high) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto l = node->left; delete node; return l; }
            Node* tmp = minValueNode(node->right);
            node->low = tmp->low;
            node->high = tmp->high;
            node->right = erase(node->right, tmp->low, tmp->high);
        } else {
            node->right = erase(node->right, low, high);
        }
        if (!node) return nullptr;
        node->maxHigh = node->high;
        if (node->left && node->left->maxHigh > node->maxHigh) node->maxHigh = node->left->maxHigh;
        if (node->right && node->right->maxHigh > node->maxHigh) node->maxHigh = node->right->maxHigh;
        return node;
    }

    void erase(int low, int high) { root = erase(root, low, high); }

    void query(Node* node, int point, std::vector<std::pair<int,int>>& out) {
        if (!node) return;
        if (node->maxHigh < point) return;
        if (node->left) query(node->left, point, out);
        if (node->low <= point && point <= node->high)
            out.push_back({node->low, node->high});
        if (node->right && node->right->low <= point)
            query(node->right, point, out);
    }

    std::vector<std::pair<int,int>> query(int point) {
        std::vector<std::pair<int,int>> out;
        query(root, point, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    ~IntervalTree() { destroy(root); }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.query(0).empty());
        assert(t.query(5).empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert(16, 21);
        t.insert(5, 8);
        t.insert(10, 13);
        t.insert(17, 19);

        auto r = t.query(10);
        assert(r.size() == 2);
        assert((r[0] == std::make_pair(5,8) || r[0] == std::make_pair(10,13)));
        assert((r[1] == std::make_pair(5,8) || r[1] == std::make_pair(10,13)));

        // Point 18 overlaps [16,21] and [17,19]
        r = t.query(18);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(16,21));
        assert(r[1] == std::make_pair(17,19));

        // Point 6 overlaps [5,8] only
        r = t.query(6);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(5,8));

        // Point 25 overlaps nothing
        r = t.query(25);
        assert(r.empty());
    }

    // Touching endpoints (closed intervals)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        // Point 5 overlaps both intervals (closed)
        auto r = t.query(5);
        assert(r.size() == 2);
    }

    // Erase
    {
        IntervalTree t;
        t.insert(10, 20);
        t.insert(5, 15);
        t.insert(25, 30);

        t.erase(10, 20);

        auto r = t.query(12);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(5, 15));

        r = t.query(27);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(25, 30));

        // Erase remaining
        t.erase(5, 15);
        t.erase(25, 30);
        assert(t.query(12).empty());
        assert(t.query(27).empty());
    }

    return 0;
}
