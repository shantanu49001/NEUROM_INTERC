#include "tau_table.h"
/* RT-3: C-derived dependency graph for production west-first route choices on 4x4. */
#include "route_select.h"
#define N 4
#define LINKS 48
extern void __ESBMC_assert(_Bool, const char *);
static int link_id(int a,int b) {
    int ax=a%N, ay=a/N, bx=b%N, by=b/N;
    if(bx==ax+1 && by==ay) return (ay*(N-1)+ax)*2;
    if(bx==ax-1 && by==ay) return (ay*(N-1)+bx)*2+1;
    if(by==ay+1 && bx==ax) return 24+(ay*N+ax);
    if(by==ay-1 && bx==ax) return 36+(by*N+ax);
    return -1;
}
int main(void) {
    GlobalConfig c; int reach[LINKS][LINKS]={{0}}; int r,d,p,s,i,j,k;
    config_reset_defaults(&c); c.mesh_w=N; c.mesh_h=N; c.hop_limit=64; c.beta=0.5; c.alpha=1.0;
    for(r=0;r<N*N;r++) for(d=0;d<N*N;d++) if(r!=d) {
        int x=r%N,y=r/N; Router router={0}; router.id=r; router.x=x; router.y=y; tau_table_init(&router.tau_table,&c);
        for(p=0;p<4;p++) {
            int px=x,py=y; if(p==PORT_NORTH)py--; if(p==PORT_SOUTH)py++; if(p==PORT_EAST)px++; if(p==PORT_WEST)px--;
            if(px<0||px>=N||py<0||py>=N) continue;
            int prev=py*N+px, in=link_id(prev,r); if(in<0) continue;
            /* Try deterministic seeds; every selected output is produced by route_select_choose(). */
            for(s=1;s<=32;s++) { QueueItem q={0}; uint32_t seed=(uint32_t)s; q.event.type=EVENT_SPIKE; q.event.dest=d; q.event.hops=0;
                if(route_select_choose(&router,&q,&c,0,&seed) && q.route_target>=0) { int out=link_id(r,q.route_target); if(out>=0) reach[in][out]=1; }
            }
        }
    }
    for(k=0;k<LINKS;k++) for(i=0;i<LINKS;i++) for(j=0;j<LINKS;j++) if(reach[i][k]&&reach[k][j]) reach[i][j]=1;
    for(i=0;i<LINKS;i++) __ESBMC_assert(!reach[i][i], "west-first channel dependency graph is acyclic");
    return 0;
}
