#include <algorithm>
#include <cassert>
#include <climits>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
    int low, high;
    std::string name;
};

// lexicographic order on (low, high) so duplicates can be stored
bool operator<(const Interval& a, const Interval& b) {
    if (a.low != b.low) return a.low < b.low;
    return a.high < b.high;
}
bool operator==(const Interval& a, const Interval& b) {
    return a.low == b.low && a.high == b.high;
}

struct Node {
    Interval it;
    int maxHigh;             // max 'high' over this node and its subtree
    Node* left;
    Node* right;
    explicit Node(const Interval& i) : it(i), maxHigh(i.high), left(nullptr), right(nullptr) {}
};

class IntervalTree {
public:
    IntervalTree() : root(nullptr), size_(0) {}
    ~IntervalTree() { destroy(root); }

    void insert(const Interval& it) { root = insertRec(root, it); ++size_; }

    // Removes one interval equal to 'it'. Returns true if removed.
    bool erase(const Interval& it) {
        if (!contains(it)) return false;
        root = eraseRec(root, it);
        --size_;
        return true;
    }

    bool contains(const Interval& it) const {
        const Node* n = root;
        while (n) {
            if (n->it == it) return true;
            n = (it < n->it) ? n->left : n->right;
        }
        return false;
    }

    // All intervals [l,h] with l <= p <= h (touching endpoints count).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        queryRec(root, p, out);
        return out;
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

private:
    Node* root;
    int size_;

    static int maxHigh(const Node* n) { return n ? n->maxHigh : INT_MIN; }

    static void updateMax(Node* n) {
        n->maxHigh = std::max(n->it.high, std::max(maxHigh(n->left), maxHigh(n->right)));
    }

    static Node* insertRec(Node* n, const Interval& it) {
        if (!n) return new Node(it);
        if (it < n->it) n->left = insertRec(n->left, it);
        else            n->right = insertRec(n->right, it);
        updateMax(n);
        return n;
    }

    // removes the first node (in BST order) whose interval equals key
    static Node* eraseRec(Node* n, const Interval& key) {
        if (!n) return nullptr;
        if (key < n->it)      n->left = eraseRec(n->left, key);
        else if (n->it < key) n->right = eraseRec(n->right, key);
        else {
            if (!n->left)  { Node* r = n->right; delete n; return r; }
            if (!n->right) { Node* l = n->left;  delete n; return l; }
            Node* s = n->right;                 // replace with in-order successor
            while (s->left) s = s->left;
            n->it = s->it;
            n->right = eraseRec(n->right, s->it); // successor node exists, will be removed
        }
        updateMax(n);
        return n;
    }

    static void queryRec(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHigh < p) return;   // whole subtree ends before p
        queryRec(n->left, p, out);
        if (n->it.low <= p && n->it.high >= p) out.push_back(n->it);
        queryRec(n->right, p, out);
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
};

static bool has(const std::vector<Interval>& v, int low, int high) {
    for (const auto& it : v)
        if (it.low == low && it.high == high) return true;
    return false;
}

int main() {
    // empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase(Interval{1, 2, "x"}));

    // build a tree
    t.insert(Interval{1, 5, "a"});
    t.insert(Interval{10, 15, "b"});
    t.insert(Interval{3, 8, "c"});
    t.insert(Interval{6, 6, "d"});
    t.insert(Interval{14, 20, "e"});
    assert(t.size() == 5);

    // strict overlaps
    {
        auto r = t.query(4);
        assert(r.size() == 2 && has(r, 1, 5) && has(r, 3, 8));
    }
    // touching endpoints: point 5 is in [1,5] but not in [3,8]; point 8 likewise
    {
        auto r = t.query(5);
        assert(r.size() == 1 && has(r, 1, 5));
        auto r2 = t.query(8);
        assert(r2.size() == 2 && has(r2, 3, 8) && has(r2, 6, 6));
    }
    // single point interval [6,6]
    {
        auto r = t.query(6);
        assert(r.size() == 3 && has(r, 3, 8) && has(r, 6, 6) && has(r, 1, 5) == false);
    }
    // point outside all intervals
    assert(t.query(0).empty());
    assert(t.query(21).empty());
    assert(t.query(9).empty()); // falls in the gap (8,10)
    // boundary at 15 and 14
    {
        auto r = t.query(15);
        assert(r.size() == 2 && has(r, 10, 15) && has(r, 14, 20));
    }

    // erase a leaf-ish interval and re-query
    assert(t.erase(Interval{3, 8, "wrong bounds ignored?"}) == false); // key differs
    assert(t.erase(Interval{3, 8, "c"}));
    assert(t.size() == 4);
    {
        auto r = t.query(4);
        assert(r.size() == 1 && has(r, 1, 5));
        auto r2 = t.query(7);
        assert(r2.size() == 1 && has(r2, 6, 6));
    }

    // erase root [10,15]; successor replacement must keep tree valid
    assert(t.erase(Interval{10, 15, "b"}));
    {
        auto r = t.query(12);
        assert(r.size() == 1 && has(r, 14, 20) == false); // [14,20] does not contain 12
        assert(r.empty());
        auto r2 = t.query(14);
        assert(r2.size() == 1 && has(r2, 14, 20));
    }

    // erase everything, tree back to empty
    while (!t.empty()) {
        // erase smallest remaining interval found via query at its own low bound
        bool removed = t.erase(Interval{1, 5, "a"}) || t.erase(Interval{6, 6, "d"}) ||
                       t.erase(Interval{14, 20, "e"});
        assert(removed);
    }
    assert(t.empty());
    assert(t.query(100).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
