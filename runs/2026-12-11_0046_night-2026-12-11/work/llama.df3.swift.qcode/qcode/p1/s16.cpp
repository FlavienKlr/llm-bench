#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>
using namespace std;

struct IntervalTree {
    struct Node {
        int low, high;
        int maxHigh;
        vector<int> intervals; // all intervals stored here have this low
        Node* left;
        Node* right;
        Node(int l, int h) : low(l), high(h), maxHigh(h), left(nullptr), right(nullptr) {}
    };

    Node* root;

    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    static Node* clone(Node* n) {
        if (!n) return nullptr;
        Node* c = new Node(n->low, n->high);
        c->maxHigh = n->maxHigh;
        c->intervals = n->intervals;
        c->left = clone(n->left);
        c->right = clone(n->right);
        return c;
    }

    void insert(int low, int high) {
        root = insert(root, low, high);
    }

    Node* insert(Node* node, int low, int high) {
        if (!node) return new Node(low, high);
        if (low == node->low) {
            node->intervals.push_back(high);
            node->maxHigh = max(node->maxHigh, high);
            return node;
        }
        if (low < node->low) {
            node->left = insert(node->left, low, high);
        } else {
            node->right = insert(node->right, low, high);
        }
        node->maxHigh = max(node->maxHigh, max(high, node->left ? node->left->maxHigh : INT32_MIN));
        node->maxHigh = max(node->maxHigh, node->right ? node->right->maxHigh : INT32_MIN);
        return node;
    }

    vector<pair<int,int>> query(int pt) {
        vector<pair<int,int>> res;
        query(root, pt, res);
        sort(res.begin(), res.end());
        return res;
    }

    void query(Node* node, int pt, vector<pair<int,int>>& res) {
        if (!node) return;
        if (node->maxHigh < pt) return;
        query(node->left, pt, res);
        if (node->low <= pt) {
            for (int h : node->intervals) {
                if (h >= pt) res.push_back({node->low, h});
            }
        }
        if (node->low <= pt) query(node->right, pt, res);
    }

    void erase(int low, int high) {
        erase(root, low, high);
    }

    void erase(Node* node, int low, int high) {
        if (!node) return;
        if (node->low == low) {
            auto& vec = node->intervals;
            vec.erase(remove(vec.begin(), vec.end(), high), vec.end());
            node->maxHigh = node->high;
            for (int h : vec) node->maxHigh = max(node->maxHigh, h);
            if (node->left) node->maxHigh = max(node->maxHigh, node->left->maxHigh);
            if (node->right) node->maxHigh = max(node->maxHigh, node->right->maxHigh);
            return;
        }
        if (low < node->low) erase(node->left, low, high);
        else erase(node->right, low, high);
    }

    bool empty() { return root == nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        auto r = t.query(7);
        assert(r.size() == 2);
        assert(r[0] == make_pair(1, 10));
        assert(r[1] == make_pair(5, 15));

        r = t.query(20);
        assert(r.size() == 1);
        assert(r[0] == make_pair(20, 30));

        r = t.query(25);
        assert(r.size() == 1);

        r = t.query(100);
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

        r = t.query(1);
        assert(r.size() == 1);
        assert(r[0] == make_pair(1, 5));

        r = t.query(15);
        assert(r.size() == 1);
        assert(r[0] == make_pair(10, 15));
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(1, 20);
        t.insert(5, 15);

        auto r = t.query(7);
        assert(r.size() == 3);

        t.erase(1, 10);
        r = t.query(7);
        assert(r.size() == 2);

        t.erase(5, 15);
        r = t.query(7);
        assert(r.size() == 1);
        assert(r[0] == make_pair(1, 20));
    }

    // Duplicate intervals
    {
        IntervalTree t;
        t.insert(3, 7);
        t.insert(3, 7);
        auto r = t.query(5);
        assert(r.size() == 2);
        t.erase(3, 7);
        r = t.query(5);
        assert(r.size() == 1);
    }

    cout << "All tests passed." << endl;
    return 0;
}
