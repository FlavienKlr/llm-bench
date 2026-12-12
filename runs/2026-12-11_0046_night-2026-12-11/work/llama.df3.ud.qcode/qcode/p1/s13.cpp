#include <vector>
#include <algorithm>
#include <cassert>

struct Interval {
    long lo, hi;
};

class IntervalTree {
    struct Node {
        long center;
        long lo;
        std::vector<Node*> children;
        std::vector<std::pair<std::pair<long,long>, int>> intervals;
        std::vector<long> lefts, rights;
    };

    Node* root_;
    int sz_;

    void split(Node* nd) {
        int n = (int)nd->intervals.size();
        nd->children.resize(2);
        for (int i = 0; i < 2; i++) nd->children[i] = new Node();
        long c = nd->center;
        for (int i = 0; i < n; i++) {
            auto& [p, id] = nd->intervals[i];
            long a = p.first, b = p.second;
            if (a == b && a == c) {
                nd->children[0]->intervals.push_back({p, id});
            } else if (b < c) {
                nd->children[0]->intervals.push_back({p, id});
            } else if (a > c) {
                nd->children[1]->intervals.push_back({p, id});
            } else {
                nd->children[0]->intervals.push_back({{a, c}, id});
                nd->children[1]->intervals.push_back({{c, b}, id});
            }
        }
        for (int i = 0; i < 2; i++) {
            auto& ch = *nd->children[i];
            if (!ch.intervals.empty()) {
                std::vector<long> loS, hiS, idx(ch.intervals.size());
                for (size_t j = 0; j < ch.intervals.size(); j++) idx[j] = (long)j;
                std::sort(idx.begin(), idx.end(), [&](long a, long b) {
                    return ch.intervals[a].first.first < ch.intervals[b].first.first;
                });
                ch.lo.resize(idx.size());
                ch.rights.resize(idx.size());
                std::vector<std::pair<std::pair<long,long>,int>> tmp(idx.size());
                for (size_t j = 0; j < idx.size(); j++) {
                    ch.lo[j] = ch.intervals[idx[j]].first.first;
                    ch.rights[j] = ch.intervals[idx[j]].first.second;
                    tmp[j] = ch.intervals[idx[j]];
                }
                ch.intervals = std::move(tmp);
                loS = ch.lo;
                hiS = ch.rights;
            }
            split(ch);
        }
        delete nd;
        nd = nullptr;
    }

    static long findCenter(Node* nd) {
        int n = nd->intervals.size();
        if (n == 1) return nd->intervals[0].first.first;
        std::vector<long> evts;
        evts.reserve(n * 2);
        for (auto& [p, id] : nd->intervals) {
            evts.push_back(p.first);
            evts.push_back(p.second + 1);
        }
        std::sort(evts.begin(), evts.end());
        int cnt = 0;
        for (int i = 0; i < (int)evts.size(); i++) {
            if (i == 0 || evts[i] != evts[i-1]) cnt = 1;
            else cnt++;
            if (cnt * 2 > n) return evts[i];
        }
        return evts.back();
    }

    Node* insertInto(Node* nd, long lo, long hi, int id) {
        if (!nd->children.empty()) {
            int i = (lo > nd->center) ? 1 : 0;
            nd->children[i] = insertInto(nd->children[i], lo, hi, id);
            return nd;
        }
        nd->intervals.push_back({{lo, hi}, id});
        nd->center = findCenter(nd);
        int n = (int)nd->intervals.size();
        nd->lo.resize(n);
        nd->rights.resize(n);
        for (int j = 0; j < n; j++) {
            nd->lo[j] = nd->intervals[j].first.first;
            nd->rights[j] = nd->intervals[j].first.second;
        }
        split(nd);
        return nd->children[0] ? nd->children[0] : nd->children[1];
    }

    void removeAt(Node* nd, int id) {
        if (!nd->children.empty()) return;
        for (int j = 0; j < (int)nd->intervals.size(); j++) {
            if (nd->intervals[j].second == id) {
                nd->intervals.erase(nd->intervals.begin() + j);
                nd->lo.erase(nd->lo.begin() + j);
                nd->rights.erase(nd->rights.begin() + j);
                return;
            }
        }
    }

    bool eraseRec(Node* nd, int id) {
        if (nd->children.empty()) {
            removeAt(nd, id);
            return nd->intervals.empty();
        }
        for (int i = 0; i < 2; i++) {
            if (eraseRec(nd->children[i], id)) {
                delete nd->children[i];
                nd->children[i] = nullptr;
            }
        }
        int live = 0;
        if (nd->children[0]) live++;
        if (nd->children[1]) live++;
        if (live == 1) {
            Node* surv = nd->children[0] ? nd->children[0] : nd->children[1];
            Node* result = new Node();
            result->center = surv->center;
            result->children = std::move(surv->children);
            result->intervals = std::move(surv->intervals);
            result->lo = std::move(surv->lo);
            result->rights = std::move(surv->rights);
            delete surv;
            return eraseRec(result, id);
        }
        return false;
    }

    void queryRec(Node* nd, long pt, std::vector<int>& res) const {
        if (nd->children.empty()) {
            for (int j = 0; j < (int)nd->intervals.size(); j++) {
                if (nd->lo[j] <= pt && nd->rights[j] >= pt)
                    res.push_back(nd->intervals[j].second);
            }
            return;
        }
        int i = (pt > nd->center) ? 1 : 0;
        if (nd->children[i]) queryRec(nd->children[i], pt, res);
        if ((i == 1 && pt <= nd->center) || (i == 0 && pt >= nd->center)) {
            auto* other = nd->children[1 - i];
            if (other) {
                for (int j = 0; j < (int)other->intervals.size(); j++) {
                    if (other->lo[j] <= pt && other->rights[j] >= pt)
                        res.push_back(other->intervals[j].second);
                }
            }
        }
    }

    void destroy(Node* nd) {
        if (!nd) return;
        for (auto* c : nd->children) destroy(c);
        delete nd;
    }

public:
    IntervalTree() {
        root_ = new Node();
        root_->center = 0;
        sz_ = 0;
    }
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(long lo, long hi, int id = -1) {
        if (id == -1) id = sz_++;
        else sz_ = std::max(sz_, id + 1);
        Node* c0 = insertInto(root_, lo, hi, id);
        root_ = c0;
    }

    bool erase(int id) {
        if (!root_ || !root_->children.empty() == false && root_->intervals.empty()) {
            for (auto& [p, pid] : root_->intervals) if (pid == id) return false;
        }
        bool removed = eraseRec(root_, id);
        if (removed) {
            root_->children.clear();
        }
        return true;
    }

    std::vector<int> query(long pt) const {
        std::vector<int> res;
        if (!root_) return res;
        if (root_->children.empty()) {
            for (int j = 0; j < (int)root_->intervals.size(); j++) {
                if (root_->lo[j] <= pt && root_->rights[j] >= pt)
                    res.push_back(root_->intervals[j].second);
            }
        } else {
            queryRec(root_, pt, res);
        }
        std::sort(res.begin(), res.end());
        return res;
    }

    bool empty() const { return !root_ || (root_->children.empty() && root_->intervals.empty()); }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.query(0).empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert(1, 10, 0);
        t.insert(5, 15, 1);
        t.insert(20, 30, 2);
        t.insert(12, 25, 3);
        auto r = t.query(5);
        assert((r == std::vector<int>({0, 1})));
        r = t.query(15);
        assert((r == std::vector<int>({1, 2, 3})));
        r = t.query(25);
        assert((r == std::vector<int>({2, 3})));
        r = t.query(0);
        assert(r.empty());
        r = t.query(35);
        assert(r.empty());
        r = t.query(10);
        assert((r == std::vector<int>({0, 1})));
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert(1, 5, 0);
        t.insert(5, 10, 1);
        t.insert(10, 15, 2);
        auto r = t.query(5);
        assert((r == std::vector<int>({0, 1})));
        r = t.query(10);
        assert((r == std::vector<int>({1, 2})));
        r = t.query(1);
        assert((r == std::vector<int>({0})));
        r = t.query(15);
        assert((r == std::vector<int>({2})));
        r = t.query(0);
        assert(r.empty());
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 10, 0);
        t.insert(5, 15, 1);
        t.insert(12, 20, 2);
        auto r = t.query(7);
        assert((r == std::vector<int>({0, 1})));
        t.erase(0);
        r = t.query(7);
        assert((r == std::vector<int>({1})));
        r = t.query(15);
        assert((r == std::vector<int>({1, 2})));
        t.erase(1);
        t.erase(2);
        assert(t.query(7).empty());
        assert(t.query(15).empty());
    }

    // Single point intervals
    {
        IntervalTree t;
        t.insert(5, 5, 0);
        t.insert(5, 10, 1);
        t.insert(3, 5, 2);
        auto r = t.query(5);
        assert((r == std::vector<int>({0, 1, 2})));
        r = t.query(6);
        assert((r == std::vector<int>({1})));
        r = t.query(4);
        assert((r == std::vector<int>({2})));
    }

    // Many intervals
    {
        IntervalTree t;
        for (int i = 0; i < 50; i++) {
            t.insert(i * 2, i * 2 + 5, i);
        }
        auto r = t.query(10);
        // intervals [0,5],[2,7],[4,9],[6,11],[8,13],[10,15] overlap with 10
        for (int id : {3, 4, 5}) {
            assert(std::find(r.begin(), r.end(), id) != r.end());
        }
        // [0,5] does not overlap 10
        assert(std::find(r.begin(), r.end(), 0) == r.end());
        assert(!t.empty());
    }

    return 0;
}
