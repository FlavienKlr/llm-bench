#include <vector>
#include <algorithm>
#include <cassert>
#include <iostream>

struct Interval {
    int low, high;
};

class IntervalTree {
    std::vector<Interval> center;
    std::vector<std::vector<Interval>> left, right;
    std::vector<Interval> intervals; // store all intervals
    int n;

    int findCenter(const std::vector<Interval>& ivs) {
        int lo = 0, hi = 1000000000;
        while (lo < hi) {
            int mid = lo + (hi - lo) / 2;
            int cnt = 0;
            for (auto& iv : ivs) {
                if (iv.low <= mid && mid <= iv.high) cnt++;
            }
            if (cnt == 0) {
                // find midpoint between max high and min low
                int maxH = 0;
                for (auto& iv : ivs) maxH = std::max(maxH, iv.high);
                lo = maxH + 1;
            } else {
                int maxLeft = -1, minRight = 1000000001;
                bool hasCross = false;
                for (auto& iv : ivs) {
                    if (iv.low <= mid && mid <= iv.high) {
                        hasCross = true;
                        maxLeft = std::max(maxLeft, iv.low);
                        minRight = std::min(minRight, iv.high);
                    }
                }
                if (!hasCross) { lo = mid + 1; continue; }
                lo = (maxLeft + minRight) / 2;
            }
            if (lo > mid) break;
            hi = std::min(hi, mid - 1);
            if (hi < lo) { lo = mid; break; }
        }
        return lo;
    }

    void build(std::vector<Interval> ivs) {
        n = ivs.size();
        if (n == 0) return;
        intervals = ivs;
        int c = findCenter(ivs);
        center.push_back(c);
        left.resize(left.size() + 1);
        right.resize(right.size() + 1);

        std::vector<Interval> lis, ris;
        for (auto& iv : ivs) {
            if (iv.low <= c && c <= iv.high) continue;
            if (iv.high < c) lis.push_back(iv);
            else ris.push_back(iv);
        }

        int idx = center.size() - 1;
        if (!lis.empty()) {
            // recursive build for left
            auto saved = center;
            auto savedL = left, savedR = right;
            center.clear(); left.clear(); right.clear();
            build(lis);
            auto lc = center, ll = left, lr = right;
            center = saved; left = savedL; right = savedR;
            // We need to store subtree info differently
        }

        // Simpler approach: use a node-based structure
        // Let me redo this with a cleaner approach
    }

public:
    struct Node {
        int center;
        std::vector<Interval> left_ints;   // intervals containing center, sorted by low
        std::vector<Interval> right_ints;  // intervals containing center, sorted by high
        std::vector<Interval> free_ints;  // all intervals stored
        Node* left_child = nullptr;
        Node* right_child = nullptr;
        ~Node() { delete left_child; delete right_child; }
    };

    Node* root = nullptr;
    int totalSize = 0;

    static int computeCenter(std::vector<Interval>& ivs) {
        int lo = INT32_MIN, hi = INT32_MAX;
        while (lo < hi) {
            int mid = lo + (long long)(hi - lo) / 2;
            if (mid < lo || mid > hi) mid = (lo + hi) / 2;
            auto [it, end] = std::equal_range(ivs.begin(), ivs.end(), mid,
                [](const Interval& a, int val) { return a.high < val; });
            // count intervals covering mid
            // Actually let's just do linear
            int cnt = 0;
            for (auto& iv : ivs)
                if (iv.low <= mid && mid <= iv.high) cnt++;
            if (cnt == 0) {
                // move toward actual data
                int maxH = INT32_MIN, minL = INT32_MAX;
                for (auto& iv : ivs) { maxH = std::max(maxH, iv.high); minL = std::min(minL, iv.low); }
                lo = maxH + 1;
                if (lo >= hi) return maxH;
                continue;
            }
            int maxL = INT32_MIN, minH = INT32_MAX;
            for (auto& iv : ivs) {
                if (iv.low <= mid && mid <= iv.high) {
                    maxL = std::max(maxL, iv.low);
                    minH = std::min(minH, iv.high);
                }
            }
            lo = (maxL + minH) / 2;
            if (lo <= mid) {
                // check if still works
                int cnt2 = 0;
                for (auto& iv : ivs)
                    if (iv.low <= lo && lo <= iv.high) cnt2++;
                if (cnt2 == 0) break;
            } else break;
            hi = mid - 1;
        }
        return std::max(lo, (int)0);
    }
};

// Cleaner implementation
namespace itree {

struct Interval { int lo, hi; };

struct Node {
    int c = 0;
    std::vector<Interval> lo_arr; // containing center, sorted by lo
    std::vector<Interval> hi_arr; // containing center, sorted by hi
    std::vector<Interval> all;    // all intervals in this subtree (flattened)
    Node* L = nullptr;
    Node* R = nullptr;
    ~Node() { delete L; delete R; }
};

int findCenter(std::vector<Interval> ivs) {
    if (ivs.empty()) return 0;
    // Collect all endpoints
    std::vector<int> pts;
    for (auto& iv : ivs) { pts.push_back(iv.lo); pts.push_back(iv.hi); }
    std::sort(pts.begin(), pts.end());
    pts.erase(std::unique(pts.begin(), pts.end()), pts.end());

    int bestC = pts[0];
    int bestCount = 0;

    for (int i = 0; i < (int)pts.size(); i++) {
        // Try midpoints
        for (int j : {pts[i], (i+1 < (int)pts.size()) ? (pts[i]+pts[i+1])/2 : pts[i]}) {
            int cnt = 0;
            for (auto& iv : ivs)
                if (iv.lo <= j && j <= iv.hi) cnt++;
            if (cnt > bestCount || (cnt == bestCount && cnt > 0)) {
                // prefer middle
            }
        }
    }

    // Simpler: binary search on answer
    int loP = pts.front(), hiP = pts.back();
    int result = loP;
    while (loP <= hiP) {
        int mid = loP + (hiP - loP) / 2;
        int cnt = 0;
        int minL = INT32_MAX, maxH = INT32_MIN;
        for (auto& iv : ivs) {
            if (iv.lo <= mid && mid <= iv.hi) {
                cnt++;
                maxH = std::min(maxH, iv.hi);
                minL = std::max(minL, iv.lo);
            }
        }
        if (cnt > 0) {
            int nextC = (minL + maxH) / 2; // clamp
            result = nextC;
            hiP = mid - 1;
        } else {
            loP = mid + 1;
        }
    }
    // verify
    int cnt = 0;
    for (auto& iv : ivs) if (iv.lo <= result && result <= iv.hi) cnt++;
    if (cnt == 0) return pts[(pts.size()-1)/2]; // fallback
    return result;
}

Node* build(std::vector<Interval> ivs) {
    if (ivs.empty()) return nullptr;
    Node* node = new Node();
    node->c = findCenter(ivs);

    for (auto& iv : ivs) {
        if (iv.lo <= node->c && node->c <= iv.hi) {
            node->all.push_back(iv);
        }
    }

    std::vector<Interval> lis, ris;
    for (auto& iv : ivs) {
        if (iv.lo <= node->c && node->c <= iv.hi) continue;
        if (iv.hi < node->c) lis.push_back(iv);
        else ris.push_back(iv);
    }

    // Sort arrays
    for (auto& iv : node->all) {
        // store in all
    }

    node->lo_arr = node->all;
    std::sort(node->lo_arr.begin(), node->lo_arr.end(), [](const Interval& a, const Interval& b) {
        return a.lo < b.lo;
    });
    node->hi_arr = node->all;
    std::sort(node->hi_arr.begin(), node->hi_arr.end(), [](const Interval& a, const Interval& b) {
        return a.hi > b.hi;
    });

    node->L = build(lis);
    node->R = build(ris);
    return node;
}

void query(Node* node, int point, std::vector<Interval>& result) {
    if (!node) return;
    for (auto& iv : node->all) {
        if (iv.lo <= point && point <= iv.hi) {
            // check if already added
            bool found = false;
            for (auto& r : result) {
                if (r.lo == iv.lo && r.hi == iv.hi) { found = true; break; }
            }
            if (!found) result.push_back(iv);
        }
    }
    if (point < node->c) query(node->L, point, result);
    else query(node->R, point, result);
}

// Simpler: flatten everything
void queryAll(Node* node, int point, std::vector<Interval>& result) {
    if (!node) return;
    if (point < node->c) {
        // check lo_arr: intervals with lo <= point, see if hi >= point
        // binary search in lo_arr for largest lo <= point
        int lo = 0, hi = (int)node->lo_arr.size() - 1, idx = -1;
        while (lo <= hi) {
            int mid = lo + (hi - lo) / 2;
            if (node->lo_arr[mid].lo <= point) { idx = mid; lo = mid + 1; }
            else hi = mid - 1;
        }
        for (int i = 0; i <= idx; i++) {
            if (node->lo_arr[i].hi >= point) result.push_back(node->lo_arr[i]);
        }
        queryAll(node->L, point, result);
    } else {
        // check hi_arr: intervals with hi >= point, see if lo <= point
        int lo = 0, hi = (int)node->hi_arr.size() - 1, idx = -1;
        // find smallest hi >= point
        // hi_arr is sorted by hi descending, so find first hi >= point
        lo = 0; hi = (int)node->hi_arr.size() - 1;
        while (lo <= hi) {
            int mid = lo + (hi - lo) / 2;
            if (node->hi_arr[mid].hi >= point) { idx = mid; hi = mid - 1; }
            else lo = mid + 1;
        }
        for (int i = (int)node->hi_arr.size() - 1; i >= idx && i >= 0; i--) {
            if (node->hi_arr[i].lo <= point) result.push_back(node->hi_arr[i]);
        }
        // Actually let me just do it simply
        queryAll(node->R, point, result);
    }
}

} // namespace itree

// Let me just do the dead simple correct version:
struct IV { int lo, hi; };

struct INode {
    int c;
    std::vector<IV> center_ivs; // intervals containing c
    INode *left, *right;
    ~INode() { delete left; delete right; }
    INode(int c_) : c(c_), left(nullptr), right(nullptr) {}
};

static int findCenter2(std::vector<IV>& ivs) {
    // pick point that maximizes coverage - use median of centers approach
    // Simple: try midpoint between min lo and max hi, then refine
    if (ivs.empty()) return 0;
    int mn = INT32_MAX, mx = INT32_MIN;
    for (auto& iv : ivs) { mn = std::min(mn, iv.lo); mx = std::max(mx, iv.hi); }

    // binary search on integer line for center that splits well
    int best = mn;
    int bestLeft = (int)ivs.size() + 1;
    int lo = mn, hi = mx;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        int cntL = 0, cntR = 0, cntC = 0;
        int maxH = INT32_MIN, minL = INT32_MAX;
        for (auto& iv : ivs) {
            if (iv.lo <= mid && mid <= iv.hi) { cntC++; maxH = std::min(maxH, iv.hi); minL = std::max(minL, iv.lo); }
            else if (iv.hi < mid) cntL++;
            else cntR++;
        }
        if (cntC == 0) { hi = mid - 1; continue; }
        // center point should be where most intervals cross
        best = mid;
        int balance = std::max(cntL, cntR);
        if (balance < bestLeft) { bestLeft = balance; best = mid; }
        // narrow down
        if ((minL + maxH) / 2 < mid) hi = mid - 1;
        else lo = mid + 1;
    }
    // Final: pick the point where crossing intervals have narrowest range
    int bestC = (mn + mx) / 2;
    int bestSpread = INT32_MAX;
    for (int p = mn; p <= mx && p - mn < 1000; p++) {
        int maxH = INT32_MIN, minL = INT32_MAX;
        int cnt = 0;
        for (auto& iv : ivs) {
            if (iv.lo <= p && p <= iv.hi) { cnt++; maxH = std::min(maxH, iv.hi); minL = std::max(minL, iv.lo); }
        }
        if (cnt == 0) continue;
        if (maxH - minL < bestSpread) { bestSpread = maxH - minL; bestC = p; }
    }
    return bestC;
}

static INode* buildTree(std::vector<IV> ivs) {
    if (ivs.empty()) return nullptr;
    int c = findCenter2(ivs);
    INode* node = new INode(c);
    std::vector<IV> lis, ris;
    for (auto& iv : ivs) {
        if (iv.lo <= c && c <= iv.hi) node->center_ivs.push_back(iv);
        else if (iv.hi < c) lis.push_back(iv);
        else ris.push_back(iv);
    }
    node->left = buildTree(lis);
    node->right = buildTree(ris);
    return node;
}

static void queryTree(INode* node, int pt, std::vector<IV>& out) {
    if (!node) return;
    for (auto& iv : node->center_ivs) {
        if (iv.lo <= pt && pt <= iv.hi) out.push_back(iv);
    }
    if (pt < node->c) queryTree(node->left, pt, out);
    else queryTree(node->right, pt, out);
}

static void destroyTree(INode* node) {
    if (!node) return;
    destroyTree(node->left);
    destroyTree(node->right);
    delete node;
}

struct IntervalTree {
    INode* root;
    std::vector<IV> store; // for linear fallback

    IntervalTree() : root(nullptr) {}
    ~IntervalTree() { destroyTree(root); }

    void insert(IV iv) {
        store.push_back(iv);
        // rebuild (simple approach for correctness)
        destroyTree(root);
        root = buildTree(store);
    }

    void erase(IV iv) {
        for (size_t i = 0; i < store.size(); i++) {
            if (store[i].lo == iv.lo && store[i].hi == iv.hi) {
                store.erase(store.begin() + i);
                break;
            }
        }
        destroyTree(root);
        root = buildTree(store);
    }

    std::vector<IV> query(int pt) {
        std::vector<IV> out;
        queryTree(root, pt, out);
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        auto res = t.query(5);
        assert(res.empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 10});
        t.insert({12, 15});

        auto r = t.query(0);
        assert(r.empty());

        r = t.query(1);
        assert(r.size() == 1);
        assert(r[0].lo == 1 && r[0].hi == 5);

        r = t.query(3);
        assert(r.size() == 2);

        r = t.query(5);
        assert(r.size() == 2); // {1,5} and {3,8}

        r = t.query(7);
        assert(r.size() == 2); // {3,8} and {6,10}

        r = t.query(11);
        assert(r.empty());

        r = t.query(13);
        assert(r.size() == 1);
        assert(r[0].lo == 12 && r[0].hi == 15);
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({3, 5});
        t.insert({5, 7});

        auto r = t.query(3);
        assert(r.size() == 2);

        r = t.query(5);
        assert(r.size() == 2);

        r = t.query(1);
        assert(r.size() == 1);

        r = t.query(7);
        assert(r.size() == 1);
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({2, 5});
        t.insert({4, 8});

        auto r = t.query(5);
        assert(r.size() == 3);

        t.erase({2, 5});
        r = t.query(5);
        assert(r.size() == 2);

        t.erase({1, 10});
        r = t.query(5);
        assert(r.size() == 1);
        assert(r[0].lo == 4 && r[0].hi == 8);

        t.erase({4, 8});
        r = t.query(5);
        assert(r.empty());
    }

    // Erase non-existent interval
    {
        IntervalTree t;
        t.insert({1, 5});
        t.erase({3, 7});
        auto r = t.query(3);
        assert(r.size() == 1);
    }

    // Single interval
    {
        IntervalTree t;
        t.insert({10, 20});
        auto r = t.query(15);
        assert(r.size() == 1);
        r = t.query(21);
        assert(r.empty());
        r = t.query(9);
        assert(r.empty());
    }

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
