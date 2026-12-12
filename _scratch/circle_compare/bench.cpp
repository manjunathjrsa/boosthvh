#include <Circle_Turn_Search.hpp>
#include <cstdio>

// Infinite vertical baffles in hull-center space. Reflect y for the second course.
struct Box { float left, right, low, high; };
constexpr Box walls[] = {{90,100,-10000,10},{190,200,-10,10000},{290,300,-10000,10},
    {-10000,300,55,10000},{-10000,300,-10000,-55}};

void sweep(const float* a, const float* b, int mirror, float pad, Adaptive_Circle_Trace& hit)
{
    if (!mirror) return;
    for (auto w : walls)
    {
        float enter = 0, leave = 1, nx = 0, ny = 0;
        auto slab = [&](float p, float d, float lo, float hi, float x, float y)
        {
            lo -= pad; hi += pad;
            if (!d) return p >= lo && p <= hi;
            float t = (lo-p)/d, u = (hi-p)/d;
            if (t > u) { std::swap(t,u); x=-x; y=-y; }
            if (t > enter) { enter=t; nx=-x; ny=-y; }
            leave = std::min(leave,u);
            return enter <= leave;
        };
        if (slab(a[0],b[0]-a[0],w.left,w.right,1,0) &&
            slab(a[1]*mirror,(b[1]-a[1])*mirror,w.low,w.high,0,float(mirror)) && enter < hit.Fraction)
        {
            hit.Fraction=enter; hit.Normal_X=nx; hit.Normal_Y=ny; hit.Solid=enter==0;
        }
    }
}

void run(int speed, int mirror)
{
    Adaptive_Circle_Input in;
    in.Velocity[0]=float(speed); in.Air_Accelerate=1000;
    Circle_Turn_State state;
    int n=0, full=0, traces=0, peak=0, gates=0;
    float clear=0, end=float(speed);
    bool crash=false;
    for (int tick=0; tick<60; ++tick)
    {
        int calls=0;
        auto pick=state.Choose(in,[&](const float* a,const float* b,float,float pad,Adaptive_Circle_Trace& h){
            ++calls; sweep(a,b,mirror,pad,h); return true;
        });
        ++n; traces+=calls; peak=std::max(peak,calls);
        clear+=pick.Path.Clear_Time;
        // Limited can refer to a later candidate, not the selected path.
        full+=pick.Path.Complete && !pick.Path.Blocked && pick.Path.Clear_Time>=.59999f;
        Adaptive_Circle_Accelerate(in,pick.Control,in.Velocity);
        in.Velocity[2]-=4;
        float next[3];
        for(int i=0;i<3;++i) next[i]=in.Origin[i]+in.Velocity[i]*in.Interval;
        in.Velocity[2]-=4;
        Adaptive_Circle_Trace hit;
        sweep(in.Origin,next,mirror,0,hit);
        if(hit.Solid || hit.Fraction<1) { crash=true; break; }
        std::copy_n(next,3,in.Origin);
        if(mirror && gates<3 && next[0]>walls[gates].right) ++gates;
        end=std::hypot(in.Velocity[0],in.Velocity[1]);
    }
    std::printf("%4d %+d %2d/%2d %6.1f %5.1f %3d %d %s %.1f\n",speed,mirror,full,n,clear*1000/n,double(traces)/n,peak,gates,crash?"hit":"ok ",end);
}
int main()
{
    std::puts("u/s dir full/N clear_ms calls peak gates status last_safe_speed");
    for(int v : {395,720,1267,1282}) for(int m : {1,-1,0}) run(v,m);
}
