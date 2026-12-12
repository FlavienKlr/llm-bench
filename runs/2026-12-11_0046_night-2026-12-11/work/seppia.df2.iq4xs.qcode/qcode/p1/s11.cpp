#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct IntervalTree {
    struct Interval {
        int lo, hi;
        int id;
        bool operator<(const Interval& o) const { return lo < o.lo; }
    };

    struct Node {
        Interval interval;
        int max_end;
        Node* left;
        Node* right;
        Node(const Interval& iv) : interval(iv), max_end(iv.hi), left(nullptr), right(nullptr) {}
    };

    Node* root;

    IntervalTree() : root(nullptr) {}

    ~IntervalTree() { destroy(root); }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    static int maxEnd(Node* n) { return n ? n->max_end : -1; }

    static void update(Node* n) {
        if (!n) return;
        n->max_end = n->interval.hi;
        if (n->left) n->max_end = std::max(n->max_end, n->left->max_end);
        if (n->right) n->max_end = std::max(n->max_end, n->right->max_end);
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv < node->interval) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        update(node);
        return node;
    }

    Node* findMin(Node* node) {
        while (node && node->left) node = node->left;
        return node;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (!(iv < node->interval) && !(node->interval < iv)) {
            if (!node->left) {
                Node* r = node->right;
                delete node;
                return r;
            }
            Node* minNode = findMin(node->right);
            node->interval = minNode->interval;
            node->right = erase(node->right, minNode->interval);
        } else if (iv < node->interval) {
            node->left = erase(node->left, iv);
        } else {
            node->right = erase(node->right, iv);
        }
        update(node);
        return node;
    }

    void query(Node* node, int pt, std::vector<Interval>& out) {
        if (!node) return;
        if (node->max_end < pt) return;
        query(node->left, pt, out);
        if (node->interval.lo <= pt && node->interval.hi >= pt) {
            out.push_back(node->interval);
        }
        if (node->interval.lo <= pt) {
            query(node->right, pt, out);
        }
    }

    void insert(const Interval& iv) { root = insert(root, iv); }
    void erase(const Interval& iv) { root = erase(root, iv); }

    std::vector<Interval> query(int pt) {
        std::vector<Interval> result;
        query(root, pt, result);
        std::sort(result.begin(), result.end(), [](const Interval& a, const Interval& b) {
            return a.id < b.id;
        });
        return result;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto r = t.query(5);
        assert(r.empty());
    }

    // Basic overlap
    {
        IntervalTree t;
        t.insert({1, 5, 1});
        t.insert({3, 8, 2});
        t.insert({10, 15, 3});
        t.insert({6, 9, 4});

        auto r = t.query(5);
        // [1,5] and [3,8] overlap 5
        assert(r.size() == 2);
        assert(r[0].id == 1);
        assert(r[1].id == 2);

        r = t.query(7);
        // [3,8] and [6,9] overlap 7
        assert(r.size() == 2);
        assert(r[0].id == 2);
        assert(r[1].id == 4);

        r = t.query(10);
        // [10,15] overlaps 10
        assert(r.size() == 1);
        assert(r[0].id == 3);

        assert(!t.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({1, 3, 1});
        t.insert({3, 5, 2});
        t.insert({5, 7, 3});

        auto r = t.query(3);
        assert(r.size() == 2);
        assert(r[0].id == 1);
        assert(r[1].id == 2);

        r = t.query(5);
        assert(r.size() == 2);
        assert(r[0].id == 2);
        assert(r[1].id == 3);

        // Point not covered
        r = t.query(0);
        assert(r.empty());
        r = t.query(8);
        assert(r.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 10, 1});
        t.insert({2, 5, 2});
        t.insert({6, 8, 3});
        t.insert({4, 7, 4});

        auto r = t.query(5);
        assert(r.size() == 4); // all overlap 5

        t.erase({2, 5, 2});
        r = t.query(5);
        assert(r.size() == 3);
        assert(r[0].id == 1);
        assert(r[1].id == 3);
        assert(r[2].id == 4);

        t.erase({1, 10, 1});
        r = t.query(5);
        assert(r.size() == 2);
        assert(r[0].id == 3);
        assert(r[1].id == 4);

        t.erase({6, 8, 3});
        t.erase({4, 7, 4});
        assert(t.empty());
        r = t.query(5);
        assert(r.empty());
    }

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
