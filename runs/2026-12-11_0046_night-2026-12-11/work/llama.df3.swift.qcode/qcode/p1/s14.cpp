#include <bits/stdc++.h>
using namespace std;

struct IntervalTree {
    struct Node {
        int lo, hi, maxEnd;
        Node* left;
        Node* right;
        Node(int l, int h) : lo(l), hi(h), maxEnd(h), left(nullptr), right(nullptr) {}
    };

    Node* root = nullptr;

    static int nodeMaxEnd(Node* n) { return n ? n->maxEnd : INT_MIN; }

    void update(Node* n) {
        if (!n) return;
        n->maxEnd = n->hi;
        if (n->left)  n->maxEnd = max(n->maxEnd, n->left->maxEnd);
        if (n->right) n->maxEnd = max(n->maxEnd, n->right->maxEnd);
    }

    Node* insert(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (lo <= n->lo) {
            n->left = insert(n->left, lo, hi);
        } else {
            n->right = insert(n->right, lo, hi);
        }
        update(n);
        return n;
    }

    Node* insert(int lo, int hi) {
        root = insert(root, lo, hi);
    }

    Node* minimum(Node* n) {
        while (n && n->left) n = n->left;
        return n;
    }

    Node* eraseNode(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        if (lo < n->lo) {
            n->left = eraseNode(n->left, lo, hi);
        } else if (lo > n->lo) {
            n->right = eraseNode(n->right, lo, hi);
        } else if (hi != n->hi) {
            n->right = eraseNode(n->right, lo, hi);
        } else {
            // Found the node to erase
            if (!n->left) {
                Node* r = n->right;
                delete n;
                return r;
            }
            if (!n->right) {
                Node* l = n->left;
                delete n;
                return l;
            }
            Node* succ = minimum(n->right);
            n->lo = succ->lo;
            n->hi = succ->hi;
            n->right = eraseNode(n->right, succ->lo, succ->hi);
        }
        update(n);
        return n;
    }

    void erase(int lo, int hi) {
        root = eraseNode(root, lo, hi);
    }

    void query(Node* n, int pt, vector<pair<int,int>>& out) const {
        if (!n) return;
        if (n->maxEnd < pt) return;
        if (n->left) query(n->left, pt, out);
        if (n->lo <= pt && pt <= n->hi) out.push_back({n->lo, n->hi});
        if (n->lo > pt) query(n->right, pt, out);
    }

    vector<pair<int,int>> query(int pt) const {
        vector<pair<int,int>> out;
        query(root, pt, out);
        sort(out.begin(), out.end());
        return out;
    }

    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }

    ~IntervalTree() { clear(root); }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        auto res = t.query(5);
        assert(res.empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 15);
        t.insert(6, 10);

        auto res = t.query(4);
        // [1,5] and [3,8] overlap point 4
        assert(res.size() == 2);
        assert(res[0] == make_pair(1, 5));
        assert(res[1] == make_pair(3, 8));

        auto res2 = t.query(12);
        assert(res2.size() == 1);
        assert(res2[0] == make_pair(10, 15));

        auto res3 = t.query(7);
        assert(res3.size() == 2);
        assert((res3[0] == make_pair(3, 8) && res3[1] == make_pair(6, 10)));
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 3);
        t.insert(3, 5);
        t.insert(5, 7);

        auto res = t.query(3);
        assert(res.size() == 2);
        assert(res[0] == make_pair(1, 3));
        assert(res[1] == make_pair(3, 5));

        auto res2 = t.query(5);
        assert(res2.size() == 2);
        assert(res2[0] == make_pair(3, 5));
        assert(res2[1] == make_pair(5, 7));
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 15);

        auto res = t.query(4);
        assert(res.size() == 2);

        t.erase(1, 5);
        res = t.query(4);
        assert(res.size() == 1);
        assert(res[0] == make_pair(3, 8));

        t.erase(3, 8);
        res = t.query(4);
        assert(res.empty());

        res = t.query(12);
        assert(res.size() == 1);
    }

    // No result query
    {
        IntervalTree t;
        t.insert(2, 4);
        t.insert(6, 8);
        auto res = t.query(5);
        assert(res.empty());
    }

    return 0;
}
