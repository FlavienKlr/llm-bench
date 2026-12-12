#include <cassert>
#include <algorithm>
#include <vector>
#include <iostream>
#include <memory>

struct Interval {
    int lo, hi;
};

struct Node {
    Interval iv;
    int maxHi;
    std::shared_ptr<Node> left, right;
    Node(const Interval& i) : iv(i), maxHi(i.hi) {}
};

struct IntervalTree {
    std::shared_ptr<Node> root;

    static int maxHi(std::shared_ptr<Node> n) { return n ? n->maxHi : INT32_MIN; }

    void updateMax(std::shared_ptr<Node>& n) {
        if (!n) return;
        n->maxHi = n->iv.hi;
        if (n->left)  n->maxHi = std::max(n->maxHi, n->left->maxHi);
        if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    }

    void insert(std::shared_ptr<Node>& n, const Interval& iv) {
        if (!n) { n = std::make_shared<Node>(iv); return; }
        if (iv.lo <= n->iv.lo) {
            insert(n->left, iv);
        } else {
            insert(n->right, iv);
        }
        updateMax(n);
    }

    void insert(const Interval& iv) { insert(root, iv); }

    bool overlaps(const Interval& a, const Interval& b) {
        return a.lo <= b.hi && b.lo <= a.hi;
    }

    void query(std::shared_ptr<Node> n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (n->maxHi < pt) return;
        if (n->left) query(n->left, pt, out);
        if (overlaps(n->iv, {pt, pt})) out.push_back(n->iv);
        if (n->iv.lo > pt && n->right) query(n->right, pt, out);
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> result;
        query(root, pt, result);
        std::sort(result.begin(), result.end(), [](const Interval& a, const Interval& b) {
            return std::tie(a.lo, a.hi) < std::tie(b.lo, b.hi);
        });
        return result;
    }

    std::shared_ptr<Node> erase(std::shared_ptr<Node> n, const Interval& iv) {
        if (!n) return nullptr;
        if (n->iv.lo == iv.lo && n->iv.hi == iv.hi) {
            if (!n->left)  return n->right;
            if (!n->right) return n->left;
            // find in-order successor (min of right subtree)
            auto cur = n->right;
            while (cur->left) cur = cur->left;
            n->iv = cur->iv;
            n->right = erase(n->right, cur->iv);
        } else if (iv.lo < n->iv.lo) {
            n->left = erase(n->left, iv);
        } else {
            n->right = erase(n->right, iv);
        }
        updateMax(n);
        return n;
    }

    bool erase(const Interval& iv) {
        auto find = [&](auto&& self, std::shared_ptr<Node> n) -> std::pair<bool, std::shared_ptr<Node>> {
            if (!n) return {false, nullptr};
            if (n->iv.lo == iv.lo && n->iv.hi == iv.hi) {
                return {true, erase(n, iv)};
            }
            if (iv.lo < n->iv.lo) {
                auto [found, nr] = self(self, n->left);
                if (found) { n->left = nr; updateMax(n); return {true, n}; }
                return {false, n};
            } else {
                auto [found, nr] = self(self, n->right);
                if (found) { n->right = nr; updateMax(n); return {true, n}; }
                return {false, n};
            }
        };
        auto [found, newRoot] = find(find, root);
        root = newRoot;
        return found;
    }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.query(0).empty());
    assert(!t.erase({5, 10}));

    // Basic insert and query
    t.insert({1, 6});
    t.insert({8, 10});
    t.insert({15, 18});
    t.insert({17, 20});

    // Point 5 overlaps [1,6] and [8,10]? no. Only [1,6].
    {
        auto res = t.query(5);
        assert(res.size() == 1);
        assert(res[0].lo == 1 && res[0].hi == 6);
    }

    // Point 9 overlaps [8,10]
    {
        auto res = t.query(9);
        assert(res.size() == 1);
        assert(res[0].lo == 8 && res[0].hi == 10);
    }

    // Point 17 overlaps [15,18] and [17,20]
    {
        auto res = t.query(17);
        assert(res.size() == 2);
        assert((res[0].lo == 15 && res[0].hi == 18));
        assert((res[1].lo == 17 && res[1].hi == 20));
    }

    // Touching endpoint: point 6 touches [1,6] and [8,10] no
    {
        auto res = t.query(6);
        assert(res.size() == 1);
        assert(res[0].lo == 1 && res[0].hi == 6);
    }

    // Touching endpoint: point 10 touches [8,10]
    {
        auto res = t.query(10);
        assert(res.size() == 1);
        assert(res[0].lo == 8 && res[0].hi == 10);
    }

    // Erase [1,6]
    assert(t.erase({1, 6}));
    {
        auto res = t.query(5);
        assert(res.empty());
    }

    // Erase non-existent
    assert(!t.erase({99, 100}));

    // Erase all, tree becomes empty
    assert(t.erase({8, 10}));
    assert(t.erase({15, 18}));
    assert(t.erase({17, 20}));
    assert(t.query(17).empty());
    assert(!t.erase({17, 20}));

    std::cout << "All tests passed.\n";
    return 0;
}
