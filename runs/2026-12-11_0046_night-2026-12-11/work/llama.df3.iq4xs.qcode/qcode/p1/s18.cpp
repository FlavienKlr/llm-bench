#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    Interval intv;
    int maxHi;
    Node* left;
    Node* right;
    Node(const Interval& i) : intv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;

    static int maxHi(Node* n) { return n ? n->maxHi : -1'000'000'000; }

    static void push(Node* n) {
        n->maxHi = std::max(n->intv.hi, std::max(maxHi(n->left), maxHi(n->right)));
    }

    Node* insert(Node* node, const Interval& intv) {
        if (!node) return new Node(intv);
        if (intv < node->intv)
            node->left = insert(node->left, intv);
        else
            node->right = insert(node->right, intv);
        push(node);
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, const Interval& intv) {
        if (!node) return nullptr;
        if (intv < node->intv)
            node->left = erase(node->left, intv);
        else if (node->intv.hi < intv.hi)  // intv > node->intv by lo
            node->right = erase(node->right, intv);
        else {
            // Found a node with matching lo
            if (node->intv.hi == intv.hi) {
                if (!node->left) { Node* r = node->right; delete node; return r; }
                if (!node->right) { Node* r = node->left; delete node; return r; }
                Node* succ = minValueNode(node->right);
                node->intv = succ->intv;
                node->right = erase(node->right, succ->intv);
            } else {
                // intv.hi < node->intv.hi — shouldn't normally happen for exact erase
                node->right = erase(node->right, intv);
            }
        }
        push(node);
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& result) const {
        if (!node) return;
        if (node->maxHi < point) return;
        query(node->left, point, result);
        if (node->intv.lo <= point && point <= node->intv.hi)
            result.push_back(node->intv);
        else if (node->intv.lo > point)
            return;
        query(node->right, point, result);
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

    void insert(const Interval& intv) { root = insert(root, intv); }

    void erase(const Interval& intv) { root = erase(root, intv); }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        query(root, point, result);
        return result;
    }

    bool empty() const { return root == nullptr; }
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
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({6, 9});

        // Point 4 overlaps [1,5] and [3,8]
        auto r = t.query(4);
        assert(r.size() == 2);

        // Point 7 overlaps [3,8] and [6,9]
        r = t.query(7);
        assert(r.size() == 2);

        // Point 12 overlaps [10,15]
        r = t.query(12);
        assert(r.size() == 1);

        // Point 0 overlaps nothing
        r = t.query(0);
        assert(r.empty());

        // Point 20 overlaps nothing
        r = t.query(20);
        assert(r.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({2, 4});
        t.insert({4, 6});
        t.insert({6, 8});

        // Point 4 is the endpoint of both [2,4] and [4,6]
        auto r = t.query(4);
        assert(r.size() == 2);

        // Point 6 is endpoint of [4,6] and [6,8]
        r = t.query(6);
        assert(r.size() == 2);

        // Point 2 is start of [2,4]
        r = t.query(2);
        assert(r.size() == 1);

        // Point 8 is end of [6,8]
        r = t.query(8);
        assert(r.size() == 1);
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({3, 7});
        t.insert({5, 12});
        t.insert({8, 20});

        auto r = t.query(6);
        assert(r.size() == 3); // [1,10],[3,7],[5,12]

        t.erase({3, 7});
        r = t.query(6);
        assert(r.size() == 2); // [1,10],[5,12]

        t.erase({1, 10});
        r = t.query(6);
        assert(r.size() == 1); // [5,12]

        t.erase({5, 12});
        r = t.query(6);
        assert(r.empty());

        t.erase({8, 20});
        assert(t.empty());
        assert(t.query(9).empty());
    }

    // Single element tree
    {
        IntervalTree t;
        t.insert({5, 5});
        auto r = t.query(5);
        assert(r.size() == 1);
        assert(t.query(4).empty());
        assert(t.query(6).empty());
        t.erase({5, 5});
        assert(t.empty());
    }

    // Many intervals, stress a bit
    {
        IntervalTree t;
        for (int i = 0; i < 50; ++i) {
            t.insert({i * 2, i * 2 + 5});
        }
        // Point 10: intervals where lo<=10<=hi => 2i<=10 and 10<=2i+5 => i<=5 and i>=2.5 => i in [3,5]
        auto r = t.query(10);
        int count = 0;
        for (int iv : r) assert(iv.lo <= 10 && 10 <= iv.hi);
        assert(r.size() == 3); // i=3:{6,11}, i=4:{8,13}, i=5:{10,15}

        // Erase middle one
        t.erase({8, 13});
        r = t.query(10);
        assert(r.size() == 2);
        for (auto& iv : r) assert(iv.lo <= 10 && 10 <= iv.hi);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
