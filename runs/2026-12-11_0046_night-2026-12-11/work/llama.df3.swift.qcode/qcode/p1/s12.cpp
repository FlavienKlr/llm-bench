#include <vector>
#include <algorithm>
#include <cassert>

struct IntervalTree {
    struct Interval { int lo, hi; };
    struct Node {
        Interval iv;
        int maxEnd;
        Node *left, *right;
        Node(Interval i) : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
    };
    Node* root = nullptr;

    int maxEnd(const Node* n) { return n ? n->maxEnd : -2147483648; }

    Node* insert(Node* node, Interval iv) {
        if (!node) return new Node(iv);
        if (iv.lo <= node->iv.lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        if (iv.hi > node->maxEnd) node->maxEnd = iv.hi;
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* remove(Node* node, Interval iv) {
        if (!node) return nullptr;
        if (iv.lo == node->iv.lo && iv.hi == node->iv.hi) {
            if (!node->left) { auto r = node->right; delete node; return r; }
            if (!node->right) { auto r = node->left; delete node; return r; }
            Node* succ = minValueNode(node->right);
            node->iv = succ->iv;
            node->maxEnd = node->iv.hi;
            Node* tmp = node->right;
            node->right = remove(node->right, succ->iv);
            node->maxEnd = std::max(node->maxEnd, maxEnd(node->right));
            return node;
        }
        if (iv.lo <= node->iv.lo) {
            node->left = remove(node->left, iv);
        } else {
            node->right = remove(node->right, iv);
        }
        node->maxEnd = std::max(node->iv.hi, std::max(maxEnd(node->left), maxEnd(node->right)));
        return node;
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    void insert(Interval iv) { root = insert(root, iv); }
    void erase(Interval iv) { root = remove(root, iv); }
    ~Destroyer() {}
    struct Destroyer { ~Destroyer() {} };
    ~IntervalTree() { destroy(root); }

    void query(Node* node, int pt, std::vector<Interval>& res) {
        if (!node) return;
        if (node->maxEnd < pt) return;
        if (node->left) query(node->left, pt, res);
        if (node->iv.lo <= pt && pt <= node->iv.hi) res.push_back(node->iv);
        if (node->iv.lo > pt && node->left) query(node->left, pt, res);
        if (node->right) query(node->right, pt, res);
    }

    std::vector<Interval> query(int pt) {
        std::vector<Interval> res;
        query(root, pt, res);
        return res;
    }
};

int main() {
    // empty tree
    IntervalTree t0;
    assert(t0.query(5).empty());

    // basic overlaps
    IntervalTree t;
    t.insert({1, 5});
    t.insert({3, 7});
    t.insert({8, 10});
    t.insert({12, 15});

    auto r = t.query(4);
    assert(r.size() == 2);

    r = t.query(1);
    assert(r.size() == 1 && r[0].lo == 1 && r[0].hi == 5);

    r = t.query(8);
    assert(r.size() == 1 && r[0].lo == 8 && r[0].hi == 10);

    // point not covered
    r = t.query(11);
    assert(r.empty());

    // touching endpoint (inclusive)
    IntervalTree t2;
    t2.insert({1, 3});
    t2.insert({3, 5});
    r = t2.query(3);
    assert(r.size() == 2);

    // erase
    t.erase({3, 7});
    r = t.query(4);
    assert(r.size() == 1 && r[0].lo == 1);

    r = t.query(9);
    assert(r.size() == 1 && r[0].lo == 8);

    // erase from empty
    IntervalTree t3;
    // erase non-existent (should not crash)
    t3.erase({1, 2});
    assert(t3.query(1).empty());

    return 0;
}
