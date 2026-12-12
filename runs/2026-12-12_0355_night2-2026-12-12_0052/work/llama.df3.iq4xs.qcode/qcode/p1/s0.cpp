#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    int max_hi;
    int lo, hi;
    Node *left = nullptr, *right = nullptr;
    Node(int l, int h) : lo(l), hi(h), max_hi(h) {}
};

int maxHi(const Node *n) { return n ? n->max_hi : INT_MIN; }

void updateMax(Node *n) {
    n->max_hi = n->hi;
    if (n->left)  n->max_hi = std::max(n->max_hi, n->left->max_hi);
    if (n->right) n->max_hi = std::max(n->max_hi, n->right->max_hi);
}

Node *insert(Node *root, int lo, int hi) {
    if (!root) return new Node(lo, hi);
    if (lo <= root->lo) {
        root->right = insert(root->right, lo, hi);
    } else {
        root->left = insert(root->left, lo, hi);
    }
    updateMax(root);
    return root;
}

Node *findMin(Node *root) {
    while (root && root->left) root = root->left;
    return root;
}

Node *removeMin(Node *root, Node *&parent) {
    if (!root->left) {
        Node *r = root->right;
        parent = root->right;
        return r;
    }
    root->left = removeMin(root->left, parent);
    updateMax(root);
    return root;
}

Node *erase(Node *root, int lo, int hi) {
    if (!root) return nullptr;
    if (lo == root->lo && hi == root->hi) {
        if (!root->left && !root->right) return nullptr;
        if (!root->left) { Node *r = root->right; return r; }
        if (!root->right) { Node *l = root->left; return l; }
        Node *parent = root;
        Node *succ = findMin(root->right);
        root->lo = succ->lo;
        root->hi = succ->hi;
        root->right = removeMin(root->right, parent);
    } else if (lo <= root->lo) {
        root->left = erase(root->left, lo, hi);
    } else {
        root->right = erase(root->right, lo, hi);
    }
    updateMax(root);
    return root;
}

void queryPoint(Node *root, int pt, std::vector<std::pair<int,int>> &out) {
    if (!root) return;
    if (root->max_hi < pt) return;
    if (root->lo <= pt && pt <= root->hi)
        out.emplace_back(root->lo, root->hi);
    if (root->left  && root->left->lo  <= pt) queryPoint(root->left,  pt, out);
    if (root->right && root->right->lo <= pt) queryPoint(root->right, pt, out);
}

void freeTree(Node *root) {
    if (!root) return;
    freeTree(root->left);
    freeTree(root->right);
    delete root;
}

int main() {
    // Empty tree returns nothing
    {
        Node *root = nullptr;
        std::vector<std::pair<int,int>> res;
        queryPoint(root, 5, res);
        assert(res.empty());
    }

    // Basic insert and overlap at interior point
    {
        Node *root = nullptr;
        root = insert(root, 1, 10);
        root = insert(root, 5, 15);
        root = insert(root, 20, 30);
        std::vector<std::pair<int,int>> res;
        queryPoint(root, 7, res);
        // (1,10) and (5,15) overlap point 7
        bool found1 = false, found2 = false;
        for (auto &[lo,hi] : res) {
            if (lo==1 && hi==10) found1=true;
            if (lo==5 && hi==15) found2=true;
        }
        assert(found1 && found2 && res.size()==2);
    }

    // Touching endpoints: point at endpoint counts as overlap
    {
        Node *root = nullptr;
        root = insert(root, 3, 7);
        root = insert(root, 7, 12);
        std::vector<std::pair<int,int>> res;
        queryPoint(root, 7, res);
        assert(res.size()==2);
    }

    // Point outside all intervals
    {
        Node *root = nullptr;
        root = insert(root, 1, 5);
        root = insert(root, 10, 20);
        std::vector<std::pair<int,int>> res;
        queryPoint(root, 7, res);
        assert(res.empty());
        queryPoint(root, 0, res);
        assert(res.empty());
        queryPoint(root, 25, res);
        assert(res.empty());
    }

    // Single element tree
    {
        Node *root = insert(nullptr, 5, 10);
        std::vector<std::pair<int,int>> res;
        queryPoint(root, 5, res);
        assert(res.size()==1);
        queryPoint(root, 10, res);
        assert(res.size()==1);
        queryPoint(root, 4, res);
        assert(res.empty());
        queryPoint(root, 11, res);
        assert(res.empty());
    }

    // Erase operations
    {
        Node *root = nullptr;
        root = insert(root, 1, 10);
        root = insert(root, 5, 15);
        root = insert(root, 20, 30);
        root = insert(root, 25, 35);

        // Erase (5,15)
        root = erase(root, 5, 15);
        std::vector<std::pair<int,int>> res;
        queryPoint(root, 7, res);
        assert(res.size()==1 && res[0].first==1 && res[0].second==10);

        // Erase (1,10)
        root = erase(root, 1, 10);
        res.clear();
        queryPoint(root, 7, res);
        assert(res.empty());

        // Query still works for remaining
        res.clear();
        queryPoint(root, 25, res);
        assert(res.size()==2);

        // Erase (20,30)
        root = erase(root, 20, 30);
        res.clear();
        queryPoint(root, 25, res);
        assert(res.size()==1 && res[0].first==25 && res[0].second==35);

        // Erase last element
        root = erase(root, 25, 35);
        res.clear();
        queryPoint(root, 25, res);
        assert(res.empty());
    }

    // Duplicate intervals
    {
        Node *root = nullptr;
        root = insert(root, 5, 10);
        root = insert(root, 5, 10);
        std::vector<std::pair<int,int>> res;
        queryPoint(root, 7, res);
        assert(res.size()==2);
        root = erase(root, 5, 10);
        res.clear();
        queryPoint(root, 7, res);
        assert(res.size()==1);
    }

    // Larger stress-like test
    {
        Node *root = nullptr;
        for (int i = 0; i < 50; ++i)
            root = insert(root, i*2, i*2+5);
        std::vector<std::pair<int,int>> res;
        queryPoint(root, 3, res);
        // intervals (0,5),(2,7) overlap point 3
        assert(res.size()==2);
        res.clear();
        queryPoint(root, 100, res);
        assert(res.empty()); // (48,53) max is 53
        res.clear();
        queryPoint(root, 53, res);
        assert(!res.empty());
    }

    std::puts("All tests passed.");
    return 0;
}
