#include <algorithm>
#include <cassert>
#include <vector>
#include <string>

class IntervalTree {
    struct Node { int lo, hi; int max_hi; Node *l, *r; };
    Node* pool[200000]; int pn;
    Node* nn(int lo, int hi) { Node* n = &pool[pn++]; n->lo=lo; n->hi=hi; n->max_hi=hi; n->l=n->r=nullptr; return n; }
    void pull(Node* n) { if(n->l) n->max_hi=std::max({n->max_hi,n->l->max_hi,n->r?n->r->max_hi:0}); }
    Node* build(std::vector<std::pair<int,int>>& v, int s, int e) {
        if(s>e) return nullptr;
        int m=(s+e)/2; Node* n=nn(v[m].first,v[m].second);
        if(v[m].first>v[s].first) std::sort(v.begin()+s,v.begin()+m,[](auto&a,auto&b){return a.first<b.first;});
        n->l=build(v,s,m-1); n->r=build(v,m+1,e); pull(n); return n;
    }
    Node* build(std::vector<std::pair<int,int>> v) { if(v.empty()) return nullptr; pn=0; return build(v,0,v.size()-1); }
    Node* dup(Node* t) {
        if(!t) return nullptr; pool[pn++]=Node{t->lo,t->hi,t->max_hi,nullptr,nullptr};
        Node* n=&pool[pn-1]; n->l=dup(t->l); n->r=dup(t->r); return n;
    }
    void insert(Node*& t, int lo, int hi) {
        if(!t){t=nn(lo,hi);return;}
        int m=(t->lo+t->hi)/2;
        if(lo<=m){insert(t->l,lo,hi); t->max_hi=std::max(t->max_hi,hi);}
        else insert(t->r,lo,hi);
    }
    void q(Node* t, int p, std::vector<std::pair<int,int>>& r) const {
        if(!t||t->max_hi<p) return;
        if(t->l) q(t->l,p,r);
        if(t->lo<=p&&p<=t->hi) r.push_back({t->lo,t->hi});
        if(t->r) q(t->r,p,r);
    }
public:
    Node* root;
    IntervalTree(std::vector<std::pair<int,int>> v) : root(build(std::move(v))) {}
    void insert(int lo, int hi) { insert(root,lo,hi); }
    bool erase(int lo, int hi) {
        int cnt=pn; pn=0; Node* nr=dup(root); bool done=false;
        std::function<void(Node*)> del=[&](Node* t){
            if(!t||done) return;
            if(!t->l&&t->lo==lo&&t->hi==hi){done=true;return;}
            int m=(t->lo+t->hi)/2;
            if(m>=lo){int sz=pn; del(t->l); if(pn==sz)return; t->l=nullptr; if(t->r){t->max_hi=t->hi; for(Node*x=t->r;x;x=x->l)t->max_hi=std::max(t->max_hi,x->max_hi);} return;}
            del(t->r); if(pn!=cnt) root=nr;
        };
        del(nr);
        if(!done) return false;
        root=nr; if(!root) return true;
        std::function<void(Node*,int,int)> fix=[&](Node* t,int lo,int hi){
            if(!t) return;
            if(t->lo==lo&&t->hi==hi&&(!t->l&&!t->r)){done=false;return;}
            int m=(t->lo+t->hi)/2;
            if(m>=lo) fix(t->l,lo,hi); else fix(t->r,lo,hi);
            t->max_hi=t->hi;
            if(t->l) t->max_hi=std::max(t->max_hi,t->l->max_hi);
            if(t->r) t->max_hi=std::max(t->max_hi,t->r->max_hi);
        };
        fix(root,lo,hi);
        if(!done){std::function<bool(Node*,int,int)> find=[&](Node* t,int lo,int hi)->bool{
            if(!t) return false; if(!t->l&&t->lo==lo&&t->hi==hi) return true;
            int m=(t->lo+t->hi)/2; if(m>=lo) return find(t->l,lo,hi); return find(t->r,lo,hi);
        }; if(!find(root,lo,hi)) return false;}
        return true;
    }
    std::vector<std::pair<int,int>> query(int p) const { std::vector<std::pair<int,int>> r; q(root,p,r); return r; }
};

int main() {
    {
        IntervalTree t({{1,5},{3,7},{8,10},{12,15}});
        assert(t.query(4).size()==2);
        assert(t.query(1)==std::vector<std::pair<int,int>>{{1,5}});
        assert(t.query(10)==std::vector<std::pair<int,int>>{{8,10}});
        assert(t.query(6).size()==1);
    }
    {
        IntervalTree t({{1,3},{3,5},{5,8}});
        assert(t.query(3).size()==2);
        assert(t.query(5).size()==2);
    }
    {
        IntervalTree t({{1,5},{2,4},{6,8}});
        t.insert(3,9);
        assert(t.query(4).size()==3);
        assert(t.query(7).size()==2);
    }
    {
        IntervalTree t({{1,5},{3,7},{8,10},{12,15}});
        t.erase(3,7);
        assert(t.query(4).size()==1);
        assert(t.query(7).size()==0);
        assert(t.query(10).size()==1);
        t.erase(8,10);
        assert(t.query(9).size()==0);
        t.erase(1,5);
        assert(t.query(1).size()==0);
        assert(t.query(4).size()==0);
    }
    {
        IntervalTree t({});
        assert(t.root==nullptr);
        assert(t.query(0).size()==0);
        t.insert(5,10);
        assert(t.query(5).size()==1);
        assert(t.query(10).size()==1);
        assert(t.query(15).size()==0);
    }
    {
        IntervalTree t({{1,3},{5,7},{9,11}});
        t.erase(2,4);
        assert(t.query(2).size()==1);
        t.insert(2,4);
        assert(t.query(2).size()==2);
        assert(t.query(6).size()==1);
    }
    assert(true);
    return 0;
}
