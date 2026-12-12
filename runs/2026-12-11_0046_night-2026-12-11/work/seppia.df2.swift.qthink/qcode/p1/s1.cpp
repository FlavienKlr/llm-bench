#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>

struct Interval {
    long long l, r;
    int id;
};

struct Node {
    long long center;
    std::vector<Interval> left, right, centered;
    std::unique_ptr<Node> lc, rc;
};

// Centered (centered-interval) tree. Intervals are closed: [l, r],
// so a point p overlaps [l, r] iff l <= p && p <= r (touching endpoints count).
class IntervalTree {
    std::vector<Interval> data;
    std::unique_ptr<Node> root;
    int nextId = 0;

    static std::unique_ptr<Node> build(std::vector<Interval> v) {
        if (v.empty()) return nullptr;
        auto n = std::make_unique<Node>();
        std::vector<long long> starts;
        for (const auto& iv : v) starts.push_back(iv.l);
        std::sort(starts.begin(), starts.end());
        n->center = starts[starts.size() / 2];
        for (auto& iv : v) {
            if (iv.r < n->center) n->left.push_back(iv);
            else if (iv.l > n->center) n->right.push_back(iv);
            else n->centered.push_back(iv);
        }
        n->lc = build(n->left);
        n->rc = build(n->right);
        return n;
    }

    static void insertInto(Node* n, const Interval& iv) {
        if (iv.l <= n->center && n->center <= iv.r) { n->centered.push_back(iv); return; }
        if (iv.r < n->center) {
            if (!n->lc) n->lc = build({iv});
            else insertInto(n->lc.get(), iv);
        } else {
            if (!n->rc) n->rc = build({iv});
            else insertInto(n->rc.get(), iv);
        }
    }

    static void queryRec(const Node* n, long long p, std::vector<Interval>& out) {
        if (!n) return;
        if (p < n->center) queryRec(n->lc.get(), p, out);
        else queryRec(n->rc.get(), p, out);
        for (const auto& iv : n->centered)
            if (iv.l <= p && p <= iv.r) out.push_back(iv);
    }

public:
    int insert(Interval iv) {
        iv.id = nextId++;
        data.push_back(iv);
        if (!root) root = build({iv});
        else insertInto(root.get(), iv);
        return iv.id;
    }

    void erase(int id) {
        data.erase(std::remove_if(data.begin(), data.end(),
                   [id](const Interval& iv) { return iv.id == id; }), data.end());
        root = build(data);  // simple rebuild
    }

    std::vector<Interval> query(long long p) const {
        std::vector<Interval> out;
        queryRec(root.get(), p, out);
        return out;
    }

    bool empty() const { return data.empty(); }
    size_t size() const { return data.size(); }
};

static bool has(const std::vector<Interval>& v, int id) {
    return std::any_of(v.begin(), v.end(), [id](const Interval& iv) { return iv.id == id; });
}

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());  // empty tree

    int a = t.insert({-10, 5});
    int b = t.insert({2, 7});
    int c = t.insert({8, 20});
    int d = t.insert({15, 17});
    int e = t.insert({4, 8});
    assert(t.size() == 5);

    // Overlaps
    auto q = t.query(0);   // -10..5 and 2..7 contain 0? no: 2..7 does not. only a
    assert(q.size() == 1 && has(q, a));
    q = t.query(3);        // a(-10..5), b(2..7), e(4..8)
    assert(q.size() == 3 && has(q, a) && has(q, b) && has(q, e));
    q = t.query(16);       // c(8..20), d(15..17)
    assert(q.size() == 2 && has(q, c) && has(q, d));
    assert(t.query(100).empty());  // outside everything

    // Touching endpoints (closed intervals): p=5 hits a(-10..5) and b(2..7); p=8 hits b and c and e
    q = t.query(5);
    assert(has(q, a) && has(q, b) && q.size() == 2);
    q = t.query(8);
    assert(has(q, b) && has(q, c) && has(q, e) && q.size() == 3);

    // Erase
    t.erase(a);
    assert(t.size() == 4);
    q = t.query(5);
    assert(!has(q, a) && has(q, b) && q.size() == 1);
    q = t.query(0);
    assert(q.empty());
    t.erase(b); t.erase(e); t.erase(c); t.erase(d);
    assert(t.empty());
    assert(t.query(0).empty());

    // Reuse after full erase
    int f = t.insert({1, 1});
    assert(t.query(1).size() == 1 && has(t.query(1), f));
    assert(t.query(0).empty() && t.query(2).empty());

    std::cout << "All tests passed\n";
    return 0;
}
