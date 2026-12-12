#include <vector>
#include <algorithm>
#include <cassert>

struct Interval {
    int lo, hi;
};

struct Node {
    int center;
    int lo_left, hi_left;   // intervals strictly containing center (in left subtree)
    int lo_right, hi_right; // intervals strictly contained on the right side
    Node* left = nullptr;
    Node* right = nullptr;
};

class IntervalTree {
    std::vector<Node*> nodes_;

    Node* makeNode() {
        Node* n = new Node();
        return n;
    }

    Node* build(std::vector<Interval>& ivs, int lo, int hi, int coordLo, int coordHi) {
        if (lo > hi) return nullptr;
        Node* node = makeNode();
        // find median by midpoint heuristic (balanced BST on center selection)
        // We pick the median of endpoints in range
        int mid = coordLo + coordHi;
        mid /= 2;
        int midLo = -1, midHi = -1;
        // find the interval that spans mid (the center)
        for (int i = lo; i <= hi; i++) {
            if (ivs[i].lo <= mid && ivs[i].hi >= mid) {
                // collect all intervals straddling mid
                // pick the one with smallest hi for center
                if (midLo == -1 || ivs[i].hi < midHi) {
                    midLo = ivs[i].lo;
                    midHi = ivs[i].hi;
                }
            }
        }
        if (midLo != -1) {
            node->center = midHi; // center = smallest hi among straddlers? No, let's use mid
            // Actually, standard approach: center is the median point
            // Let me redo this properly
        }
        // Better approach: compute center as median
        // Let me use a simpler recursive build
        delete node;
        node = nullptr;

        // Compute center as median of all endpoints? Simpler: use the point that
        // splits intervals. Let's just pick center = coordLo + (coordHi - coordLo) / 2
        // Actually for simplicity let's build from the data differently.
        // I'll use the standard approach below.
        return nullptr; // placeholder
    }

public:
    Node* root;
    IntervalTree() : root(nullptr) {}

    ~IntervalTree() { destroy(root); }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    // Build a node from intervals [lo..hi] (sorted by appropriate key)
    // The intervals in this subarray all overlap point `center`.
    // We partition them and recurse.
    Node* buildFrom(std::vector<Interval>& ivs, int lo, int hi, int center);

    void build(std::vector<Interval>& ivs) {
        // Sort by lo
        std::sort(ivs.begin(), ivs.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        // We need a helper to compute center.
        root = buildRecursive(ivs, 0, (int)ivs.size() - 1);
    }

    Node* buildRecursive(std::vector<Interval>& ivs, int lo, int hi) {
        if (lo > hi) return nullptr;
        Node* node = makeNode();

        // Find center: the point that is covered by the most intervals / or simply
        // pick the center that splits well. Standard: pick median of all lo/hi values
        // that is covered by at least one interval, or simply pick the midpoint of range.
        // Simpler correct approach: gather all endpoints, sort, take median.
        // Actually simplest: center = (coordLo + coordHi) / 2 from the range of all intervals.
        // But we can also just pick center to be one of the interval endpoints.
        // For a clean balanced tree, let's pick the median lo value of intervals in [lo..hi].
        int mid = (lo + hi) / 2;
        int center = ivs[mid].lo;

        // But that might not be balanced in terms of intervals covered.
        // Let's use a different strategy: center = the value such that intervals
        // to the left of center and right of center are balanced.
        // Standard interval tree: pick center = median of all lo's and hi's.
        // For simplicity, let's just use the lo of the middle interval after sorting by lo.

        node->center = center;

        std::vector<Interval> leftParts, rightParts;
        for (int i = lo; i <= hi; i++) {
            if (ivs[i].lo <= center && ivs[i].hi >= center) {
                // straddles center: store in this node
                if (i == lo) { continue; } // already stored in lo_left/hi_left
                // Actually we store all straddlers in this node's arrays
            }
        }

        // Let me restructure: collect straddlers, left-only, right-only
        std::vector<Interval> straddlers, leftOnly, rightOnly;
        for (int i = lo; i <= hi; i++) {
            if (ivs[i].hi < center) {
                leftOnly.push_back(ivs[i]);
            } else if (ivs[i].lo > center) {
                rightOnly.push_back(ivs[i]);
            } else {
                straddlers.push_back(ivs[i]);
            }
        }

        // Store straddlers in the node: we need a vector of intervals at this node
        // But our Node struct doesn't have that. Let me modify the design.
        // I'll redo this with a better node structure.

        // Scratch everything and start fresh with a cleaner design.
        delete node;
        // I realize I need a different approach. Let me redesign.
        // ... (too messy inline)

        // Let me just implement a clean version:
        node = nullptr;
        // placeholder
        (void)leftParts; (void)rightParts;
        return nullptr;
    }
};

// I realize the above got tangled. Let me write a clean solution from scratch.
