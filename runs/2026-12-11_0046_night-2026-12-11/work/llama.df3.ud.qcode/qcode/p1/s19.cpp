#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

bool overlap(const Interval& iv, int pt) { return iv.lo <= pt && pt <= iv.hi; }

struct Node {
    Interval iv;
    int maxEnd;
    Node* left;
    Node* right;
    Node(const Interval& i) : iv(i), maxEnd(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
    Node* root;

    void insert(Node*& node, const Interval& iv) {
        if (!node) {
            node = new Node(iv);
            return;
        }
        if (iv.lo <= node->iv.lo) {
            if (!node->left)
                node->left = new Node(iv);
            else
                insert(node->left, iv);
        } else {
            if (!node->right)
                node->right = new Node(iv);
            else
                insert(node->right, iv);
        }
        node->maxEnd = std::max(node->maxEnd, iv.hi);
    }

    static bool isEraseTarget(Node* n, const Interval& target) {
        return n->iv.lo == target.lo && n->iv.hi == target.hi;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;

        bool isTarget = isEraseTarget(node, iv);
        bool goesLeft = iv.lo <= node->iv.lo;

        if (!isTarget) {
            if (goesLeft)
                node->left = erase(node->left, iv);
            else
                node->right = erase(node->right, iv);
        } else {
            if (!node->left && !node->right) {
                delete node;
                return nullptr;
            }
            if (!node->left) {
                Node* tmp = node->right;
                delete node;
                return tmp;
            }
            if (!node->right) {
                Node* tmp = node->left;
                delete node;
                return tmp;
            }
            // two children: find in-order successor (min of right subtree)
            Node* par = node;
            Node* succ = node->right;
            while (succ->left) {
                par = succ;
                succ = succ->left;
            }
            if (par != node)
                par->left = erase(par->left, succ->iv);
            else
                node->right = erase(node->right, succ->iv);
            node->iv = succ->iv;
        }
        if (node) {
            node->maxEnd = node->iv.hi;
            if (node->left)  node->maxEnd = std::max(node->maxEnd, node->left->maxEnd);
            if (node->right) node->maxEnd = std::max(node->maxEnd, node->right->maxEnd);
        }
        return node;
    }

    void query(Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (node->maxEnd < pt) return;
        if (node->left) query(node->left, pt, out);
        if (node->right) query(node->right, pt, out);
        if (overlap(node->iv, pt)) out.push_back(node->iv);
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
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { insert(root, iv); }
    void erase(const Interval& iv)  { root = erase(root, iv); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root, pt, out);
        std::sort(out.begin(), out.end(),
                  [](const Interval& a, const Interval& b) {
                      return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
                  });
        return out;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // ---- empty tree ----
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(!t.empty() == false);
    }

    // ---- basic overlaps ----
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 8});
        t.insert({6, 10});
        t.insert({12, 15});
        assert(!t.empty());

        auto r0 = t.query(0);
        assert(r0.empty());

        auto r1 = t.query(1);
        assert(r1.size() == 1 && r1[0].lo == 1 && r1[0].hi == 5);

        auto r3 = t.query(3);
        assert(r3.size() == 2);
        assert(r3[0] == Interval{1, 5} && r3[1] == Interval{2, 8});

        auto r7 = t.query(7);
        assert(r7.size() == 2);
        assert(r7[0] == Interval{2, 8} && r7[1] == Interval{6, 10});

        auto r11 = t.query(11);
        assert(r11.empty());

        auto r13 = t.query(13);
        assert(r13.size() == 1 && r13[0] == Interval{12, 15});
    }

    // ---- touching endpoints ----
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});
        t.insert({10, 15});

        // point 5 is at the boundary of two intervals
        auto r5 = t.query(5);
        assert(r5.size() == 2);
        assert(r5[0] == Interval{1, 5} && r5[1] == Interval{5, 10});

        // point 10 is at the boundary of two intervals
        auto r10 = t.query(10);
        assert(r10.size() == 2);
        assert(r10[0] == Interval{5, 10} && r10[1] == Interval{10, 15});

        // point 1 is the start
        auto r1 = t.query(1);
        assert(r1.size() == 1 && r1[0] == Interval{1, 5});

        // point 15 is the end
        auto r15 = t.query(15);
        assert(r15.size() == 1 && r15[0] == Interval{10, 15});

        // point 3 strictly inside
        auto r3 = t.query(3);
        assert(r3.size() == 1 && r3[0] == Interval{1, 5});

        // point 0 before all
        assert(t.query(0).empty());

        // point 16 after all
        assert(t.query(16).empty());
    }

    // ---- single-interval-point (lo == hi) ----
    {
        IntervalTree t;
        t.insert({7, 7});
        auto r7 = t.query(7);
        assert(r7.size() == 1 && r7[0] == Interval{7, 7});
        assert(t.query(6).empty());
        assert(t.query(8).empty());
    }

    // ---- erase ----
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 8});
        t.insert({6, 10});
        t.insert({12, 15});

        // erase one
        t.erase({2, 8});
        auto r3 = t.query(3);
        assert(r3.size() == 1 && r3[0] == Interval{1, 5});
        assert(t.query(7).size() == 1);  // {6,10} still there

        // erase another
        t.erase({6, 10});
        assert(t.query(7).empty());

        // erase last remaining
        t.erase({12, 15});
        t.erase({1, 5});
        assert(t.empty());
        assert(t.query(3).empty());
    }

    // ---- erase non-existent (no-op) ----
    {
        IntervalTree t;
        t.insert({1, 5});
        t.erase({2, 3});  // should do nothing harmful
        auto r = t.query(3);
        assert(r.size() == 1 && r[0] == Interval{1, 5});
    }

    // ---- duplicates ----
    {
        IntervalTree t;
        t.insert({3, 6});
        t.insert({3, 6});
        t.insert({3, 6});
        auto r = t.query(4);
        assert(r.size() == 3);
        t.erase({3, 6});
        assert(t.query(4).size() == 2);
        t.erase({3, 6});
        assert(t.query(4).size() == 1);
        t.erase({3, 6});
        assert(t.empty());
    }

    // ---- wider test with many intervals ----
    {
        IntervalTree t;
        for (int i = 0; i < 20; ++i) t.insert({i, i + 4});

        // point 10 overlaps intervals [6,10],[7,11],[8,12],[9,13],[10,14]
        auto r = t.query(10);
        assert(r.size() == 5);

        // erase a few from the middle
        t.erase({8, 12});
        r = t.query(10);
        assert(r.size() == 4);

        // erase all
        for (int i = 0; i < 20; ++i) t.erase({i, i + 4});
        assert(t.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
