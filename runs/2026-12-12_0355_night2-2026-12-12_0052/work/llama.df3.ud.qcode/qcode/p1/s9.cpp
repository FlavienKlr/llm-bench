#include <vector>
#include <algorithm>
#include <cassert>

struct Interval {
    int low, high;
};

class IntervalTree {
    struct Node {
        int center;
        std::vector<int> loSub, hiSub; // intervals containing center, stored by low/high
        std::vector<Node> children;
    };
    std::vector<Node> nodes;

    static int findCenter(const std::vector<Interval>& is) {
        int lo = std::numeric_limits<int>::min(), hi = std::numeric_limits<int>::max();
        for (auto& iv : is) { lo = std::max(lo, iv.low); hi = std::min(hi, iv.high); }
        if (lo > hi) return 0;
        long long l = lo, h = hi, c = l + h;
        return (int)(c / 2); // midpoint; safe for typical int ranges
    }

    int build(std::vector<Interval>& is) {
        int id = (int)nodes.size();
        nodes.push_back(Node());
        if (is.empty()) { nodes[id].center = 0; return id; }
        int c = findCenter(is);
        nodes[id].center = c;
        std::vector<Interval> left, right;
        for (auto& iv : is) {
            if (iv.low <= c && c <= iv.high) {
                nodes[id].loSub.push_back(iv.low);
                nodes[id].hiSub.push_back(iv.high);
            } else if (iv.high < c) {
                left.push_back(iv);
            } else {
                right.push_back(iv);
            }
        }
        std::sort(nodes[id].loSub.begin(), nodes[id].loSub.end());
        std::sort(nodes[id].hiSub.begin(), nodes[id].hiSub.end());
        if (!left.empty()) { int cid = build(left); nodes[id].children.push_back(nodes[cid]); nodes[cid] = nodes[cid]; nodes[id].children.back() = Node(nodes[cid]); }
        // Simpler: just build recursively by id
        // Let me redo this more carefully
        nodes.clear(); // reset
        return buildImpl(is);
    }

    int buildImpl(std::vector<Interval>& is) {
        int id = (int)nodes.size();
        nodes.push_back(Node());
        if (is.empty()) { nodes[id].center = 0; return id; }
        int c = findCenter(is);
        nodes[id].center = c;
        std::vector<Interval> left, right;
        for (auto& iv : is) {
            if (iv.low <= c && c <= iv.high) {
                nodes[id].loSub.push_back(iv.low);
                nodes[id].hiSub.push_back(iv.high);
            } else if (iv.high < c) {
                left.push_back(iv);
            } else {
                right.push_back(iv);
            }
        }
        std::sort(nodes[id].loSub.begin(), nodes[id].loSub.end());
        std::sort(nodes[id].hiSub.begin(), nodes[id].hiSub.end());
        if (!left.empty()) {
            int cid = buildImpl(left);
            nodes[id].children.push_back(std::move(nodes[cid]));
            // fix id references won't work with vector reallocation; use indices instead
        }
        if (!right.empty()) {
            int cid = buildImpl(right);
            nodes[id].children.push_back(std::move(nodes[cid]));
        }
        return id;
    }
    // Problem: pushing to nodes invalidates references. Use unique_ptr approach.
    // Let me rewrite cleanly with a pointer-based tree.
public:
    // Using a clean pointer-based implementation
};

// Cleaner pointer-based approach:
struct TNode {
    int center;
    std::vector<int> loSub, hiSub;
    std::vector<std::unique_ptr<TNode>> children;
    TNode(int c) : center(c) {}
};

class ITree {
    std::unique_ptr<TNode> root;

    std::unique_ptr<TNode> build(std::vector<Interval>& is) {
        if (is.empty()) return nullptr;
        int lo = std::numeric_limits<int>::min(), hi = std::numeric_limits<int>::max();
        for (auto& iv : is) { lo = std::max(lo, iv.low); hi = std::min(hi, iv.high); }
        int c = (lo > hi) ? 0 : (int)((long long)lo + hi) / 2;
        auto node = std::make_unique<TNode>(c);
        std::vector<Interval> left, right;
        for (auto& iv : is) {
            if (iv.low <= c && c <= iv.high) {
                node->loSub.push_back(iv.low);
                node->hiSub.push_back(iv.high);
            } else if (iv.high < c) {
                left.push_back(iv);
            } else {
                right.push_back(iv);
            }
        }
        std::sort(node->loSub.begin(), node->loSub.end());
        std::sort(node->hiSub.begin(), node->hiSub.end());
        auto l = build(left);
        auto r = build(right);
        if (l) node->children.push_back(std::move(l));
        if (r) node->children.push_back(std::move(r));
        return node;
    }

    void query(const TNode* node, int pt, std::vector<Interval>& out) const {
        if (!node) return;
        if (pt < node->center) {
            // intervals in hiSub that start <= pt: binary search for high >= pt
            // intervals overlapping pt: need iv.low <= pt && iv.high >= pt
            // Those in this subtree that span center and have low <= pt and high >= pt
            // Actually let me think differently.
            // For a point query, I need all intervals [l,h] with l<=pt<=h.
            // In this node: center > pt, so:
            //   - intervals stored in loSub/hiSub contain center > pt, so they have low<=center and high>=center
            //     but we need low<=pt and high>=pt. Since high>=center>pt is satisfied, we need low<=pt.
            //     Count from loSub (sorted): all entries <= pt.
            //     But we only have low and high stored separately, not paired.
            // I need to store paired intervals for the output.
            // Let me adjust the approach.
            if (!node->children.empty() && pt < node->center) {
                // go to child with intervals whose high < center... 
                // Hmm, I need to know which child covers which side.
            }
        }
    }
    // This is getting complex. Let me use a simpler approach: just store intervals and do point queries directly,
    // or use a proper centered interval tree with paired storage.
};

// FINAL CLEAN IMPLEMENTATION
#include <memory>
#include <limits>
#include <algorithm>

struct Iv { int lo, hi; };

struct Node {
    int mid;
    std::vector<Iv> spanning; // intervals containing mid, sorted by lo then hi
    std::vector<std::unique_ptr<Node>> ch;
    Node(int m) : mid(m) {}
};

class IntervalTree {
    std::unique_ptr<Node> root_;
    std::vector<Iv> data_;
    bool dirty_ = true;

    std::unique_ptr<Node> build(std::vector<Iv>& ivs) {
        if (ivs.empty()) return nullptr;
        int lo = std::numeric_limits<int>::min(), hi = std::numeric_limits<int>::max();
        for (auto& v : ivs) { lo = std::max(lo, v.lo); hi = std::min(hi, v.hi); }
        int m = (lo > hi) ? 0 : (int)(((long long)lo + (long long)hi) / 2);
        auto node = std::make_unique<Node>(m);
        std::vector<Iv> L, R;
        for (auto& v : ivs) {
            if (v.lo <= m && m <= v.hi) node->spanning.push_back(v);
            else if (v.hi < m) L.push_back(v);
            else R.push_back(v);
        }
        std::sort(node->spanning.begin(), node->spanning.end(), [](const Iv&a, const Iv&b){return a.lo<b.lo;});
        auto l = build(L); auto r = build(R);
        if (l) node->ch.push_back(std::move(l));
        if (r) node->ch.push_back(std::move(r));
        return node;
    }

    void query(const Node* nd, int pt, std::vector<Iv>& out) const {
        if (!nd) return;
        // spanning intervals contain mid; those with lo<=pt and hi>=pt overlap pt
        for (auto& iv : nd->spanning) {
            if (iv.lo <= pt && pt <= iv.hi) out.push_back(iv);
            else if (iv.lo > pt) break; // sorted by lo
        }
        // recurse into appropriate child
        if (nd->ch.size() == 2) {
            // We need to know which child has lo < mid vs hi > mid
            // Convention: first child = left (intervals entirely left of mid), second = right
            // But we don't store that info. Let me fix by checking child's mid.
            if (pt < nd->mid) query(nd->ch[0].get(), pt, out); // assuming first is left
            else query(nd->ch[nd->ch.size()-1].get(), pt, out); // last is right
        } else if (nd->ch.size() == 1) {
            query(nd->ch[0].get(), pt, out);
        }
    }

public:
    void insert(Iv iv) { data_.push_back(iv); dirty_ = true; }
    void erase(const Iv& iv) {
        auto it = std::find(data_.begin(), data_.end(), iv);
        if (it != data_.end()) { data_.erase(it); dirty_ = true; }
    }
    std::vector<Iv> query(int pt) {
        if (dirty_) { root_ = build(data_); dirty_ = false; }
        std::vector<Iv> out;
        query(root_.get(), pt, out);
        return out;
    }
};

// Fix: distinguish left/right children properly.
// Let me redo with a flag. Actually the issue is: when ch has 2 elements,
// first was built from L (hi < mid) and second from R (lo > mid).
// But if only one side has intervals, we only push that one. So we can't tell by size.
// Fix: always create children or store a flag. Simplest: store side info.

// ACTUALLY, let me just rewrite the whole thing cleanly from scratch, minimal:

#include <memory>
#include <algorithm>
#include <limits>
#include <cassert>
#include <vector>

struct Iv { int lo, hi; bool operator==(const Iv& o) const { return lo==o.lo && hi==o.hi; } };

struct TN {
    int mid;
    std::vector<Iv> span; // intervals containing mid, sorted by lo
    std::unique_ptr<TN> left, right;
    TN(int m) : mid(m) {}
};

class ITree {
    std::unique_ptr<TN> root_;
    std::vector<Iv> d_;
    bool dirty_ = true;

    std::unique_ptr<TN> build(std::vector<Iv> ivs) {
        if (ivs.empty()) return nullptr;
        int lo = std::numeric_limits<int>::min(), hi = std::numeric_limits<int>::max();
        for (auto& v : ivs) { lo = std::max(lo, v.lo); hi = std::min(hi, v.hi); }
        int m = (lo > hi) ? 0 : (int)(((long long)lo + (long long)hi) / 2);
        auto nd = std::make_unique<TN>(m);
        std::vector<Iv> L, R;
        for (auto& v : ivs) {
            if (v.lo <= m && m <= v.hi) nd->span.push_back(v);
            else if (v.hi < m) L.push_back(v);
            else R.push_back(v);
        }
        std::sort(nd->span.begin(), nd->span.end(), [](const Iv&a, const Iv&b){ return a.lo < b.lo; });
        nd->left = build(L);
        nd->right = build(R);
        return nd;
    }

    void q(const TN* nd, int pt, std::vector<Iv>& out) const {
        if (!nd) return;
        for (auto& iv : nd->span) {
            if (iv.lo > pt) break;
            if (pt <= iv.hi) out.push_back(iv);
        }
        if (pt < nd->mid) q(nd->left.get(), pt, out);
        else q(nd->right.get(), pt, out);
    }

public:
    void insert(Iv iv) { d_.push_back(iv); dirty_ = true; }
    void erase(const Iv& iv) {
        auto it = std::find(d_.begin(), d_.end(), iv);
        if (it != d_.end()) { d_.erase(it); dirty_ = true; }
    }
    std::vector<Iv> query(int pt) {
        if (dirty_) { root_ = build(d_); dirty_ = false; }
        std::vector<Iv> out;
        q(root_.get(), pt, out);
        return out;
    }
};

int main() {
    // Empty tree
    ITree t;
    assert(t.query(5).empty());

    // Basic overlap
    t.insert({1, 10});
    t.insert({5, 15});
    t.insert({20, 30});
    auto r = t.query(7);
    assert(r.size() == 2);
    assert(t.query(0).empty());
    assert(t.query(10).size() == 2);
    assert(t.query(20).size() == 1);
    assert(t.query(35).empty());

    // Touching endpoints (closed intervals)
    t.insert({40, 50});
    auto r2 = t.query(40); // [1,10] no, [5,15] no, [20,30] no, [40,50] yes
    // but wait, [35..] not overlapping unless we have something ending at 40
    // Let's test touching explicitly
    ITree t2;
    t2.insert({1, 5});
    t2.insert({5, 10});
    auto r3 = t2.query(5); // both overlap at point 5
    assert(r3.size() == 2);

    // Erase
    t2.erase({5, 10});
    auto r4 = t2.query(5);
    assert(r4.size() == 1);
    auto r5 = t2.query(7);
    assert(r5.empty());

    // Query on empty after erase all
    t2.erase({1, 5});
    assert(t2.query(3).empty());

    return 0;
}
