// Static soil and seed acceptance are shared only after matching the
// complete Cartesian cell and botanical layer. Site contains no wind,
// projected distances, illumination or observer-dependent information.
// Retain the view's small moving strip for the repeated-frame path.
struct Seedbeds {
    struct Place {
        int x=0,y=0,z=0,layer=-1;
        Root site;
        bool at(const int* p,int kind)const{
            return layer==kind&&x==p[0]&&y==p[1]&&z==p[2];
        }
    };
    struct Pair {Place a,b;};
    struct Page {std::mutex guard;std::unique_ptr<Pair[]> sites;};
    static Root get(const int* p,const double* dir,int layer,float survival,uint32_t h){
        // Two ways per bucket. The final generator state supplies the
        // hash only. A neighbouring cell must still match all four keys.
        static Page pages[1024];
        auto& page=pages[h&1023u];
        std::unique_lock<std::mutex> hold(page.guard);
        if(!page.sites)page.sites=std::make_unique<Pair[]>(64);
        auto& pair=page.sites[(h>>10)&63u];
        if(pair.a.at(p,layer))return pair.a.site;
        if(pair.b.at(p,layer))return pair.b.site;
        // The site follows from its own cell alone. Work it out while
        // others read this page; two who meet here find the same.
        hold.unlock();
        Root r;
        seedbed(r,dir,layer,survival,Dice{h});
        hold.lock();
        if(pair.a.at(p,layer)||pair.b.at(p,layer))return r;
        pair.b=pair.a;
        pair.a={p[0],p[1],p[2],layer,r};
        return r;
    }
};
