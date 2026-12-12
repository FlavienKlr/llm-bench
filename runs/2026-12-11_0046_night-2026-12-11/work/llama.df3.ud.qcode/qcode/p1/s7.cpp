#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>
using namespace std;

struct Interval {
    int lo, hi;
    Interval(int a = 0, int b = 0) : lo(a), hi(b) {}
};

struct Node {
    int center;
    vector<Interval> intervals;
    vector<int> leftEnds, rightEnds; // sorted endpoints for subtrees
    vector<Node*> children;

    Node(int c) : center(c) {}

    void rebuild() {
        leftEnds.clear();
        rightEnds.clear();
        for (auto& iv : intervals) {
            leftEnds.push_back(iv.lo);
            rightEnds.push_back(iv.hi);
        }
        sort(leftEnds.begin(), leftEnds.end());
        sort(rightEnds.begin(), rightEnds.end());
    }
};

class IntervalTree {
    Node* root;

    static Node* build(vector<Interval>& ivs, int depth) {
        if (ivs.empty() || depth > 40) return nullptr;
        int lo = ivs[0].lo, hi = ivs[0].hi;
        for (auto& iv : ivs) {
            lo = min(lo, iv.lo);
            hi = max(hi, iv.hi);
        }
        int center = lo + hi;
        center >>= 1;
        Node* node = new Node(center);
        vector<Interval> left, right;
        for (auto& iv : ivs) {
            if (iv.hi < center) left.push_back(iv);
            else if (iv.lo > center) right.push_back(iv);
            else node->intervals.push_back(iv);
        }
        node->rebuild();
        if (!left.empty()) node->children.push_back(build(left, depth + 1));
        if (!right.empty()) node->children.push_back(build(right, depth + 1));
        return node;
    }

    void collect(Node* node, int point, vector<Interval>& out) {
        if (!node) return;
        for (auto& iv : node->intervals) {
            if (iv.lo <= point && point <= iv.hi)
                out.push_back(iv);
        }
        for (size_t i = 0; i < node->children.size(); i++) {
            bool goLeft = (i == 0);
            if (goLeft) {
                // left child: intervals with hi < center, recurse if leftEnds can reach point
                // find smallest leftEnd >= point in rightEnds to determine if subtree needed
                auto it = lower_bound(node->rightEnds.begin(), node->rightEnds.end(), point);
                // we go left if any interval in left child overlaps point
                // check if any leftEnd in left subtree's child <= point
                // We'll use the sorted lists of children
                if (it != node->rightEnds.end()) {
                    // there exists an interval with hi >= point, might overlap
                }
                // simpler: just check via the children's left/right info
                collect(node->children[i], point, out);
            } else {
                auto it = lower_bound(node->leftEnds.begin(), node->leftEnds.end(), point);
                // intervals sorted by lo; if smallest lo <= point, might overlap
                // Actually we need to decide based on child info
                collect(node->children[i], point, out);
            }
        }
    }

    bool contains(Node* node, const Interval& iv) {
        if (!node) return false;
        for (auto& x : node->intervals) {
            if (x.lo == iv.lo && x.hi == iv.hi) return true;
        }
        return false;
    }

    void eraseNode(Node* node, const Interval& iv) {
        if (!node) return;
        for (auto it = node->intervals.begin(); it != node->intervals.end(); ++it) {
            if (it->lo == iv.lo && it->hi == iv.hi) {
                node->intervals.erase(it);
                node->rebuild();
                return;
            }
        }
        for (auto* child : node->children) {
            if (iv.hi < node->center) {
                eraseNode(child, iv);
                break;
            } else if (iv.lo > node->center) {
                eraseNode(child, iv);
                break;
            }
        }
    }

    void free(Node* node) {
        if (!node) return;
        for (auto* c : node->children) free(c);
        delete node;
    }

public:
    IntervalTree() : root(nullptr) {}

    void insert(Interval iv) {
        if (!root) {
            vector<Interval> v = {iv};
            root = build(v, 0);
            return;
        }
        if (contains(root, iv)) return;
        // Simple: rebuild entire tree (under 200 lines constraint)
        vector<Interval> all;
        collectAll(root, all);
        all.push_back(iv);
        free(root);
        root = build(all, 0);
    }

    void erase(const Interval& iv) {
        if (!root) return;
        if (!contains(root, iv)) return;
        eraseNode(root, iv);
        // Rebuild to maintain balance
        vector<Interval> all;
        collectAll(root, all);
        free(root);
        root = build(all, 0);
    }

    vector<Interval> query(int point) {
        vector<Interval> result;
        collect(root, point, result);
        return result;
    }

    bool empty() { return root == nullptr; }

    size_t size() {
        vector<Interval> all;
        collectAll(root, all);
        return all.size();
    }

    ~IntervalTree() { free(root); }

private:
    void collectAll(Node* node, vector<Interval>& out) {
        if (!node) return;
        for (auto& iv : node->intervals) out.push_back(iv);
        for (auto* c : node->children) collectAll(c, out);
    }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());

    // Insert and query overlaps
    t.insert(Interval(1, 10));
    t.insert(Interval(5, 15));
    t.insert(Interval(20, 30));

    assert(!t.empty());
    assert(t.size() == 3);

    // Point 7 overlaps [1,10] and [5,15]
    auto r = t.query(7);
    assert(r.size() == 2);

    // Point 25 overlaps [20,30] only
    r = t.query(25);
    assert(r.size() == 1);
    assert(r[0].lo == 20 && r[0].hi == 30);

    // Point 0 overlaps nothing
    r = t.query(0);
    assert(r.empty());

    // Touching endpoints: point 10 overlaps [1,10] and [5,15]
    r = t.query(10);
    assert(r.size() == 2);

    // Touching endpoint: point 15 overlaps [5,15]
    r = t.query(15);
    assert(r.size() == 1);

    // Erase
    t.erase(Interval(5, 15));
    assert(t.size() == 2);

    r = t.query(7);
    assert(r.size() == 1);
    assert(r[0].lo == 1 && r[0].hi == 10);

    // Erase non-existent
    t.erase(Interval(99, 100));
    assert(t.size() == 2);

    // Erase remaining, tree becomes empty
    t.erase(Interval(1, 10));
    t.erase(Interval(20, 30));
    assert(t.empty());
    assert(t.query(5).empty());

    // Duplicate insert
    IntervalTree t2;
    t2.insert(Interval(3, 7));
    t2.insert(Interval(3, 7));
    assert(t2.size() == 1);

    cout << "All tests passed." << endl;
    return 0;
}
