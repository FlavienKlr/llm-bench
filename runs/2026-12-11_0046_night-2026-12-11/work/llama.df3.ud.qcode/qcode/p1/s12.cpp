#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const {
        return lo != o.lo ? lo < o.lo : hi < o.hi;
    }
};

struct Node {
    Interval iv;
    int maxEnd;
    int sz = 1;
    std::unique_ptr<Node> left, right;

    Node(Interval iv) : iv(iv), maxEnd(iv.hi) {}
};

static void pull(Node* n) {
    n->sz = 1;
    n->maxEnd = n->iv.hi;
    if (n->left) {
        n->sz += n->left->sz;
        n->maxEnd = std::max(n->maxEnd, n->left->maxEnd);
    }
    if (n->right) {
        n->sz += n->right->sz;
        n->maxEnd = std::max(n->maxEnd, n->right->maxEnd);
    }
}

class IntervalTree {
    std::unique_ptr<Node> root_;

    static std::unique_ptr<Node> insert(std::unique_ptr<Node> node,
                                         Interval iv, std::vector<Node*>& path) {
        if (!node) {
            path.push_back(nullptr);
            return std::make_unique<Node>(iv);
        }
        path.push_back(node.get());
        if (iv < node->iv) {
            node->left = insert(std::move(node->left), iv, path);
        } else {
            node->right = insert(std::move(node->right), iv, path);
        }
        pull(node.get());
        return node;
    }

    static Node* findMin(Node* n) {
        while (n->left) n = n->left.get();
        return n;
    }

    static std::unique_ptr<Node> erase(std::unique_ptr<Node> node,
                                        const Interval& iv, bool& found) {
        if (!node) return nullptr;
        if (iv == node->iv && !node->left && !node->right) {
            found = true;
            return nullptr;
        }
        if (iv < node->iv) {
            node->left = erase(std::move(node->left), iv, found);
        } else if (node->right && iv == node->right->iv == false && node->iv == iv) {
            node->right = erase(std::move(node->right), iv, found);
        } else {
            node->right = erase(std::move(node->right), iv, found);
        }
        if (found) pull(node.get());
        return node;
    }

    static void collect(Node* n, int pt, std::vector<Interval>& out) {
        if (!n || n->maxEnd < pt) return;
        if (n->left) collect(n->left.get(), pt, out);
        if (n->iv.lo <= pt && pt <= n->iv.hi) out.push_back(n->iv);
        if (n->right && n->iv.lo <= pt) collect(n->right.get(), pt, out);
    }

public:
    void insert(Interval iv) {
        std::vector<Node*> path;
        bool found = false;
        // check duplicate
        Node* cur = root_.get();
        while (cur) {
            if (iv == cur->iv) { found = true; break; }
            cur = (iv < cur->iv) ? cur->left.get() : cur->right.get();
        }
        if (found) return;
        root_ = insert(std::move(root_), iv, path);
    }

    void erase(const Interval& iv) {
        bool found = false;
        root_ = eraseImpl(std::move(root_), iv, found);
    }

    static std::unique_ptr<Node> eraseImpl(std::unique_ptr<Node> node,
                                            const Interval& iv, bool& found) {
        if (!node) return nullptr;
        if (iv < node->iv) {
            node->left = eraseImpl(std::move(node->left), iv, found);
        } else if (node->iv < iv) {
            node->right = eraseImpl(std::move(node->right), iv, found);
        } else {
            // found matching value
            if (!node->left && !node->right) { found = true; return nullptr; }
            if (!node->left) {
                auto r = std::move(node->right);
                found = true;
                return r;
            }
            if (!node->right) {
                auto l = std::move(node->left);
                found = true;
                return l;
            }
            Node* succ = findMin(node->right.get());
            node->iv = succ->iv;
            bool sf = false;
            node->right = eraseImpl(std::move(node->right), succ->iv, sf);
            // sf should be true
        }
        pull(node.get());
        return node;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        collect(root_.get(), pt, out);
        return out;
    }

    int size() const { return root_ ? root_->sz : 0; }
    bool empty() const { return !root_; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        assert(t.query(0).empty());
        assert(t.query(-5).empty());
    }

    // Insert and query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 7});
        t.insert({6, 9});
        t.insert({8, 12});
        t.insert({10, 15});
        assert(t.size() == 5);
        assert(!t.empty());

        auto r = t.query(0);
        assert(r.empty());

        r = t.query(1);
        assert(r.size() == 1 && r[0] == Interval{1, 5});

        r = t.query(4);
        assert(r.size() == 2); // [1,5] and [3,7]

        r = t.query(6);
        assert(r.size() == 2); // [3,7] and [6,9]

        r = t.query(8);
        assert(r.size() == 2); // [6,9] and [8,12]

        r = t.query(10);
        assert(r.size() == 2); // [8,12] and [10,15]

        r = t.query(20);
        assert(r.empty());
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});
        auto r = t.query(5);
        assert(r.size() == 2); // both touch at 5
        r = t.query(4);
        assert(r.size() == 1); // only [1,5]
        r = t.query(6);
        assert(r.size() == 1); // only [5,10]
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 7});
        t.insert({6, 9});
        assert(t.size() == 3);
        t.erase({3, 7});
        assert(t.size() == 2);
        auto r = t.query(4);
        assert(r.size() == 1); // only [1,5]
        r = t.query(7);
        assert(r.size() == 1); // only [6,9]
        t.erase({1, 5});
        assert(t.size() == 1);
        t.erase({6, 9});
        assert(t.size() == 0);
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Erase from empty tree (no-op)
    {
        IntervalTree t;
        t.erase({1, 5}); // should not crash
        assert(t.empty());
    }

    // Duplicate insert
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({1, 5});
        assert(t.size() == 1);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
