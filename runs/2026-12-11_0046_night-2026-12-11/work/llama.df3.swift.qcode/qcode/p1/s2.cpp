#include <cassert>
#include <iostream>
#include <vector>
#include <algorithm>

class IntervalTree {
private:
    struct Node {
        int low, high;
        int maxHigh;
        Node *left, *right;
        int sz;
        Node(int l, int h) : low(l), high(h), maxHigh(h), left(nullptr), right(nullptr), sz(1) {}
    };

    int sz(Node* n) { return n ? n->sz : 0; }
    int mx(Node* n) { return n ? n->maxHigh : -2147483648; }

    void pull(Node* n) {
        n->sz = 1 + sz(n->left) + sz(n->right);
        n->maxHigh = std::max({n->high, mx(n->left), mx(n->right)});
    }

    // Build balanced tree
    Node* build(std::vector<std::pair<int,int>>& ivs, int l, int r) {
        if (l > r) return nullptr;
        int m = (l + r) / 2;
        Node* node = new Node(ivs[m].first, ivs[m].second);
        node->left = build(ivs, l, m - 1);
        node->right = build(ivs, m + 1, r);
        pull(node);
        return node;
    }

    Node* insert(Node* node, int low, int high) {
        if (!node) return new Node(low, high);
        if (low <= node->low) {
            node->left = insert(node->left, low, high);
        } else {
            node->right = insert(node->right, low, high);
        }
        pull(node);
        return node;
    }

    Node* minValue(Node* node) {
        while (node->left) node = node->left;
        return node;
    }

    Node* erase(Node* node, int low, int high) {
        if (!node) return nullptr;
        if (low == node->low && high == node->high) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto l = node->left; delete node; return l; }
            Node* succ = minValue(node->right);
            node->low = succ->low; node->high = succ->high;
            node->right = erase(node->right, succ->low, succ->high);
        } else if (low < node->low) {
            node->left = erase(node->left, low, high);
        } else {
            node->right = erase(node->right, low, high);
        }
        pull(node);
        return node;
    }

    void query(Node* node, int point, std::vector<std::pair<int,int>>& out) {
        if (!node) return;
        if (node->maxHigh < point) return;
        if (node->left) query(node->left, point, out);
        if (node->low <= point && point <= node->high)
            out.push_back({node->low, node->high});
        if (node->right && node->low <= point)
            query(node->right, point, out);
    }

    void clear(Node* node) {
        if (!node) return;
        clear(node->left); clear(node->right); delete node;
    }

    Node* root = nullptr;
    std::vector<std::pair<int,int>> all;

public:
    void insert(int low, int high) {
        all.push_back({low, high});
        std::sort(all.begin(), all.end());
        clear(root);
        root = build(all, 0, (int)all.size() - 1);
    }

    void erase(int low, int high) {
        auto it = std::find(all.begin(), all.end(), std::make_pair(low, high));
        if (it != all.end()) all.erase(it);
        std::sort(all.begin(), all.end());
        clear(root);
        if (!all.empty()) root = build(all, 0, (int)all.size() - 1);
    }

    std::vector<std::pair<int,int>> query(int point) {
        std::vector<std::pair<int,int>> result;
        query(root, point, result);
        return result;
    }

    bool empty() { return all.empty(); }
    ~IntervalTree() { clear(root); }
};

int main() {
    // Empty tree
    IntervalTree t1;
    assert(t1.empty());
    assert(t1.query(5).empty());

    // Basic overlaps
    IntervalTree t;
    t.insert(1, 5);
    t.insert(3, 8);
    t.insert(10, 15);
    t.insert(6, 9);

    auto res = t.query(4);
    assert(res.size() == 2); // [1,5] and [3,8]

    res = t.query(7);
    assert(res.size() == 2); // [3,8] and [6,9]

    res = t.query(12);
    assert(res.size() == 1); // [10,15]

    res = t.query(20);
    assert(res.empty());

    // Touching endpoints
    IntervalTree t2;
    t2.insert(1, 5);
    t2.insert(5, 10);
    res = t2.query(5);
    assert(res.size() == 2); // both contain point 5

    res = t2.query(1);
    assert(res.size() == 1);

    res = t2.query(10);
    assert(res.size() == 1);

    // Erase
    IntervalTree t3;
    t3.insert(1, 10);
    t3.insert(5, 15);
    t3.insert(20, 30);
    assert(t3.query(7).size() == 2);

    t3.erase(5, 15);
    assert(t3.query(7).size() == 1);

    res = t3.query(7);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(1, 10));

    t3.erase(1, 10);
    assert(t3.query(7).empty());
    assert(t3.query(25).size() == 1);

    t3.erase(20, 30);
    assert(t3.query(25).empty());

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
