#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    int maxEnd;
    int center;
    std::vector<Interval> left, right;  // left: hi <= center, right: lo > center
    std::vector<std::unique_ptr<Node>> children;

    explicit Node(int c) : maxEnd(c), center(c) {}

    void insert(const Interval& iv) {
        maxEnd = std::max(maxEnd, iv.hi);
        if (iv.hi <= center) {
            if (left.empty() && children.empty()) {
                left.push_back(iv);
            } else {
                auto child = std::make_unique<Node>(center);
                child->insert(iv);
                left.pop_back();
                children.push_back(std::move(child));
            }
        } else {
            right.push_back(iv);
        }
    }

    void erase(const Interval& iv) {
        if (iv.hi <= center) {
            auto it = std::find(left.begin(), left.end(), iv);
            if (it != left.end()) {
                left.erase(it);
            } else {
                for (auto& ch : children) {
                    if (iv.hi <= ch->center) { ch->erase(iv); break; }
                }
            }
        } else {
            auto it = std::find(right.begin(), right.end(), iv);
            if (it != right.end()) right.erase(it);
        }
        rebuild();
    }

    void rebuild() {
        maxEnd = center;
        for (auto& iv : left) maxEnd = std::max(maxEnd, iv.hi);
        for (auto& iv : right) maxEnd = std::max(maxEnd, iv.hi);
        for (auto& ch : children) maxEnd = std::max(maxEnd, ch->maxEnd);
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        const Node* cur = this;
        while (cur) {
            if (pt < cur->center) {
                for (auto& iv : cur->left)
                    if (iv.lo <= pt) res.push_back(iv);
                const Node* nxt = nullptr;
                for (auto& ch : cur->children)
                    if (pt < ch->center) { nxt = ch.get(); break; }
                cur = nxt;
            } else {
                for (auto& iv : cur->right)
                    if (iv.lo <= pt && pt <= iv.hi) res.push_back(iv);
                cur = nullptr;
            }
        }
        std::sort(res.begin(), res.end());
        return res;
    }

    bool empty() const {
        if (!left.empty() || !right.empty()) return false;
        for (auto& ch : children) if (!ch->empty()) return false;
        return true;
    }
};

class IntervalTree {
    std::unique_ptr<Node> root_;
public:
    void insert(const Interval& iv) {
        if (!root_) root_ = std::make_unique<Node>(iv.lo);
        else root_->insert(iv);
    }
    void erase(const Interval& iv) {
        if (root_) root_->erase(iv);
    }
    std::vector<Interval> query(int pt) const {
        return root_ ? root_->query(pt) : std::vector<Interval>{};
    }
    bool empty() const { return !root_ || root_->empty(); }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({3, 7});
        t.insert({12, 20});
        t.insert({5, 15});
        assert(!t.empty());

        auto q = t.query(5);
        assert(q.size() == 3); // [1,10], [3,7], [5,15]

        auto q2 = t.query(11);
        assert(q2.size() == 1); // [5,15]

        auto q3 = t.query(0);
        assert(q3.empty());

        auto q4 = t.query(25);
        assert(q4.empty());
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});
        t.insert({10, 15});

        auto q = t.query(5);
        assert(q.size() == 2); // [1,5] and [5,10]

        auto q2 = t.query(1);
        assert(q2.size() == 1); // [1,5]

        auto q3 = t.query(10);
        assert(q3.size() == 2); // [5,10] and [10,15]

        auto q4 = t.query(0);
        assert(q4.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert({2, 8});
        t.insert({4, 12});
        t.insert({6, 14});

        auto q = t.query(6);
        assert(q.size() == 3);

        t.erase({6, 14});
        auto q2 = t.query(6);
        assert(q2.size() == 2); // [2,8] and [4,12]

        t.erase({4, 12});
        auto q3 = t.query(6);
        assert(q3.size() == 1); // [2,8] only

        t.erase({2, 8});
        assert(t.empty());
    }

    // Single element
    {
        IntervalTree t;
        t.insert({100, 200});
        auto q = t.query(100);
        assert(q.size() == 1);
        auto q2 = t.query(200);
        assert(q2.size() == 1);
        auto q3 = t.query(201);
        assert(q3.empty());
        auto q4 = t.query(99);
        assert(q4.empty());
    }

    std::cout << "All tests passed.\n";
    return 0;
}
