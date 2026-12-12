#include <cassert>
#include <algorithm>
#include <vector>
#include <iostream>
#include <memory>

struct Interval {
    int lo, hi;
    Interval() : lo(0), hi(0) {}
    Interval(int l, int h) : lo(l), hi(h) {}
    bool overlaps(int pt) const { return lo <= pt && pt <= hi; }
};

class IntervalTree {
    struct Node {
        Interval iv;
        int max_end;
        std::vector<int> pts; // sorted points overlapping this node's interval
        Node* left;
        Node* right;
        Node(int l, int h) : iv(l, h), max_end(h), left(nullptr), right(nullptr) {}
    };

    Node* root;

    void updateMax(Node* n) {
        n->max_end = n->iv.hi;
        if (n->left) n->max_end = std::max(n->max_end, n->left->max_end);
        if (n->right) n->max_end = std::max(n->max_end, n->right->max_end);
    }

    void rebuild(Node* n) {
        n->pts.clear();
        if (n->left) {
            n->pts.insert(n->pts.end(), n->left->pts.begin(), n->left->pts.end());
        }
        n->pts.push_back(n->iv.lo);
        if (n->right) {
            n->pts.insert(n->pts.end(), n->right->pts.begin(), n->right->pts.end());
        }
        std::sort(n->pts.begin(), n->pts.end());
    }

    Node* insert(Node* node, Interval iv) {
        if (!node) return new Node(iv.lo, iv.hi);
        if (iv.lo <= node->iv.lo) {
            node->right = insert(node->right, iv);
        } else {
            node->left = insert(node->left, iv);
        }
        updateMax(node);
        rebuild(node);
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, Interval iv) {
        if (!node) return nullptr;
        if (iv.lo < node->iv.lo) {
            node->left = erase(node->left, iv);
        } else if (iv.lo > node->iv.lo) {
            node->right = erase(node->right, iv);
        } else {
            // Found node with matching lo; check hi
            if (iv.hi == node->iv.hi) {
                if (!node->left) {
                    Node* r = node->right;
                    delete node;
                    return r;
                }
                if (!node->right) {
                    Node* l = node->left;
                    delete node;
                    return l;
                }
                Node* succ = minValueNode(node->right);
                node->iv = succ->iv;
                node->right = erase(node->right, succ->iv);
            } else if (iv.hi < node->iv.hi) {
                node->left = erase(node->left, iv);
            } else {
                node->right = erase(node->right, iv);
            }
        }
        if (!node) return nullptr;
        updateMax(node);
        rebuild(node);
        return node;
    }

    void query(Node* node, int pt, std::vector<Interval>& out) {
        if (!node) return;
        for (int p : node->pts) {
            if (p == pt) {
                // Need to check which actual intervals overlap pt from this subtree
                // Actually pts stores all lo values in subtree... let me rethink
            }
        }
        // Simpler approach: just traverse
        if (node->max_end >= pt) {
            // There might be overlapping intervals in this subtree
            // We do a full traversal since we store all lo values
        }
        if (node->left && node->left->max_end >= pt) {
            query(node->left, pt, out);
        }
        // Check this node
        if (node->iv.overlaps(pt)) {
            out.push_back(node->iv);
        }
        if (node->right && node->right->max_end >= pt) {
            query(node->right, pt, out);
        }
    }

    void inorder(Node* n, std::vector<Interval>& out) {
        if (!n) return;
        inorder(n->left, out);
        out.push_back(n->iv);
        inorder(n->right, out);
    }

    void free(Node* n) {
        if (!n) return;
        free(n->left);
        free(n->right);
        delete n;
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { free(root); }

    void insert(Interval iv) { root = insert(root, iv); }
    void erase(Interval iv) { root = erase(root, iv); }

    std::vector<Interval> query(int pt) {
        std::vector<Interval> out;
        query(root, pt, out);
        return out;
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        auto res = t.query(0);
        assert(res.empty());
    }

    // Basic overlap and non-overlap
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        t.insert(Interval(3, 7));
        t.insert(Interval(8, 10));
        t.insert(Interval(0, 1));

        auto res = t.query(3);
        // [1,5] overlaps 3, [3,7] overlaps 3, [0,1] does not, [8,10] does not
        assert(res.size() == 2);

        // Touching endpoint: query at 5 -> [1,5] overlaps, [3,7] overlaps, [8,10] no
        auto res2 = t.query(5);
        assert(res2.size() == 2);

        // Touching endpoint: query at 0 -> [0,1] overlaps, [1,5] no (0<1 so 0 not in [1,5])
        auto res3 = t.query(0);
        assert(res3.size() == 1);

        // No overlap
        auto res4 = t.query(20);
        assert(res4.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        t.insert(Interval(3, 7));
        t.insert(Interval(8, 10));

        auto res = t.query(4);
        assert(res.size() == 2); // [1,5] and [3,7]

        t.erase(Interval(1, 5));
        auto res2 = t.query(4);
        assert(res2.size() == 1); // only [3,7]

        t.erase(Interval(3, 7));
        auto res3 = t.query(4);
        assert(res3.empty());

        t.erase(Interval(8, 10));
        auto res4 = t.query(9);
        assert(res4.empty());
    }

    // Touching endpoints edge case
    {
        IntervalTree t;
        t.insert(Interval(1, 3));
        t.insert(Interval(3, 5));
        auto res = t.query(3);
        assert(res.size() == 2); // both contain 3
    }

    std::cout << "All tests passed.\n";
    return 0;
}
