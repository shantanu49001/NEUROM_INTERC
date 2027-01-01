/* RT-3n: negative control injects a four-channel unrestricted-turn cycle. */
extern void __ESBMC_assert(_Bool, const char *);
int main(void) {
    int e[4][4]={{0}}; int i,j,k;
    e[0][1]=1; e[1][2]=1; e[2][3]=1; e[3][0]=1;
    for(k=0;k<4;k++) for(i=0;i<4;i++) for(j=0;j<4;j++) if(e[i][k]&&e[k][j]) e[i][j]=1;
    __ESBMC_assert(e[0][0] && e[1][1] && e[2][2] && e[3][3], "unrestricted-turn negative control contains a dependency cycle");
    return 0;
}
