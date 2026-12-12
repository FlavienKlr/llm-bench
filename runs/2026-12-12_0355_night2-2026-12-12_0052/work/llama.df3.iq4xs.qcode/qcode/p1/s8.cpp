#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    int center;
    int loKey, hiKey;
    std::vector<int> left, right;
    std::unique_ptr<Node> leftChild, rightChild;

    Node(int c) : center(c), loKey(c), hiKey(c) {}
};

class IntervalTree {
    std::unique_ptr<Node> root_;

    static int collectCenter(const std::vector<int>& pts) {
        int k = pts.size() / 2;
        std::nth_element(pts.begin(), pts.begin() + k, pts.end());
        return pts[k];
    }

    std::unique_ptr<Node> build(std::vector<Interval>& ivs, std::vector<int>& pts) {
        if (ivs.empty()) return nullptr;
        int c = collectCenter(pts);
        auto node = std::make_unique<Node>(c);
        std::vector<Interval> leftIvs, rightIvs;
        for (auto& iv : ivs) {
            if (iv.hi < c) leftIvs.push_back(iv);
            else if (iv.lo > c) rightIvs.push_back(iv);
            else {
                node->loKey = std::min(node->loKey, iv.lo);
                node->hiKey = std::max(node->hiKey, iv.hi);
                node->left.push_back(iv.lo);
                node->right.push_back(iv.hi);
            }
        }
        // Build child point sets
        std::vector<int> lpts, rpts;
        for (auto& iv : leftIvs) { lpts.push_back(iv.lo); lpts.push_back(iv.hi); }
        for (auto& iv : rightIvs) { rpts.push_back(iv.lo); rpts.push_back(iv.hi); }
        node->leftChild = build(leftIvs, lpts);
        node->rightChild = build(rightIvs, rpts);
        return node;
    }

    std::unique_ptr<Node> rebuild(std::unique_ptr<Node> node) {
        if (!node) return nullptr;
        std::vector<Interval> ivs;
        std::vector<int> pts;
        flatten(node, ivs, pts);
        std::sort(ivs.begin(), ivs.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        std::sort(pts.begin(), pts.end());
        return build(ivs, pts);
    }

    void flatten(const Node* node, std::vector<Interval>& ivs, std::vector<int>& pts) {
        if (!node) return;
        for (size_t i = 0; i < node->left.size(); ++i) {
            ivs.push_back({node->left[i], node->right[i]});
        }
        pts.push_back(node->center);
        flatten(node->leftChild.get(), ivs, pts);
        flatten(node->rightChild.get(), ivs, pts);
    }

    void query(const Node* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (pt >= node->loKey && pt <= node->hiKey) {
            for (size_t i = 0; i < node->left.size(); ++i) {
                if (node->left[i] <= pt && pt <= node->right[i])
                    out.push_back({node->left[i], node->right[i]});
            }
        }
        if (pt < node->center) query(node->leftChild.get(), pt, out);
        else query(node->rightChild.get(), pt, out);
    }

    void insertInto(Node* node, const Interval& iv) {
        if (iv.hi < node->center) {
            node->loKey = std::min(node->loKey, iv.lo);
            if (!node->leftChild) {
                node->leftChild = std::make_unique<Node>(iv.lo);
                node->leftChild->loKey = iv.lo;
                node->leftChild->hiKey = iv.hi;
            }
            insertInto(node->leftChild.get(), iv);
        } else if (iv.lo > node->center) {
            node->hiKey = std::max(node->hiKey, iv.hi);
            if (!node->rightChild) {
                node->rightChild = std::make_unique<Node>(iv.lo);
                node->rightChild->loKey = iv.lo;
                node->rightChild->hiKey = iv.hi;
            }
            insertInto(node->rightChild.get(), iv);
        } else {
            node->loKey = std::min(node->loKey, iv.lo);
            node->hiKey = std::max(node->hiKey, iv.hi);
            node->left.push_back(iv.lo);
            node->right.push_back(iv.hi);
        }
    }

    bool eraseFrom(Node* node, const Interval& iv) {
        if (iv.hi < node->center) {
            node->loKey = std::min(node->loKey, iv.lo);
            if (node->leftChild) {
                bool found = eraseFrom(node->leftChild.get(), iv);
                if (found) rebuildChildren(node);
                return found;
            }
            return false;
        } else if (iv.lo > node->center) {
            node->hiKey = std::max(node->hiKey, iv.hi);
            if (node->rightChild) {
                bool found = eraseFrom(node->rightChild.get(), iv);
                if (found) rebuildChildren(node);
                return found;
            }
            return false;
        } else {
            for (size_t i = 0; i < node->left.size(); ++i) {
                if (node->left[i] == iv.lo && node->right[i] == iv.hi) {
                    node->left.erase(node->left.begin() + i);
                    node->right.erase(node->right.begin() + i);
                    return true;
                }
            }
            return false;
        }
    }

    void rebuildChildren(Node* node) {
        std::vector<Interval> ivs;
        std::vector<int> pts;
        flatten(node->leftChild.get(), ivs, pts);
        flatten(node->rightChild.get(), ivs, pts);
        std::sort(ivs.begin(), ivs.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        std::sort(pts.begin(), pts.end());
        if (ivs.empty() && pts.empty()) {
            node->leftChild = node->rightChild = nullptr;
        } else {
            // Recalculate loKey/hiKey for children ranges
            int lc = node->center;
            int rc = node->center;
            node->loKey = lc;
            node->hiKey = rc;
            for (auto& iv : ivs) {
                if (iv.hi <= lc) node->loKey = std::min(node->loKey, iv.lo);
                if (iv.lo >= rc) node->hiKey = std::max(node->hiKey, iv.hi);
            }
            // Simple rebuild
            std::vector<int> lpts, rpts;
            std::vector<Interval> livs, rivs;
            for (auto& iv : ivs) {
                if (iv.hi < lc) { livs.push_back(iv); lpts.push_back(iv.lo); lpts.push_back(iv.hi); }
                else if (iv.lo > rc) { rivs.push_back(iv); rpts.push_back(iv.lo); rpts.push_back(iv.hi); }
            }
            node->leftChild = build(livs, lpts);
            node->rightChild = build(rivs, rpts);
        }
    }

public:
    IntervalTree() = default;

    void insert(const Interval& iv) {
        if (!root_) {
            root_ = std::make_unique<Node>(iv.lo);
            root_->loKey = iv.lo;
            root_->hiKey = iv.hi;
            root_->left.push_back(iv.lo);
            root_->right.push_back(iv.hi);
        } else {
            insertInto(root_.get(), iv);
        }
    }

    bool erase(const Interval& iv) {
        if (!root_) return false;
        bool found = eraseFrom(root_.get(), iv);
        if (found) {
            // Rebuild root for simplicity
            std::vector<Interval> ivs;
            std::vector<int> pts;
            flatten(root_.get(), ivs, pts);
            std::sort(ivs.begin(), ivs.end(), [](const Interval& a, const Interval& b) {
                return a.lo < b.lo;
            });
            std::sort(pts.begin(), pts.end());
            root_ = build(ivs, pts);
        }
        return found;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> result;
        if (root_) query(root_.get(), pt, result);
        return result;
    }

    bool empty() const { return root_ == nullptr; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase({1, 5}));

    // Basic overlaps
    t.insert({1, 10});
    t.insert({3, 7});
    t.insert({12, 15});
    t.insert({5, 20});

    auto q = t.query(5);
    // Intervals containing 5: [1,10], [3,7], [5,20]
    assert(q.size() == 3);
    for (auto& iv : q) {
        assert(iv.lo <= 5 && 5 <= iv.hi);
    }

    // Point in [12,15] only
    q = t.query(13);
    assert(q.size() == 1);
    assert(q[0].lo == 12 && q[0].hi == 15);

    // Touching endpoints: point=10 should match [1,10] and [3,7] does not, [5,20] yes
    q = t.query(10);
    bool found1_10 = false, found5_20 = false;
    for (auto& iv : q) {
        if (iv.lo == 1 && iv.hi == 10) found1_10 = true;
        if (iv.lo == 5 && iv.hi == 20) found5_20 = true;
        if (iv.lo == 3 && iv.hi == 7) assert(false && "should not match");
    }
    assert(found1_10);
    assert(found5_20);

    // Touching at endpoint: point=12 should match [12,15]
    q = t.query(12);
    assert(q.size() == 1);
    assert(q[0].lo == 12);

    // Erase
    assert(t.erase({3, 7}));
    q = t.query(5);
    // [1,10] and [5,20] remain
    assert(q.size() == 2);
    for (auto& iv : q) {
        assert(!(iv.lo == 3 && iv.hi == 7));
    }

    // Erase non-existent
    assert(!t.erase({3, 7}));
    assert(!t.erase({100, 200}));

    // Point outside all intervals
    q = t.query(100);
    assert(q.empty());

    // Insert after erase
    t.insert({3, 7});
    q = t.query(5);
    assert(q.size() == 3);

    std::cout << "All tests passed.\n";
    return 0;
}
