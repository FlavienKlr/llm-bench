#include <algorithm>
#include <cassert>
#include <vector>

struct IntervalTree {
    struct Node {
        int lo, hi;
        int maxHi;
        std::vector<int> intervals; // stored as pairs encoded: lo*1000000+hi
        Node* left = nullptr;
        Node* right = nullptr;
        Node(int l, int h) : lo(l), hi(h), maxHi(h) {}
    };

    Node* root = nullptr;
    int size_ = 0;

    static int nodeMaxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }

    void insert(int lo, int hi) {
        root = insert(root, lo, hi);
        ++size_;
    }

    void erase(int lo, int hi) {
        root = erase(root, lo, hi);
        if (root) --size_;
    }

    std::vector<std::pair<int,int>> query(int point) const {
        std::vector<std::pair<int,int>> res;
        query(root, point, res);
        std::sort(res.begin(), res.end());
        res.erase(std::unique(res.begin(), res.end()), res.end());
        return res;
    }

    int size() const { return size_; }

private:
    Node* insert(Node* node, int lo, int hi) {
        if (!node) return new Node(lo, hi);
        if (lo <= node->lo)
            node->left = insert(node->left, lo, hi);
        else
            node->right = insert(node->right, lo, hi);
        if (hi > node->maxHi) node->maxHi = hi;
        node->intervals.push_back(lo * 1000000 + hi);
        return node;
    }

    Node* erase(Node* node, int lo, int hi) {
        if (!node) return nullptr;
        int enc = lo * 1000000 + hi;
        if (lo <= node->lo) {
            if (node->lo == lo && node->hi == hi) {
                auto& v = node->intervals;
                v.erase(std::remove(v.begin(), v.end(), enc), v.end());
                if (!v.empty()) return node;
            } else {
                node->left = erase(node->left, lo, hi);
            }
        }
        if (node->lo <= lo || lo > node->lo) {
            // always try right as well
        }
        node->right = erase(node->right, lo, hi);

        // recompute maxHi
        if (node->intervals.empty() && !node->left && !node->right) {
            delete node;
            return nullptr;
        }
        node->maxHi = node->hi;
        if (node->left) node->maxHi = std::max(node->maxHi, nodeMaxHi(node->left));
        if (node->right) node->maxHi = std::max(node->maxHi, nodeMaxHi(node->right));
        return node;
    }

    void query(Node* node, int point, std::vector<std::pair<int,int>>& res) const {
        if (!node) return;
        if (node->maxHi < point) return;
        for (auto enc : node->intervals) {
            int lo = enc / 1000000, hi = enc % 1000000;
            if (lo <= point && point <= hi)
                res.push_back({lo, hi});
        }
        if (node->left && node->lo <= point)
            query(node->left, point, res);
        if (!node->right || point >= node->lo)
            query(node->right, point, res);
    }

    void clear(Node* n) {
        if (!n) return;
        clear(n->left); clear(n->right);
        delete n;
    }
};

int main() {
    // empty tree
    {
        IntervalTree t;
        assert(t.size() == 0);
        assert(t.query(5).empty());
    }

    // basic overlap
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        assert(t.size() == 3);

        auto r = t.query(5);
        assert(r.size() == 2);
        assert((r[0] == std::make_pair(1,10) && r[1] == std::make_pair(5,15)));

        auto r2 = t.query(25);
        assert(r2.size() == 1);
        assert(r2[0] == std::make_pair(20,30));

        auto r3 = t.query(50);
        assert(r3.empty());
    }

    // touching endpoints (closed intervals)
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(5, 10);
        t.insert(10, 15);
        assert(t.query(5).size() == 2);
        assert(t.query(10).size() == 2);
        assert(t.query(0).empty());
        assert(t.query(16).empty());
    }

    // erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        t.erase(5, 15);
        assert(t.size() == 2);
        auto r = t.query(5);
        assert(r.size() == 1);
        assert(r[0] == std::make_pair(1,10));
    }

    return 0;
}
