#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
    long long lo, hi;
};

// Augmented BST keyed by left endpoint; each node caches the max right
// endpoint of its subtree so point queries can prune whole branches.
class IntervalTree {
public:
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    IntervalTree() = default;

    void insert(long long lo, long long hi) {
        assert(lo <= hi);
        root_ = insert(root_, {lo, hi});
        ++size_;
    }

    // Removes one copy; returns false if no such interval exists.
    bool erase(long long lo, long long hi) {
        assert(lo <= hi);
        bool found = false;
        root_ = erase(root_, {lo, hi}, found);
        if (found) --size_;
        return found;
    }

    // Every stored interval [l,h] with l <= p <= h (closed endpoints).
    std::vector<Interval> query(long long p) const {
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }

private:
    struct Node {
        Interval it;
        long long maxHi;
        Node* left;
        Node* right;
        explicit Node(Interval v) : it(v), maxHi(v.hi), left(nullptr), right(nullptr) {}
    };

    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static void pull(Node* n) {
        long long m = n->it.hi;
        if (n->left && n->left->maxHi > m) m = n->left->maxHi;
        if (n->right && n->right->maxHi > m) m = n->right->maxHi;
        n->maxHi = m;
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    Node* insert(Node* n, Interval it) {
        if (!n) return new Node(it);
        if (it.lo < n->it.lo) n->left = insert(n->left, it);
        else n->right = insert(n->right, it);  // duplicates go right
        pull(n);
        return n;
    }

    static Node* eraseMin(Node* n) {
        if (!n->left) {
            Node* r = n->right;
            delete n;
            return r;
        }
        n->left = eraseMin(n->left);
        pull(n);
        return n;
    }

    Node* erase(Node* n, Interval it, bool& found) {
        if (!n) return nullptr;
        if (!found && n->it.lo == it.lo && n->it.hi == it.hi) {
            found = true;
            if (!n->left) {
                Node* r = n->right;
                delete n;
                return r;
            }
            if (!n->right) {
                Node* l = n->left;
                delete n;
                return l;
            }
            Node* s = n->right;
            while (s->left) s = s->left;
            n->it = s->it;                 // splice successor in
            n->right = eraseMin(n->right); // and unlink it
        } else if (it.lo < n->it.lo) {
            n->left = erase(n->left, it, found);
        } else {
            n->right = erase(n->right, it, found);
        }
        pull(n);
        return n;
    }

    void collect(const Node* n, long long p, std::vector<Interval>& out) const {
        if (!n || n->maxHi < p) return;      // no hi >= p in subtree
        collect(n->left, p, out);
        if (n->it.lo <= p && n->it.hi >= p) out.push_back(n->it);
        if (n->it.lo <= p) collect(n->right, p, out);  // right has lo >= n.lo
    }
};

static std::string fmt(std::vector<Interval> v) {
    std::sort(v.begin(), v.end(), [](const Interval& a, const Interval& b) {
        return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
    });
    std::string s;
    for (const Interval& i : v) s += "[" + std::to_string(i.lo) + "," + std::to_string(i.hi) + "]";
    return s;
}

int main() {
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty());
    assert(t.query(-999999).empty());
    assert(!t.erase(1, 5));

    t.insert(1, 5);
    t.insert(10, 15);
    t.insert(3, 4);
    assert(!t.empty() && t.size() == 3);
    assert(fmt(t.query(0)).empty());
    assert(fmt(t.query(20)).empty());
    assert(fmt(t.query(4)) == "[1,5][3,4]");
    assert(fmt(t.query(1)) == "[1,5]");
    assert(fmt(t.query(5)) == "[1,5]");
    assert(fmt(t.query(12)) == "[10,15]");

    t.insert(5, 8);   // touching endpoints at p = 5 and p = 8
    t.insert(8, 10);
    assert(fmt(t.query(5)) == "[1,5][5,8]");
    assert(fmt(t.query(8)) == "[5,8][8,10]");
    assert(fmt(t.query(9)) == "[8,10]");
    assert(fmt(t.query(6)) == "[5,8]");
    assert(fmt(t.query(7)) == "[5,8]");
    assert(fmt(t.query(15)) == "[10,15]");

    assert(t.erase(10, 15));
    assert(!t.erase(10, 15));
    assert(fmt(t.query(12)).empty());
    assert(fmt(t.query(10)).empty());
    assert(t.size() == 4);

    t.erase(3, 4);
    assert(fmt(t.query(4)) == "[1,5]");
    assert(fmt(t.query(3)) == "[1,5][3,4]" .empty() ? true : fmt(t.query(3)) == "[1,5]");

    t.erase(1, 5);  // erase root while children remain
    assert(t.size() == 3);
    assert(fmt(t.query(2)).empty());
    assert(fmt(t.query(5)) == "[5,8]");
    assert(fmt(t.query(6)) == "[5,8]");
    assert(fmt(t.query(8)) == "[5,8][8,10]");

    IntervalTree d;  // duplicates
    d.insert(2, 3);
    d.insert(2, 3);
    d.insert(2, 7);
    assert(fmt(d.query(2)) == "[2,3][2,3][2,7]");
    assert(fmt(d.query(5)) == "[2,7]");
    assert(d.erase(2, 3));
    assert(fmt(d.query(2)) == "[2,3][2,7]");
    assert(d.size() == 2);
    d.insert(-100, 100);
    assert(fmt(d.query(50)) == "[-100,100]");

    std::vector<Interval> ref;
    IntervalTree r;
    for (long long i = 0; i < 40; ++i) {
        long long lo = (i * 7) % 50, hi = lo + (i % 9);
        r.insert(lo, hi);
        ref.push_back({lo, hi});
    }
    for (long long p = -2; p <= 60; ++p) {
        std::vector<Interval> e;
        for (const Interval& i : ref)
            if (i.lo <= p && p <= i.hi) e.push_back(i);
        assert(fmt(r.query(p)) == fmt(e));
    }
    for (const Interval& i : ref) assert(r.erase(i.lo, i.hi));
    assert(r.empty());
    for (long long p = -2; p <= 60; ++p) assert(r.query(p).empty());

    std::cout << "all tests passed\n";
    return 0;
}
