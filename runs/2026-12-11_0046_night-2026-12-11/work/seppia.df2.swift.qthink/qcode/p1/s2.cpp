#include <algorithm>
#include <cassert>
#include <iostream>
#include <limits>
#include <random>
#include <vector>

struct Interval {
    int low = 0, high = 0;
    Interval() = default;
    Interval(int l, int h) : low(l), high(h) {}
    bool contains(int p) const { return low <= p && p <= high; }
    bool overlaps(const Interval& o) const { return low <= o.high && o.low <= high; }
};

inline bool operator<(const Interval& a, const Interval& b) {
    return a.low != b.low ? a.low < b.low : a.high < b.high;
}

// Augmented BST interval tree: each node stores the max high in its subtree.
class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { clear(); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insert(root_, iv); }

    bool erase(const Interval& iv) {
        if (find(root_, iv) == nullptr) return false;
        root_ = eraseNode(root_, iv);
        --size_;
        return true;
    }

    // All stored intervals [l,h] with l <= p <= h (touching endpoints count).
    void query(int p, std::vector<Interval>& out) const { collect(root_, p, out); }

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    void clear() { destroy(root_); root_ = nullptr; size_ = 0; }

private:
    struct Node {
        Interval iv;
        int maxEnd, cnt;
        Node* left = nullptr;
        Node* right = nullptr;
        explicit Node(const Interval& i) : iv(i), maxEnd(i.high), cnt(1) {}
    };
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static int cnt(Node* n) { return n ? n->cnt : 0; }
    static int maxEnd(Node* n) { return n ? n->maxEnd : std::numeric_limits<int>::min(); }
    static void refresh(Node* n) {
        n->cnt = 1 + cnt(n->left) + cnt(n->right);
        n->maxEnd = std::max(n->iv.high, std::max(maxEnd(n->left), maxEnd(n->right)));
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
    Node* insert(Node* n, const Interval& iv) {
        if (!n) { ++size_; return new Node(iv); }
        if (iv < n->iv) n->left = insert(n->left, iv);
        else n->right = insert(n->right, iv);  // equal keys descend right (duplicates ok)
        refresh(n);
        return n;
    }
    Node* find(Node* n, const Interval& iv) const {
        while (n) {
            if (iv < n->iv) n = n->left;
            else if (n->iv < iv) n = n->right;
            else return n;
        }
        return nullptr;
    }
    Node* eraseNode(Node* n, const Interval& iv) {  // n is known to hold iv
        if (iv < n->iv) n->left = eraseNode(n->left, iv);
        else if (n->iv < iv) n->right = eraseNode(n->right, iv);
        else if (!n->left) { Node* r = n->right; delete n; return r; }
        else if (!n->right) { Node* l = n->left; delete n; return l; }
        else {
            Node* s = n->right;
            while (s->left) s = s->left;
            n->iv = s->iv;
            n->right = eraseNode(n->right, s->iv);
        }
        refresh(n);
        return n;
    }
    void collect(Node* n, int p, std::vector<Interval>& out) const {
        if (!n || n->maxEnd < p) return;
        if (n->iv.contains(p)) out.push_back(n->iv);
        collect(n->left, p, out);
        if (n->iv.low <= p) collect(n->right, p, out);  // right keys all exceed n->low
    }
};

static std::vector<Interval> at(const IntervalTree& t, int p) {
    std::vector<Interval> out;
    t.query(p, out);
    std::sort(out.begin(), out.end());
    return out;
}

int main() {
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(at(t, 0).empty() && at(t, -7).empty());
    assert(!t.erase(Interval(1, 2)));

    t.insert(Interval(1, 3));
    t.insert(Interval(2, 6));
    t.insert(Interval(8, 10));
    t.insert(Interval(15, 18));
    assert(t.size() == 4);
    assert((at(t, 4) == std::vector<Interval>{Interval(2, 6)}));
    assert((at(t, 1) == std::vector<Interval>{Interval(1, 3)}));
    assert((at(t, 9) == std::vector<Interval>{Interval(8, 10)}));
    assert(at(t, 7).empty() && at(t, 0).empty() && at(t, 19).empty());

    IntervalTree touch;  // touching endpoints are inclusive overlaps
    touch.insert(Interval(1, 3));
    touch.insert(Interval(3, 5));
    touch.insert(Interval(5, 9));
    touch.insert(Interval(7, 7));
    assert((at(touch, 3) == std::vector<Interval>{Interval(1, 3), Interval(3, 5)}));
    assert((at(touch, 5) == std::vector<Interval>{Interval(3, 5), Interval(5, 9)}));
    assert((at(touch, 7) == std::vector<Interval>{Interval(5, 9), Interval(7, 7)}));
    assert(at(touch, 4).empty() && at(touch, 10).empty());

    assert(touch.erase(Interval(3, 5)));
    assert((at(touch, 3) == std::vector<Interval>{Interval(1, 3)}));
    assert(!touch.erase(Interval(3, 5)));
    assert(touch.erase(Interval(1, 3)) && touch.erase(Interval(5, 9)));
    assert(at(touch, 3).empty() && at(touch, 7) .empty());
    assert(touch.erase(Interval(7, 7)) && touch.empty());

    IntervalTree dup;  // duplicate intervals
    dup.insert(Interval(2, 4));
    dup.insert(Interval(2, 4));
    assert(dup.size() == 2 && at(dup, 2).size() == 2 && at(dup, 4).size() == 2);
    assert(dup.erase(Interval(2, 4)) && dup.size() == 1 && at(dup, 3).size() == 1);

    std::mt19937 rng(1234);
    IntervalTree tree;
    std::vector<Interval> ref;
    for (int i = 0; i < 300; ++i) {
        int lo = static_cast<int>(rng() % 50);
        ref.emplace_back(lo, lo + static_cast<int>(rng() % 8));
        tree.insert(ref.back());
    }
    assert(tree.size() == ref.size());
    auto check = [&]() {
        for (int p = -2; p <= 60; ++p) {
            std::vector<Interval> want;
            for (const auto& iv : ref) if (iv.contains(p)) want.push_back(iv);
            std::sort(want.begin(), want.end());
            assert(at(tree, p) == want);
        }
    };
    check();
    for (int i = 0; i < 150; ++i) {
        Interval iv = ref[rng() % ref.size()];
        assert(tree.erase(iv));
        ref.erase(std::find(ref.begin(), ref.end(), iv));
    }
    assert(tree.size() == ref.size());
    check();
    tree.clear();
    assert(tree.empty() && at(tree, 5).empty());
    std::cout << "all tests passed\n";
}
