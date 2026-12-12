#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    int maxEnd;
    Interval iv;
    Node *left, *right;
    Node(const Interval& i) : maxEnd(i.hi), iv(i), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;

    static int maxEnd(Node* n) { return n ? n->maxEnd : -1'000'000'000; }

    void update(Node* n) {
        n->maxEnd = std::max({n->iv.hi, maxEnd(n->left), maxEnd(n->right)});
    }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv.lo <= node->iv.lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        update(node);
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur->left) cur = cur->left;
        return cur;
    }

    Node* remove(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv.lo < node->iv.lo) {
            node->left = remove(node->left, iv);
        } else if (iv.lo > node->iv.lo) {
            node->right = remove(node->right, iv);
        } else if (iv.hi != node->iv.hi) {
            node->right = remove(node->right, iv);
        } else {
            // found the node to remove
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
        update(node);
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& out) const {
        if (!node) return;
        if (point < node->iv.lo && point > maxEnd(node->left)) return;
        if (node->left) query(node->left, point, out);
        if (point >= node->iv.lo && point <= node->iv.hi)
            out.push_back(node->iv);
        if (node->right && point <= node->maxEnd)
            query(node->right, point, out);
    }

public:
    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroy(root); }

    void insert(const Interval& iv) { root = insert(root, iv); }
    void erase(const Interval& iv) { root = remove(root, iv); }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> out;
        query(root, point, out);
        return out;
    }

    bool empty() const { return root == nullptr; }

private:
    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());

    // Basic overlaps
    t.insert({10, 20});
    t.insert({15, 25});
    t.insert({5,  12});
    t.insert({30, 40});
    assert(!t.empty());

    {
        auto r = t.query(11);
        // [10,20] and [5,12] overlap 11
        assert(r.size() == 2);
    }
    {
        auto r = t.query(35);
        // only [30,40]
        assert(r.size() == 1);
        assert(r[0].lo == 30 && r[0].hi == 40);
    }
    {
        auto r = t.query(100);
        assert(r.empty());
    }

    // Touching endpoints: interval [20,30] touches [10,20] at 20 and [30,40] at 30
    t.insert({20, 30});
    {
        auto r = t.query(20);
        // [10,20], [15,25], [20,30] overlap at 20
        assert(r.size() == 3);
    }
    {
        auto r = t.query(30);
        // [15,25] hi=25 < 30? no, 25<30 doesn't overlap. [20,30],[30,40] overlap at 30
        // Actually [15,25]: hi=25 < 30 so no. [20,30] yes, [30,40] yes
        assert(r.size() == 2);
    }

    // Erase
    t.erase({10, 20});
    {
        auto r = t.query(20);
        // [15,25] and [20,30] remain (lost [10,20])
        assert(r.size() == 2);
    }
    {
        auto r = t.query(11);
        // [5,12] and [15,25] — [15,25] doesn't overlap 11. Only [5,12]
        assert(r.size() == 1);
        assert(r[0].lo == 5 && r[0].hi == 12);
    }

    // Erase remaining
    t.erase({15, 25});
    t.erase({5, 12});
    t.erase({20, 30});
    t.erase({30, 40});
    assert(t.empty());
    assert(t.query(0).empty());

    std::cout << "All tests passed.\n";
}
