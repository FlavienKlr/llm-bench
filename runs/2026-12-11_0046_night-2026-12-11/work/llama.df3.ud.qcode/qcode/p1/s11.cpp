#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
#include <string>

struct Interval {
    int lo, hi;
    Interval(int l = 0, int h = 0) : lo(l), hi(h) {}
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    friend std::ostream& operator<<(std::ostream& os, const Interval& iv) {
        return os << "[" << iv.lo << "," << iv.hi << "]";
    }
};

class IntervalTree {
    struct Node {
        int maxEnd;
        Interval iv;
        std::vector<std::unique_ptr<Node>> children; // sorted by lo
        explicit Node(const Interval& i) : maxEnd(i.hi), iv(i) {}
    };
    std::vector<std::unique_ptr<Node>> root_children;
    int rootMaxEnd = INT32_MIN;

    static int findChildIdx(const std::vector<std::unique_ptr<Node>>& ch, int lo) {
        // Find first child whose lo >= given lo; but we want the child that
        // could contain lo. We binary search for the rightmost child with iv.lo <= lo.
        // Actually, we want the child where lo falls or the leftmost child that
        // starts after lo (to descend into for insert/erase).
        int sz = (int)ch.size();
        int lo_idx = 0;
        // Standard binary search: find first child with iv.lo > lo, then go to previous
        int l = 0, r = sz;
        while (l < r) {
            int m = l + (r - l) / 2;
            if (ch[m]->iv.lo <= lo) l = m + 1;
            else r = m;
        }
        return std::max(0, l - 1);
    }

    void updateMax(std::vector<std::unique_ptr<Node>>& ch) {
        int mx = INT32_MIN;
        for (auto& c : ch) mx = std::max(mx, c->maxEnd);
        return mx;
    }

    void insertRec(std::vector<std::unique_ptr<Node>>& ch, int& mx, const Interval& iv) {
        int idx = findChildIdx(ch, iv.lo);
        if (idx < (int)ch.size() && iv.lo <= ch[idx]->iv.hi) {
            // Point falls within existing child interval's range; go deeper
            insertRec(ch[idx]->children, ch[idx]->maxEnd, iv);
        } else {
            // Create a new child node
            auto node = std::make_unique<Node>(iv);
            int pos = (int)std::lower_bound(ch.begin(), ch.end(),
                        std::unique_ptr<Node>(new Interval()),
                        [&](const auto& ptr, const auto&) { return ptr->iv.lo < iv.lo; }) - ch.begin();
            // simpler: just find position by lower_bound
            int insertPos = 0;
            for (int i = 0; i < (int)ch.size(); i++) {
                if (ch[i]->iv.lo <= iv.lo) insertPos = i + 1;
                else break;
            }
            ch.insert(ch.begin() + insertPos, std::move(node));
        }
        mx = updateMax(ch);
    }

    bool eraseRec(std::vector<std::unique_ptr<Node>>& ch, int& mx, const Interval& iv) {
        int idx = findChildIdx(ch, iv.lo);
        if (idx < (int)ch.size() && iv.lo <= ch[idx]->iv.hi) {
            auto& child = ch[idx];
            if (child->iv == iv && child->children.empty()) {
                ch.erase(ch.begin() + idx);
                mx = updateMax(ch);
                return true;
            }
            if (eraseRec(child->children, child->maxEnd, iv)) {
                mx = updateMax(ch);
                return true;
            }
            return false;
        }
        return false;
    }

    void queryRec(const std::vector<std::unique_ptr<Node>>& ch, int pt, std::vector<Interval>& res) const {
        for (auto& c : ch) {
            if (c->maxEnd < pt) break;
            if (c->iv.lo <= pt && pt <= c->iv.hi) {
                res.push_back(c->iv);
            }
            queryRec(c->children, pt, res);
        }
    }

public:
    IntervalTree() = default;

    void insert(const Interval& iv) {
        if (root_children.empty()) {
            root_children.push_back(std::make_unique<Node>(iv));
        } else {
            int idx = findChildIdx(root_children, iv.lo);
            if (iv.lo <= root_children[idx]->iv.hi) {
                insertRec(root_children[idx]->children, root_children[idx]->maxEnd, iv);
            } else {
                auto node = std::make_unique<Node>(iv);
                int insertPos = 0;
                for (int i = 0; i < (int)root_children.size(); i++) {
                    if (root_children[i]->iv.lo <= iv.lo) insertPos = i + 1;
                    else break;
                }
                root_children.insert(root_children.begin() + insertPos, std::move(node));
            }
        }
        rootMaxEnd = updateMax(root_children);
    }

    bool erase(const Interval& iv) {
        if (root_children.empty()) return false;
        int idx = findChildIdx(root_children, iv.lo);
        if (iv.lo <= root_children[idx]->iv.hi) {
            auto& child = root_children[idx];
            if (child->iv == iv && child->children.empty()) {
                root_children.erase(root_children.begin() + idx);
                rootMaxEnd = updateMax(root_children);
                return true;
            }
            if (eraseRec(child->children, child->maxEnd, iv)) {
                rootMaxEnd = updateMax(root_children);
                return true;
            }
            return false;
        }
        return false;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        if (rootMaxEnd < pt) return res;
        queryRec(root_children, pt, res);
        std::sort(res.begin(), res.end());
        res.erase(std::unique(res.begin(), res.end()), res.end());
        return res;
    }

    bool empty() const { return root_children.empty(); }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(5).empty());
        assert(!t.erase(Interval(1, 10)));
    }

    // Basic insert and overlap queries
    {
        IntervalTree t;
        t.insert(Interval(1, 5));
        t.insert(Interval(3, 8));
        t.insert(Interval(6, 10));
        t.insert(Interval(2, 3));

        auto r = t.query(4);
        // [1,5] overlaps 4, [3,8] overlaps 4, [2,3] does not (hi=3 >=4? no, 3<4)
        // Actually [2,3]: lo=2<=4? yes, hi=3>=4? no. So not overlapping.
        assert(r.size() == 2);
        assert(r[0] == Interval(1, 5));
        assert(r[1] == Interval(3, 8));

        r = t.query(7);
        // [3,8] overlaps 7, [6,10] overlaps 7
        assert(r.size() == 2);
        assert(r[0] == Interval(3, 8));
        assert(r[1] == Interval(6, 10));

        r = t.query(1);
        // [1,5] overlaps 1, [2,3] overlaps 1? lo=2<=1? no. So only [1,5].
        assert(r.size() == 1);
        assert(r[0] == Interval(1, 5));
    }

    // Touching endpoints (closed intervals): [1,3] and [3,5] both overlap at 3
    {
        IntervalTree t;
        t.insert(Interval(1, 3));
        t.insert(Interval(3, 5));

        auto r = t.query(3);
        assert(r.size() == 2);

        r = t.query(2);
        assert(r.size() == 1);
        assert(r[0] == Interval(1, 3));

        r = t.query(4);
        assert(r.size() == 1);
        assert(r[0] == Interval(3, 5));
    }

    // Erase
    {
        IntervalTree t;
        t.insert(Interval(1, 10));
        t.insert(Interval(3, 8));
        t.insert(Interval(5, 15));

        auto r = t.query(6);
        assert(r.size() == 3); // [1,10],[3,8],[5,15] all overlap 6

        assert(t.erase(Interval(3, 8)));
        r = t.query(6);
        assert(r.size() == 2); // [1,10],[5,15]

        // Erase non-existent
        assert(!t.erase(Interval(3, 8)));

        r = t.query(4);
        // [1,10] overlaps 4, [5,15] lo=5>4 so no
        assert(r.size() == 1);
        assert(r[0] == Interval(1, 10));
    }

    // Erase all, tree becomes empty
    {
        IntervalTree t;
        t.insert(Interval(2, 4));
        assert(!t.empty());
        assert(t.erase(Interval(2, 4)));
        assert(t.empty());
        assert(t.query(3).empty());
    }

    // Many intervals with same lo
    {
        IntervalTree t;
        t.insert(Interval(1, 2));
        t.insert(Interval(1, 4));
        t.insert(Interval(1, 6));

        auto r = t.query(1);
        assert(r.size() == 3);

        r = t.query(5);
        assert(r.size() == 2); // [1,4]? no hi=4<5. [1,6] yes, [1,2] no.
        // Actually [1,4] hi=4, 4<5 so no. Only [1,6].
        // Wait: let me re-check. query(5): intervals with lo<=5<=hi
        // [1,2]: 1<=5 yes, 2>=5 no -> no
        // [1,4]: 1<=5 yes, 4>=5 no -> no
        // [1,6]: 1<=5 yes, 6>=5 yes -> yes
        assert(r.size() == 1);
        assert(r[0] == Interval(1, 6));
    }

    // Overlapping but nested intervals
    {
        IntervalTree t;
        t.insert(Interval(1, 100));
        t.insert(Interval(10, 20));
        t.insert(Interval(15, 25));
        t.insert(Interval(50, 60));

        auto r = t.query(16);
        // [1,100], [10,20], [15,25] all overlap 16
        assert(r.size() == 3);

        r = t.query(55);
        // [1,100], [50,60]
        assert(r.size() == 2);
        assert(r[0] == Interval(1, 100));
        assert(r[1] == Interval(50, 60));

        assert(t.erase(Interval(1, 100)));
        r = t.query(16);
        // [10,20], [15,25]
        assert(r.size() == 2);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
