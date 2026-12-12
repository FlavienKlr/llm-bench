#include <cassert>
#include <climits>
#include <algorithm>
#include <utility>
#include <vector>

// Interval tree: BST keyed by (low, high), augmented with subtree max high.
struct IntervalTree {
    using Interval = std::pair<int,int>; // [low, high], inclusive

    struct Node {
        Interval iv;
        int maxHigh;
        Node* left;
        Node* right;
        explicit Node(const Interval& i) : iv(i), maxHigh(i.second), left(nullptr), right(nullptr) {}
    };

    Node* root = nullptr;

    static int maxHighOf(Node* n) { return n ? n->maxHigh : INT_MIN; }

    static int maxOf3(Interval iv, int l, int r) {
        return std::max(iv.second, std::max(l, r));
    }

    void insert(const Interval& iv) { root = insertRec(root, iv); }

    bool erase(const Interval& iv) {
        Node* old = root;
        root = eraseRec(root, iv);
        return root != old; // always true; presence check done via find below
    }

    bool contains(const Interval& iv) const { return findRec(root, iv) != nullptr; }

    // All intervals [l,h] with l <= p <= h (endpoints count as overlapping).
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        queryRec(root, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    ~IntervalTree() { clear(root); }

private:
    Node* findRec(Node* n, const Interval& iv) const {
        if (!n) return nullptr;
        if (iv == n->iv) return n;
        return findRec(iv < n->iv ? n->left : n->right, iv);
    }

    Node* insertRec(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->left = insertRec(n->left, iv);
        else if (n->iv < iv) n->right = insertRec(n->right, iv);
        n->maxHigh = maxOf3(n->iv, maxHighOf(n->left), maxHighOf(n->right));
        return n;
    }

    Node* eraseMinRec(Node* n) {
        if (!n->left) { Node* r = n->right; delete n; return r; }
        n->left = eraseMinRec(n->left);
        n->maxHigh = std::max(n->iv.second, maxHighOf(n->right));
        return n;
    }

    Node* eraseRec(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (iv < n->iv) n->left = eraseRec(n->left, iv);
        else if (n->iv < iv) n->right = eraseRec(n->right, iv);
        else if (!n->left) { Node* r = n->right; delete n; return r; }
        else if (!n->right) { Node* l = n->left; delete n; return l; }
        else { // two children: copy in-order successor, then delete it
            Node* s = n->right;
            while (s->left) s = s->left;
            n->iv = s->iv;
            n->right = eraseMinRec(n->right);
        }
        n->maxHigh = maxOf3(n->iv, maxHighOf(n->left), maxHighOf(n->right));
        return n;
    }

    void queryRec(Node* n, int p, std::vector<Interval>& out) const {
        if (!n || maxHighOf(n) < p) return;             // no interval in subtree reaches p
        queryRec(n->left, p, out);
        if (n->iv.first <= p && p <= n->iv.second) out.push_back(n->iv);
        if (n->iv.first <= p) queryRec(n->right, p, out); // all rights start even higher
    }

    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.query(0).empty());
    assert(!t.contains({5, 9}));

    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({6, 6});
    t.insert({10, 12});
    t.insert({15, 20});
    t.insert({3, 8}); // duplicate, no-op

    // Overlaps
    {
        auto r = t.query(4);
        assert((r == std::vector<Interval>{{1,5},{3,8}}));
    }
    // Touching endpoints count
    assert(t.query(1).size() == 1 && t.query(1)[0] == std::pair<int,int>(1,5));
    assert(t.query(5).size() == 2); // 5 is high of [1,5] and inside [3,8]
    assert(t.query(6).size() == 2); // point interval and [3,8]
    assert(t.query(8).size() == 2); // [3,8] and nothing else? [10,12] no -> size 2: [3,8],[6,6]
    assert(t.query(20).size() == 1 && t.query(20)[0] == std::pair<int,int>(15,20));
    // No overlap
    assert(t.query(0).empty());
    assert(t.query(9).empty());
    assert(t.query(21).empty());

    // Erase
    assert(t.contains({3, 8}));
    t.erase({3, 8});
    assert(!t.contains({3, 8}));
    assert(t.query(4).size() == 1 && t.query(4)[0] == std::pair<int,int>(1,5));
    assert(t.query(7).size() == 1 && t.query(7)[0] == std::pair<int,int>(6,6));
    t.erase({6, 6});
    t.erase({1, 5});
    t.erase({10, 12}); // erase a node with two children (successor case)
    auto r = t.query(16);
    assert(r.size() == 1 && r[0] == std::pair<int,int>(15,20));
    assert(t.query(4).empty());

    // Erase everything; tree becomes empty again
    t.erase({15, 20});
    assert(t.query(17).empty());
    assert(!t.contains({15, 20}));

    return 0;
}
