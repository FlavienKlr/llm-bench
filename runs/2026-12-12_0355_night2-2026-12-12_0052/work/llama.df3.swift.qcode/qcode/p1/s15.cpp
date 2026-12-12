#include <cassert>
#include <vector>
#include <algorithm>

struct IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        Node *left, *right;
        Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };
    Node *root = nullptr;

    static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }
    static void upd(Node* n) { if (n) n->maxHi = std::max(n->hi, std::max(maxHi(n->left), maxHi(n->right))); }

    Node* insert(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (lo <= n->lo) {
            n->left = insert(n->left, lo, hi);
        } else {
            n->right = insert(n->right, lo, hi);
        }
        upd(n);
        return n;
    }

    Node* minNode(Node* n) { while (n && n->left) n = n->left; return n; }

    Node* erase(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        if (lo < n->lo) { n->left = erase(n->left, lo, hi); }
        else if (lo > n->lo) { n->right = erase(n->right, lo, hi); }
        else if (hi != n->hi) { n->right = erase(n->right, lo, hi); }
        else {
            if (!n->left) { auto r = n->right; del(n); return r; }
            if (!n->right) { auto l = n->left; del(n); return l; }
            Node* succ = minNode(n->right);
            n->lo = succ->lo; n->hi = succ->hi;
            n->right = erase(n->right, succ->lo, succ->hi);
        }
        upd(n);
        return n;
    }

    void collect(Node* n, int pt, std::vector<std::pair<int,int>>& out) const {
        if (!n || n->maxHi < pt) return;
        if (n->left) collect(n->left, pt, out);
        if (n->lo <= pt && pt <= n->hi) out.push_back({n->lo, n->hi});
        if (n->lo > pt) collect(n->right, pt, out);
    }

    void query(int pt, std::vector<std::pair<int,int>>& out) const {
        collect(root, pt, out);
        std::sort(out.begin(), out.end());
    }

    void free(Node* n) { if (n) { free(n->left); free(n->right); delete n; } }
    ~IntervalTree() { free(root); }

    static void del(Node* n) { delete n; }
};

int main() {
    // Empty tree query
    {
        IntervalTree t;
        std::vector<std::pair<int,int>> res;
        t.query(5, res);
        assert(res.empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.root = t.insert(t.root, 1, 5);
        t.root = t.insert(t.root, 3, 7);
        t.root = t.insert(t.root, 8, 10);
        t.root = t.insert(t.root, 2, 3);
        std::vector<std::pair<int,int>> res;
        // point 4: overlaps [1,5] and [3,7]
        t.query(4, res);
        assert((res == std::vector<std::pair<int,int>>{{1,5},{3,7}}));
        // point 9: only [8,10]
        t.query(9, res);
        assert((res == std::vector<std::pair<int,int>>{{8,10}}));
        // point 0: nothing
        t.query(0, res);
        assert(res.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.root = t.insert(t.root, 1, 3);
        t.root = t.insert(t.root, 3, 5);
        t.root = t.insert(t.root, 5, 8);
        std::vector<std::pair<int,int>> res;
        // point 3: [1,3] and [3,5]
        t.query(3, res);
        assert((res == std::vector<std::pair<int,int>>{{1,3},{3,5}}));
        // point 5: [3,5] and [5,8]
        t.query(5, res);
        assert((res == std::vector<std::pair<int,int>>{{3,5},{5,8}}));
    }

    // Erase
    {
        IntervalTree t;
        t.root = t.insert(t.root, 1, 5);
        t.root = t.insert(t.root, 3, 7);
        t.root = t.insert(t.root, 8, 10);
        t.root = t.insert(t.root, 2, 3);

        // erase [1,5]
        t.root = t.erase(t.root, 1, 5);
        std::vector<std::pair<int,int>> res;
        t.query(4, res);
        assert((res == std::vector<std::pair<int,int>>{{3,7}}));

        // erase [3,7]
        t.root = t.erase(t.root, 3, 7);
        t.query(4, res);
        res.clear();
        t.query(4, res);
        assert(res.empty());

        // erase [8,10]
        t.root = t.erase(t.root, 8, 10);
        t.query(9, res);
        res.clear();
        t.query(9, res);
        assert(res.empty());

        // Only [2,3] remains
        t.query(2, res);
        assert((res == std::vector<std::pair<int,int>>{{2,3}}));
        t.query(3, res);
        res.clear();
        t.query(3, res);
        assert((res == std::vector<std::pair<int,int>>{{2,3}}));

        // erase last
        t.root = t.erase(t.root, 2, 3);
        res.clear();
        t.query(2, res);
        assert(res.empty());
    }

    return 0;
}
