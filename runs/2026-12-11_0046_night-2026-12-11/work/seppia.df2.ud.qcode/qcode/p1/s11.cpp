#include <algorithm>
#include <cassert>
#include <iostream>
#include <optional>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

namespace std {
template <> struct hash<Interval> {
    size_t operator()(const Interval& i) const {
        return hash<long long>{}((long long)i.lo << 32 | (unsigned)i.hi);
    }
};
}

class IntervalTree {
    struct Node {
        Interval iv;
        int maxEnd;
        Node* left;
        Node* right;
        Node(const Interval& i) : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
    };

    Node* root;

    static int maxEnd(const Node* n) { return n ? n->maxEnd : INT32_MIN; }

    static void pull(Node* n) {
        n->maxEnd = max({n->iv.hi, maxEnd(n->left), maxEnd(n->right)});
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->iv) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        pull(node);
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* remove(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv < node->iv) {
            node->left = remove(node->left, iv);
        } else if (node->iv < iv) {
            node->right = remove(node->right, iv);
        } else {
            // Found the node to remove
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
            node->right = remove(node->right, succ->iv);
        }
        pull(node);
        return node;
    }

    void query(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (pt < node->maxEnd) {
            query(node->left, pt, out);
            if (node->iv.lo <= pt && pt <= node->iv.hi) {
                out.push_back(node->iv);
            }
            query(node->right, pt, out);
        }
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root = insert(root, iv); }

    bool erase(const Interval& iv) {
        if (!contains(iv)) return false;
        root = remove(root, iv);
        return true;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root, pt, out);
        return out;
    }

    bool contains(const Interval& iv) const {
        const Node* cur = root;
        while (cur) {
            if (iv == cur->iv) return true;
            cur = (iv < cur->iv) ? cur->left : cur->right;
        }
        return false;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
        assert(!t.erase({1, 3}));
    }

    // Basic insert and overlap query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 12});
        t.insert({6, 9});

        assert(!t.empty());

        // Point 4 overlaps [1,5] and [3,8]
        auto res = t.query(4);
        assert(res.size() == 2);

        // Point 10 overlaps [10,12] and [6,9]? No, 9 < 10.
        res = t.query(10);
        assert(res.size() == 1);

        // Point 6 overlaps [3,8] and [6,9]
        res = t.query(6);
        assert(res.size() == 2);
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});

        // Point 5 touches both
        auto res = t.query(5);
        assert(res.size() == 2);

        // Point 0 overlaps none
        res = t.query(0);
        assert(res.empty());

        // Point 11 overlaps none
        res = t.query(11);
        assert(res.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 12});

        assert(t.erase({3, 8}));
        assert(!t.erase({3, 8})); // Already erased

        auto res = t.query(4);
        assert(res.size() == 1);
        assert(res[0].lo == 1 && res[0].hi == 5);

        assert(t.erase({1, 5}));
        assert(t.erase({10, 12}));
        assert(t.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
