#include <algorithm>
#include <cassert>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    int max_hi;
    Interval iv;
    std::vector<Node> children;
};

class IntervalTree {
    Node root_;
    bool empty_ = true;

    void insert_helper(Node& node, const Interval& iv) {
        node.max_hi = std::max(node.max_hi, iv.hi);
        if (iv.lo <= node.iv.lo && node.iv.hi <= iv.hi) return; // dominated
        Node child{iv.hi, iv, {}};
        if (iv.hi < node.iv.lo || iv.lo > node.iv.hi) {
            node.children.push_back(std::move(child));
        } else {
            // partial overlap: recurse into whichever side fits
            if (iv.lo < node.iv.lo) {
                insert_helper(node, {node.iv.lo, iv.hi - 1});
                // Actually let's use a simpler approach
            }
        }
    }
};

// Simpler approach: augmented BST stored in a flat structure
// Let me use a clean recursive interval tree (centered or not)

#include <iostream>
#include <memory>
#include <optional>

namespace itree {

struct Interval {
    int lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv;
    int max_hi;
    std::unique_ptr<Node> left, right;
    int sz = 1;
};

class IntervalTree {
    std::unique_ptr<Node> root_;
    int sz_ = 0;

    int subtree_size(Node* n) { return n ? n->sz : 0; }
    int subtree_max(Node* n) { return n ? n->max_hi : INT32_MIN; }
    int leaf_max(Node* n) { return n->iv.hi; }

    void update(Node* n) {
        if (!n) return;
        n->max_hi = leaf_max(n);
        n->sz = 1;
        if (n->left) {
            n->max_hi = std::max(n->max_hi, subtree_max(n->left.get()));
            n->sz += subtree_size(n->left.get());
        }
        if (n->right) {
            n->max_hi = std::max(n->max_hi, subtree_max(n->right.get()));
            n->sz += subtree_size(n->right.get());
        }
    }

    // Find the interval with minimum lo in subtree (leftmost)
    Node* leftmost(Node* n) {
        if (!n) return nullptr;
        if (!n->left) return n;
        return leftmost(n->left.get());
    }

    Node* insert(Node* n, Interval iv) {
        if (!n) {
            ++sz_;
            return std::make_unique<Node>(Node{iv, iv.hi, nullptr, nullptr, 1});
        }
        if (iv.lo <= n->iv.lo) {
            n->left = insert(n->left.get(), iv);
        } else {
            n->right = insert(n->right.get(), iv);
        }
        update(n);
        return n;
    }

    // Collect all intervals overlapping point p
    void query_pt(Node* n, int p, std::vector<Interval>& out) const {
        if (!n) return;
        if (n->iv.lo <= p && p <= n->iv.hi)
            out.push_back(n->iv);
        // Visit children whose intervals could overlap p
        if (n->left && n->left->iv.lo <= p && subtree_max(n->left.get()) >= p)
            query_pt(n->left.get(), p, out);
        if (n->right && n->right->iv.lo <= p)
            query_pt(n->right.get(), p, out);
    }

    Node* erase_min(Node* n) {
        if (!n) return nullptr;
        if (!n->left) {
            --sz_;
            return n->right.release();
        }
        n->left = erase_min(n->left.get());
        update(n);
        return n;
    }

    bool remove(Node* n, Interval iv) {
        if (!n) return false;
        if (iv.lo < n->iv.lo) {
            if (remove(n->left.get(), iv)) { update(n); return true; }
            return false;
        }
        if (iv.lo > n->iv.lo) {
            if (remove(n->right.get(), iv)) { update(n); return true; }
            return false;
        }
        // Found matching lo
        if (iv.hi == n->iv.hi) {
            // Erase this node
            Node* l = n->left.release();
            Node* r = n->right.release();
            --sz_;
            if (!l) { root_ = std::move(n->right); return true; }
            if (!r) { root_ = std::move(n->left); return true; }
            // Replace with in-order successor (leftmost in right subtree)
            Node* succ = leftmost(r);
            n->iv = succ->iv;
            int del_lo = succ->iv.lo;
            // Remove the successor from right subtree
            std::unique_ptr<Node> tmp;
            auto rm = [&](Node* m) -> Node* {
                if (!m) return nullptr;
                if (m->iv.lo == del_lo && m == succ) {
                    Node* res = m->right.release();
                    --sz_;
                    return res;
                }
                if (del_lo < m->iv.lo) {
                    m->left = std::unique_ptr<Node>(rm(m->left.release()));
                } else {
                    m->right = std::unique_ptr<Node>(rm(m->right.release()));
                }
                return m;
            };
            // This is getting complicated; let's just do it simply
            // Actually let me use a different erase approach
            // Remove successor value from right subtree
            n->right = std::unique_ptr<Node>(remove_succ(n->right.release(), del_lo));
            update(n);
            return true;
        }
        return false;
    }

    Node* remove_succ(Node* n, int lo) {
        if (!n) return nullptr;
        if (n->iv.lo == lo) {
            Node* res = n->right.release();
            --sz_;
            // Splice: we need to keep left
            if (n->left) {
                // Attach left subtree to leftmost of right
                Node* l = n->left.release();
                if (!res) return l;
                Node* r = res;
                while (r->left) r = r->left.get();
                r->left = std::unique_ptr<Node>(l);
                return res;
            }
            return res;
        }
        if (lo < n->iv.lo) {
            n->left = std::unique_ptr<Node>(remove_succ(n->left.release(), lo));
        } else {
            n->right = std::unique_ptr<Node>(remove_succ(n->right.release(), lo));
        }
        return n;
    }

public:
    IntervalTree() = default;

    void insert(Interval iv) {
        root_ = insert(root_.get(), iv);
    }

    void erase(Interval iv) {
        if (find_node(root_.get(), iv)) {
            remove(root_.get(), iv);
        }
    }

    bool find_node(Node* n, Interval iv) {
        while (n) {
            if (iv.lo < n->iv.lo) n = n->left.get();
            else if (iv.lo > n->iv.lo) n = n->right.get();
            else return iv.hi == n->iv.hi ? true : false;
        }
        return false;
    }

    std::vector<Interval> query(int p) const {
        std::vector<Interval> result;
        query_pt(root_.get(), p, result);
        return result;
    }

    bool empty() const { return sz_ == 0; }
    int size() const { return sz_; }
};

} // namespace itree

// ---- Tests ----

int main() {
    using namespace itree;

    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(t.size() == 0);

    // Basic insert and query
    t.insert({1, 5});
    t.insert({2, 8});
    t.insert({6, 10});
    t.insert({12, 15});
    assert(!t.empty());
    assert(t.size() == 4);

    // Point 0: no overlap
    assert(t.query(0).empty());

    // Point 3: overlaps [1,5] and [2,8]
    {
        auto r = t.query(3);
        assert(r.size() == 2);
    }

    // Point 6: overlaps [2,8] and [6,10]
    {
        auto r = t.query(6);
        assert(r.size() == 2);
    }

    // Point 8: overlaps [2,8] and [6,10] (touching endpoint inclusive)
    {
        auto r = t.query(8);
        assert(r.size() == 2);
    }

    // Point 10: overlaps [6,10] only
    {
        auto r = t.query(10);
        assert(r.size() == 1);
        assert(r[0] == Interval{6, 10});
    }

    // Point 12: overlaps [12,15]
    {
        auto r = t.query(12);
        assert(r.size() == 1);
        assert(r[0] == Interval{12, 15});
    }

    // Touching endpoints: insert adjacent intervals
    IntervalTree t2;
    t2.insert({1, 3});
    t2.insert({3, 6});
    // Point 3 touches both (inclusive)
    {
        auto r = t2.query(3);
        assert(r.size() == 2);
    }

    // Erase tests
    t.erase({1, 5});
    assert(t.size() == 3);
    assert(t.query(1).size() == 0); // [1,5] removed

    t.erase({6, 10});
    assert(t.size() == 2);

    // After erase, remaining are {2,8} and {12,15}
    {
        auto r = t.query(5);
        assert(r.size() == 1);
        assert(r[0] == Interval{2, 8});
    }

    // Erase non-existent
    t.erase({100, 200});
    assert(t.size() == 2);

    // Erase all, check empty
    t.erase({2, 8});
    t.erase({12, 15});
    assert(t.empty());
    assert(t.query(5).empty());

    // More touching endpoint tests
    IntervalTree t3;
    t3.insert({5, 5}); // point interval
    t3.insert({5, 5}); // duplicate
    assert(t3.size() == 2);
    {
        auto r = t3.query(5);
        assert(r.size() == 2);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
