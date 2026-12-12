#include <cassert>
#include <algorithm>
#include <vector>
#include <iostream>

// Interval tree: BST keyed by low endpoint, augmented with max high endpoint.
class IntervalTree {
public:
    struct Interval {
        int low, high;
    };

    IntervalTree() : root_(nullptr), size_(0) {}

    void insert(int low, int high) {
        assert(low <= high);
        root_ = insert(root_, {low, high});
        ++size_;
    }

    bool erase(int low, int high) {
        bool removed = false;
        root_ = erase(root_, low, high, removed);
        if (removed) --size_;
        return removed;
    }

    std::vector<Interval> query(int point) const {
        std::vector<Interval> out;
        query(root_, point, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

private:
    struct Node {
        Interval iv;
        int maxHigh;
        Node* left;
        Node* right;
        Node(const Interval& i) : iv(i), maxHigh(i.high), left(nullptr), right(nullptr) {}
    };

    Node* root_;
    int size_;

    static int maxHigh(Node* n) { return n ? n->maxHigh : INT_MIN; }

    static void pull(Node* n) {
        n->maxHigh = std::max({n->iv.high, maxHigh(n->left), maxHigh(n->right)});
    }

    static Node* insert(Node* n, const Interval& iv) {
        if (!n) return new Node(iv);
        if (iv.low < n->iv.low) n->left = insert(n->left, iv);
        else n->right = insert(n->right, iv);
        pull(n);
        return n;
    }

    static Node* minNode(Node* n) { while (n->left) n = n->left; return n; }

    static Node* erase(Node* n, int low, int high, bool& removed) {
        if (!n) return nullptr;
        if (low < n->iv.low) {
            n->left = erase(n->left, low, high, removed);
        } else if (low > n->iv.low) {
            n->right = erase(n->right, low, high, removed);
        } else {
            if (n->iv.high == high) {
                removed = true;
                Node* l = n->left; Node* r = n->right;
                delete n;
                if (!l) { return r; }
                if (!r) { return l; }
                Node* s = minNode(r);
                Node* copy = new Node(s->iv);
                copy->right = eraseMin(r, copy);
                copy->left = l;
                pull(copy);
                return copy;
            }
            // Same low, different high: recurse right to find matching high.
            n->right = erase(n->right, low, high, removed);
        }
        pull(n);
        return n;
    }

    static Node* eraseMin(Node* n, Node* sentinel) {
        if (!n->left) {
            Node* r = n->right;
            delete n;
            return r;
        }
        n->left = eraseMin(n->left, sentinel);
        pull(n);
        return n;
    }

    static void query(Node* n, int point, std::vector<Interval>& out) const {
        if (!n) return;
        if (n->maxHigh < point) return;              // whole subtree too far left
        query(n->left, point, out);
        if (n->iv.low <= point && point <= n->iv.high)
            out.push_back(n->iv);
        if (n->iv.low <= point)
            query(n->right, point, out);
    }

    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }

public:
    ~IntervalTree() { clear(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
};

int main() {
    // Empty tree.
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(!t.erase(1, 5));
    }

    IntervalTree t;
    t.insert(1, 5);
    t.insert(2, 3);
    t.insert(8, 10);
    t.insert(15, 18);
    t.insert(17, 20);
    assert(t.size() == 5);

    // Interior point overlaps all covering intervals.
    {
        auto r = t.query(2);
        assert(r.size() == 2);
        assert((r[0] = t.Interval{1,5} && r[1] = t.Interval{2,3}) ||
               (r[0] = t.Interval{2,3} && r[1] = t.Interval{1,5}));
    }

    // Touching endpoints count as overlapping (closed intervals).
    {
        auto r = t.query(5);   // [1,5] ends exactly here.
        assert(r.size() == 1 && r[0].low == 1 && r[0].high == 5);
        auto r2 = t.query(8);  // [8,10] starts exactly here.
        assert(r2.size() == 1 && r2[0].low == 8);
    }

    // Point in no interval.
    assert(t.query(7).empty());
    assert(t.query(-1).empty());
    assert(t.query(100).empty());

    // Multiple overlapping at 17.
    {
        auto r = t.query(17);
        assert(r.size() == 2);
    }

    // Erase: remove [1,5], then queries change accordingly.
    assert(t.erase(1, 5));
    assert(t.size() == 4);
    assert(t.query(2).size() == 1);
    assert(t.query(5).empty());

    // Erase non-existent interval fails, tree unchanged.
    assert(!t.erase(1, 5));
    assert(t.size() == 4);

    // Erase remaining intervals one by one; tree becomes empty.
    assert(t.erase(2, 3));
    assert(t.erase(8, 10));
    assert(t.erase(15, 18));
    assert(t.erase(17, 20));
    assert(t.size() == 0 && t.empty());
    assert(t.query(17).empty());

    // Duplicate intervals (same low and high) both stored.
    {
        IntervalTree d;
        d.insert(4, 4);
        d.insert(4, 4);
        assert(d.size() == 2);
        assert(d.query(4).size() == 2);
        assert(d.erase(4, 4));
        assert(d.size() == 1);
        assert(d.query(4).size() == 1);
        d.erase(4, 4);
        assert(d.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
