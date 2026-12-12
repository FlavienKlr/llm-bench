#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    Interval iv;
    int maxHi;
    Node* left;
    Node* right;
    Node(Interval iv) : iv(iv), maxHi(iv.hi), left(nullptr), right(nullptr) {}
};

int maxHiOf(Node* n) { return n ? n->maxHi : -2147483648; }
int loOf(Node* n) { return n ? n->iv.lo : -2147483648; }
int hiOf(Node* n) { return n ? n->iv.hi : -2147483648; }

void updateMax(Node* n) {
    if (!n) return;
    n->maxHi = std::max({n->iv.hi, maxHiOf(n->left), maxHiOf(n->right)});
}

void split(Node*& n, int lo, Node*& left, Node*& right) {
    int half = (loOf(n) + hiOf(n)) / 2;
    if (lo <= half) {
        left = n;
        if (n->iv.lo <= half) {
            split(n->right, lo, left->right, right);
        } else {
            left->right = n->right;
            n->right = nullptr;
        }
        n = n->left;
        left->left = nullptr;
    } else {
        right = n;
        if (n->iv.hi >= half) {
            split(n->left, lo, left, right->left);
        } else {
            left = n->left;
            n->left = nullptr;
        }
        n = n->right;
        right->right = nullptr;
    }
    updateMax(left);
    updateMax(right);
}

Node* merge(Node* a, Node* b) {
    if (!a) return b;
    if (!b) return a;
    if (loOf(a) >= loOf(b)) std::swap(a, b);
    if (loOf(a) <= loOf(b)) {
        a->right = merge(a->right, b);
    } else {
        b->left = merge(b->left, a);
    }
    updateMax(a);
    return a;
}

void insert(Node*& root, Interval iv) {
    if (!root) { root = new Node(iv); return; }
    Node *left = nullptr, *right = nullptr;
    split(root, iv.lo, left, right);
    root = merge(merge(left, new Node(iv)), right);
}

void query(Node* root, int pt, int offset, std::vector<Interval>& out) {
    if (!root) return;
    if (root->iv.lo <= pt && pt <= root->iv.hi)
        out.push_back({root->iv.lo + offset, root->iv.hi + offset});
    if (root->left && maxHiOf(root->left) >= pt)
        query(root->left, pt, offset, out);
    if (root->right && loOf(root->right) <= pt)
        query(root->right, pt, offset, out);
}

void erase(Node*& root, Interval iv, int offset) {
    if (!root) return;
    if (root->iv.lo + offset == iv.lo && root->iv.hi + offset == iv.hi) {
        Node* tmp = merge(root->left, root->right);
        delete root;
        root = tmp;
        return;
    }
    if (maxHiOf(root->left) >= root->iv.lo + offset) {
        erase(root->left, iv, offset + loOf(root));
    } else {
        erase(root->right, iv, offset + hiOf(root) + 1);
    }
    updateMax(root);
}

void destroy(Node* root) {
    if (!root) return;
    destroy(root->left);
    destroy(root->right);
    delete root;
}

int main() {
    // Empty tree query
    {
        Node* root = nullptr;
        std::vector<Interval> res;
        query(root, 5, 0, res);
        assert(res.empty());
    }

    // Basic overlaps
    {
        Node* root = nullptr;
        insert(root, {1, 5});
        insert(root, {3, 8});
        insert(root, {10, 15});
        insert(root, {6, 9});

        std::vector<Interval> res;
        query(root, 4, 0, res);
        std::sort(res.begin(), res.end());
        // Intervals overlapping point 4: [1,5] and [3,8]
        assert(res.size() == 2);
        assert(res[0].lo == 1 && res[0].hi == 5);
        assert(res[1].lo == 3 && res[1].hi == 8);

        res.clear();
        query(root, 12, 0, res);
        assert(res.size() == 1);
        assert(res[0].lo == 10 && res[0].hi == 15);

        // Point not covered by any interval
        res.clear();
        query(root, 20, 0, res);
        assert(res.empty());
    }

    // Touching endpoints (inclusive)
    {
        Node* root = nullptr;
        insert(root, {2, 4});
        insert(root, {4, 6});
        insert(root, {6, 8});

        std::vector<Interval> res;
        query(root, 4, 0, res);
        std::sort(res.begin(), res.end());
        assert(res.size() == 2);
        assert(res[0].lo == 2 && res[0].hi == 4);
        assert(res[1].lo == 4 && res[1].hi == 6);

        res.clear();
        query(root, 6, 0, res);
        std::sort(res.begin(), res.end());
        assert(res.size() == 2);
        assert(res[0].lo == 4 && res[0].hi == 6);
        assert(res[1].lo == 6 && res[1].hi == 8);
    }

    // Erase
    {
        Node* root = nullptr;
        insert(root, {1, 5});
        insert(root, {3, 8});
        insert(root, {10, 15});
        insert(root, {6, 9});

        erase(root, {3, 8}, 0);

        std::vector<Interval> res;
        query(root, 4, 0, res);
        std::sort(res.begin(), res.end());
        assert(res.size() == 1);
        assert(res[0].lo == 1 && res[0].hi == 5);

        res.clear();
        query(root, 7, 0, res);
        assert(res.size() == 1);
        assert(res[0].lo == 6 && res[0].hi == 9);

        erase(root, {1, 5}, 0);
        erase(root, {10, 15}, 0);
        erase(root, {6, 9}, 0);

        res.clear();
        query(root, 4, 0, res);
        assert(res.empty());

        res.clear();
        query(root, 12, 0, res);
        assert(res.empty());
    }

    // Larger stress-like test
    {
        Node* root = nullptr;
        for (int i = 0; i < 50; ++i)
            insert(root, {i * 2, i * 2 + 3});

        std::vector<Interval> res;
        query(root, 20, 0, res);
        // i*2 <= 20 <= i*2+3  =>  i in {9,10} (18..21, 20..23)
        assert(res.size() == 2);

        for (int i = 0; i < 50; ++i)
            erase(root, {i * 2, i * 2 + 3}, 0);
        res.clear();
        query(root, 20, 0, res);
        assert(res.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
