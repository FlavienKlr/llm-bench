#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    Interval iv;
    int maxEnd;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
  private:
    Node* root;

    static int maxEnd(Node* n) { return n ? n->maxEnd : INT32_MIN; }

    static void pullUp(Node* n) {
        if (!n) return;
        n->maxEnd = std::max({n->iv.hi, maxEnd(n->left), maxEnd(n->right)});
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv.lo <= node->iv.lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        pullUp(node);
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv.lo < node->iv.lo) {
            node->left = erase(node->left, iv);
        } else if (iv.lo > node->iv.lo) {
            node->right = erase(node->right, iv);
        } else {
            // Found the node to erase (match on lo; if multiple, erase first found)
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
        }
        pullUp(node);
        return node;
    }

    void queryOverlap(Node* node, int point, std::vector<Interval>& result) const {
        if (!node) return;
        if (node->maxEnd < point) return;
        queryOverlap(node->left, point, result);
        if (node->iv.lo <= point && point <= node->iv.hi) {
            result.push_back(node->iv);
        }
        if (node->iv.lo <= point) {
            queryOverlap(node->right, point, result);
        }
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

  public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void insert(const Interval& iv) { root = insert(root, iv); }

    void erase(const Interval& iv) { root = erase(root, iv); }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        queryOverlap(root, point, result);
        return result;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Test on empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
    }

    // Basic insert and query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({6, 9});
        assert(!t.empty());

        // Point 4 overlaps [1,5] and [3,8]
        auto res = t.query(4);
        bool found15 = false, found38 = false, found1015 = false;
        for (auto& r : res) {
            if (r.lo == 1 && r.hi == 5) found15 = true;
            if (r.lo == 3 && r.hi == 8) found38 = true;
            if (r.lo == 10) found1015 = true;
        }
        assert(found15 && found38 && !found1015);
    }

    // Touching endpoints (closed intervals: point == lo or point == hi counts)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 6});
        t.insert({6, 10});

        // Point 3 overlaps [1,3] and [3,6]
        auto res = t.query(3);
        assert(res.size() == 2);

        // Point 6 overlaps [3,6] and [6,10]
        res = t.query(6);
        assert(res.size() == 2);

        // Point 0 overlaps nothing
        res = t.query(0);
        assert(res.empty());

        // Point 11 overlaps nothing
        res = t.query(11);
        assert(res.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({6, 9});

        // Erase [3,8]
        t.erase({3, 8});

        // Point 4 should only overlap [1,5] now
        auto res = t.query(4);
        bool found15 = false;
        for (auto& r : res) {
            if (r.lo == 1 && r.hi == 5) found15 = true;
            if (r.lo == 3) assert(false); // should not find erased interval
        }
        assert(found15);
        assert(res.size() == 1);
    }

    // Erase root, tree still works
    {
        IntervalTree t;
        t.insert({5, 10});
        t.insert({2, 6});
        t.insert({12, 20});

        t.erase({5, 10});

        auto res = t.query(5);
        // [2,6] contains 5
        bool found26 = false;
        for (auto& r : res) {
            if (r.lo == 2 && r.hi == 6) found26 = true;
        }
        assert(found26);

        res = t.query(15);
        assert(res.size() == 1);
        assert(res[0].lo == 12 && res[0].hi == 20);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
