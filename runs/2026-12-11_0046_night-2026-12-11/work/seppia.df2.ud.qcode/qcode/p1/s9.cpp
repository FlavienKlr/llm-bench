#include <cassert>
#include <vector>
#include <algorithm>

struct Interval {
    int lo, hi;
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        Node* left;
        Node* right;
        Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
    };

    int maxEnd(const Interval& a, const Interval& b) { return std::max(a.hi, b.hi); }

    int nodeMaxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    Node* insert(Node* node, const Interval& iv) {
        if (!node) return new Node(iv);
        if (iv.lo <= node->iv.lo) {
            node->left = insert(node->left, iv);
        } else {
            node->right = insert(node->right, iv);
        }
        node->maxHi = maxEnd(nodeMaxHi(node->left), maxEnd(node->iv.hi, nodeMaxHi(node->right)));
        return node;
    }

    Node* minValueNode(Node* node) {
        Node* cur = node;
        while (cur && cur->left) cur = cur->left;
        return cur;
    }

    Node* erase(Node* node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv.lo < node->iv.lo) {
            node->left = erase(node->left, iv);
        } else if (iv.lo > node->iv.lo) {
            node->right = erase(node->right, iv);
        } else if (iv.hi != node->iv.hi) {
            node->right = erase(node->right, iv);
        } else {
            // Found the node to erase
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
        // Recompute maxHi
        node->maxHi = maxEnd(node->iv.hi, maxEnd(nodeMaxHi(node->left), nodeMaxHi(node->right)));
        return node;
    }

    void query(Node* node, int point, std::vector<Interval>& result) const {
        if (!node) return;
        if (node->maxHi < point) return; // no interval in subtree can contain point
        query(node->left, point, result);
        if (node->iv.lo <= point && point <= node->iv.hi) {
            result.push_back(node->iv);
        }
        // Only go right if the left subtree's maxHi already handled; 
        // but we need to check right too (intervals with lo > node->iv.lo might also contain point)
        if (node->iv.lo <= point) {
            query(node->right, point, result);
        }
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    Node* root = nullptr;

public:
    ~IntervalTree() { destroy(root); }

    void insert(const Interval& iv) { root = ::insert(root, iv); }

    void erase(const Interval& iv) { root = ::erase(root, iv); }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> result;
        query(root, point, result);
        std::sort(result.begin(), result.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        return result;
    }

    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());

    // Basic insert and query
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({6, 10});
    t.insert({12, 15});
    assert(!t.empty());

    // Point 4 overlaps [1,5] and [3,8]
    auto res = t.query(4);
    assert(res.size() == 2);
    assert((res[0] == Interval{1,5} && res[1] == Interval{3,8}));

    // Point 7 overlaps [3,8] and [6,10]
    res = t.query(7);
    assert(res.size() == 2);
    assert((res[0] == Interval{3,8} && res[1] == Interval{6,10}));

    // Point 1 overlaps only [1,5]
    res = t.query(1);
    assert(res.size() == 1);
    assert(res[0] == Interval{1,5});

    // Touching endpoints: point 5 overlaps [1,5] and [3,8]
    res = t.query(5);
    assert(res.size() == 2);

    // Touching endpoints: point 8 overlaps [3,8] and [6,10]
    res = t.query(8);
    assert(res.size() == 2);

    // Point 11 overlaps nothing
    res = t.query(11);
    assert(res.empty());

    // Point 0 overlaps nothing
    res = t.query(0);
    assert(res.empty());

    // Point 13 overlaps [12,15]
    res = t.query(13);
    assert(res.size() == 1);
    assert(res[0] == Interval{12,15});

    // Erase [3,8]
    t.erase({3, 8});

    // Now point 4 overlaps only [1,5]
    res = t.query(4);
    assert(res.size() == 1);
    assert(res[0] == Interval{1,5});

    // Point 7 overlaps only [6,10]
    res = t.query(7);
    assert(res.size() == 1);
    assert(res[0] == Interval{6,10});

    // Point 3 overlaps [1,5]
    res = t.query(3);
    assert(res.size() == 1);
    assert(res[0] == Interval{1,5});

    // Erase [1,5]
    t.erase({1, 5});
    res = t.query(4);
    assert(res.empty());

    // Erase [6,10]
    t.erase({6, 10});
    res = t.query(7);
    assert(res.empty());

    // Erase [12,15] - tree should be empty now
    t.erase({12, 15});
    assert(t.empty());
    res = t.query(13);
    assert(res.empty());

    // Re-insert after all erased
    t.insert({2, 4});
    t.insert({4, 6});
    res = t.query(4);
    assert(res.size() == 2);
    assert((res[0] == Interval{2,4} && res[1] == Interval{4,6}));

    // Point at boundary
    res = t.query(2);
    assert(res.size() == 1);
    assert(res[0] == Interval{2,4});

    res = t.query(6);
    assert(res.size() == 1);
    assert(res[0] == Interval{4,6});

    // Duplicate intervals
    t.insert({2, 4});
    res = t.query(3);
    assert(res.size() == 2);

    // Erase one duplicate
    t.erase({2, 4});
    res = t.query(3);
    assert(res.size() == 1);
    assert(res[0] == Interval{2,4});

    return 0;
}
