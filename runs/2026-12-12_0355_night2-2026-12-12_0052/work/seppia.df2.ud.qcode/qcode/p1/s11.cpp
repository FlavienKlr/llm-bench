#include <algorithm>
#include <cassert>
#include <memory>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
};

inline bool overlapsPoint(int lo, int hi, int pt) {
    return lo <= pt && pt <= hi;
}

struct Node {
    Interval iv;
    int max_hi;
    int left_count;
    int right_count;
    std::unique_ptr<Node> left, right;

    Node(const Interval& iv) : iv(iv), max_hi(iv.hi), left_count(0), right_count(0) {}
};

class IntervalTree {
    std::unique_ptr<Node> root_;

    static int get_max_hi(const Node* n) { return n ? n->max_hi : std::numeric_limits<int>::min(); }
    static int get_count(const std::unique_ptr<Node>& n) { return n ? (n->left_count + n->right_count + 1) : 0; }
    static int get_left_count(const std::unique_ptr<Node>& n) { return n ? n->left_count : 0; }

    void push_up(Node* n) {
        n->max_hi = std::max({n->iv.hi, get_max_hi(n->left.get()), get_max_hi(n->right.get())});
        n->left_count = get_count(n->left);
        n->right_count = get_count(n->right);
    }

    std::unique_ptr<Node> insert_impl(std::unique_ptr<Node> node, const Interval& iv) {
        if (!node) return std::make_unique<Node>(iv);
        if (iv.lo <= node->iv.lo) {
            node->left = insert_impl(std::move(node->left), iv);
        } else {
            node->right = insert_impl(std::move(node->right), iv);
        }
        push_up(node.get());
        return node;
    }

    std::unique_ptr<Node> min_node(std::unique_ptr<Node> node) {
        if (!node->left) return std::move(node);
        auto ret = min_node(std::move(node->left));
        push_up(node.get());
        return ret;
    }

    std::unique_ptr<Node> erase_impl(std::unique_ptr<Node> node, const Interval& iv) {
        if (!node) return nullptr;
        if (iv.lo == node->iv.lo && iv.hi == node->iv.hi) {
            if (!node->left) return std::move(node->right);
            if (!node->right) return std::move(node->left);
            // two children
            auto min_right = min_node(std::move(node->right));
            min_right->left = std::move(node->left);
            push_up(min_right.get());
            auto result = std::move(min_right);
            push_up(result.get());
            return result;
        }
        if (iv.lo <= node->iv.lo) {
            node->left = erase_impl(std::move(node->left), iv);
        } else {
            node->right = erase_impl(std::move(node->right), iv);
        }
        if (node) push_up(node.get());
        return node;
    }

    void query_impl(const Node* node, int pt, std::vector<Interval>& result) const {
        if (!node) return;
        if (node->max_hi < pt) return;
        query_impl(node->left.get(), pt, result);
        if (overlapsPoint(node->iv.lo, node->iv.hi, pt)) {
            result.push_back(node->iv);
        }
        // prune left subtree already done; only go right if needed
        if (get_left_count(node->left.get()) > 0 || true) {
            // we always need to check right if we haven't pruned
        }
        // More careful: check if right subtree could have overlap
        int right_max = std::max(get_max_hi(node->right.get()),
                                  node->right ? node->right->max_hi : std::numeric_limits<int>::min());
        if (node->right && right_max >= pt) {
            query_impl(node->right.get(), pt, result);
        } else if (!node->right) {
            // nothing
        } else {
            // check: even without the node's own max, subtrees
            query_impl(node->right.get(), pt, result);
        }
    }

public:
    void insert(const Interval& iv) {
        root_ = insert_impl(std::move(root_), iv);
    }

    void erase(const Interval& iv) {
        root_ = erase_impl(std::move(root_), iv);
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> result;
        if (root_ && root_->max_hi >= pt) {
            query_impl(root_.get(), pt, result);
        }
        std::sort(result.begin(), result.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        return result;
    }

    bool empty() const { return root_ == nullptr; }
};

int main() {
    // Test empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.query(5);
        assert(res.empty());
    }

    // Test basic insert and query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 8});
        t.insert({6, 10});
        t.insert({12, 15});
        assert(!t.empty());

        auto res = t.query(3);
        // intervals overlapping point 3: [1,5] and [2,8]
        assert(res.size() == 2);
        assert(res[0] == Interval{1, 5});
        assert(res[1] == Interval{2, 8});

        auto res2 = t.query(7);
        // intervals overlapping 7: [2,8] and [6,10]
        assert(res2.size() == 2);
        assert(res2[0] == Interval{2, 8});
        assert(res2[1] == Interval{6, 10});

        auto res3 = t.query(11);
        assert(res3.empty());

        auto res4 = t.query(13);
        assert(res4.size() == 1);
        assert(res4[0] == Interval{12, 15});
    }

    // Test touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 7});

        auto res = t.query(3);
        // [1,3] and [3,5] both include endpoint 3
        assert(res.size() == 2);

        auto res5 = t.query(5);
        // [3,5] and [5,7] both include endpoint 5
        assert(res5.size() == 2);

        auto res0 = t.query(0);
        assert(res0.empty());
    }

    // Test erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 8});
        t.insert({6, 10});
        t.insert({12, 15});

        // Erase [2,8]
        t.erase({2, 8});

        auto res = t.query(3);
        // Only [1,5] overlaps 3 now
        assert(res.size() == 1);
        assert(res[0] == Interval{1, 5});

        auto res6 = t.query(7);
        // Only [6,10] overlaps 7 now (we removed [2,8])
        assert(res6.size() == 1);
        assert(res6[0] == Interval{6, 10});

        // Erase [1,5]
        t.erase({1, 5});
        auto res1 = t.query(4);
        assert(res1.empty());

        // Erase all, check empty
        t.erase({6, 10});
        t.erase({12, 15});
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Test duplicate intervals
    {
        IntervalTree t;
        t.insert({3, 7});
        t.insert({3, 7});

        auto res = t.query(5);
        assert(res.size() == 2);

        t.erase({3, 7});
        auto res2 = t.query(5);
        assert(res2.size() == 1);
    }

    // Test point at boundaries
    {
        IntervalTree t;
        t.insert({10, 20});

        auto res_start = t.query(10);
        assert(res_start.size() == 1);

        auto res_end = t.query(20);
        assert(res_end.size() == 1);

        auto res_outside = t.query(21);
        assert(res_outside.empty());
    }

    return 0;
}
