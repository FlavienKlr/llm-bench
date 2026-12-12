#include <algorithm>
#include <cassert>
#include <iostream>
#include <utility>
#include <vector>

using Interval = std::pair<int, int>;

// Interval tree: BST keyed by interval start, augmented with the maximum
// interval end in each subtree. Duplicates are stored with a count.
class IntervalTree {
    struct Node {
        Interval iv;
        int maxHi;
        int count;
        Node *left, *right;
        explicit Node(const Interval& i)
            : iv(i), maxHi(i.second), count(1), left(nullptr), right(nullptr) {}
    };
    Node* root_;

    void fixMax(Node* n) {
        n->maxHi = n->iv.second;
        if (n->left)  n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }
    Node* insertRec(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->left = insertRec(n->left, iv);
        else if (n->iv < iv) n->right = insertRec(n->right, iv);
        else { ++n->count; return n; }
        fixMax(n);
        return n;
    }
    Node* eraseRec(Node* n, const Interval& iv, bool& found) {
        if (!n) return nullptr;
        if (iv < n->iv) n->left = eraseRec(n->left, iv, found);
        else if (n->iv < iv) n->right = eraseRec(n->right, iv, found);
        else {
            found = true;
            if (n->count > 1) --n->count;
            else if (!n->left || !n->right) {
                Node* s = n->left ? n->left : n->right;
                delete n;
                return s;
            } else {
                Node* s = n->right;
                while (s->left) s = s->left;
                Interval succ = s->iv;
                if (s->count > 1) --s->count;
                else n->right = eraseRec(n->right, succ, found);
                n->iv = succ;
            }
        }
        fixMax(n);
        return n;
    }
    static void collect(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHi < p) return;
        collect(n->left, p, out);
        if (n->iv.first <= p) {
            if (n->iv.second >= p)
                for (int i = 0; i < n->count; ++i) out.push_back(n->iv);
            collect(n->right, p, out);
        }
    }
    static void destroy(Node* n) {
        if (n) { destroy(n->left); destroy(n->right); delete n; }
    }
public:
    IntervalTree() : root_(nullptr) {}
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insertRec(root_, iv); }
    bool erase(const Interval& iv) {
        bool found = false;
        root_ = eraseRec(root_, iv, found);
        return found;
    }
    std::vector<Interval> query(int p) const {  // all intervals containing p
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }
    bool empty() const { return root_ == nullptr; }
};

static bool has(const std::vector<Interval>& v, Interval x) {
    return std::find(v.begin(), v.end(), x) != v.end();
}

int main() {
    IntervalTree t;
    assert(t.empty());                       // empty tree behavior
    assert(t.query(0).empty());
    assert(t.query(1000).empty());
    assert(!t.erase({4, 9}));

    t.insert({1, 10});
    t.insert({5, 15});
    t.insert({20, 30});
    t.insert({30, 30});
    t.insert({-5, -1});
    assert(!t.empty());

    auto q = t.query(5);                     // plain overlap
    assert(q.size() == 2 && has(q, {1, 10}) && has(q, {5, 15}));
    q = t.query(25);
    assert(q.size() == 1 && has(q, {20, 30}));
    q = t.query(100);                        // outside range
    assert(q.empty());

    q = t.query(1);                          // touching endpoints count
    assert(q.size() == 2 && has(q, {1, 10}));
    q = t.query(10);
    assert(q.size() == 2 && has(q, {1, 10}) && has(q, {5, 15}));
    q = t.query(15);
    assert(q.size() == 1 && has(q, {5, 15}));
    q = t.query(30);
    assert(q.size() == 2 && has(q, {20, 30}) && has(q, {30, 30}));
    q = t.query(-1);
    assert(q.size() == 1 && has(q, {-5, -1}));
    q = t.query(-6);
    assert(q.empty());

    assert(t.erase({5, 15}));                // erase works
    assert(!has(t.query(5), {5, 15}) && t.query(5).size() == 1);
    assert(t.query(15).empty());
    assert(!t.erase({5, 15}));               // already gone
    assert(!t.erase({42, 42}));              // never present

    t.insert({7, 7});                        // duplicates via counts
    t.insert({7, 7});
    assert(t.query(7).size() == 2);
    assert(t.erase({7, 7}));
    assert(t.query(7).size() == 1);
    assert(t.erase({7, 7}));
    assert(t.query(7).empty());

    IntervalTree big;                        // larger structured check
    for (int i = 0; i < 20; ++i) big.insert({(i * 7) % 20, i + 100});
    q = big.query(50);                       // [i, i+100] contains 50: all 20
    assert(q.size() == 20);

    std::cout << "All tests passed.\n";
    return 0;
}
