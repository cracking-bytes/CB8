// Small software renderer for the articulated walking pose. Coordinates are
// in sprite pixels. Draw far limbs first, then the torso and near limbs.
#include <math.h>
typedef unsigned char Frame[H][W][4];
static Frame walking;

static void oval(float cx,float cy,float rx,float ry,float light,int glow){
    for(int j=limit(cy-ry,H);j<=cy+ry && j<H;j++)
    for(int i=limit(cx-rx,W);i<=cx+rx && i<W;i++){
        float u=(i-cx)/rx,v=(j-cy)/ry,r=u*u+v*v;
        if(r>1)continue;
        float shade=light*(.38f+.53f*sqrtf(1-r)+.21f*u-.15f*v);
        unsigned char *p=walking[j][i];
        p[0]=glow?76:31*shade;
        p[1]=glow?248:104*shade;
        p[2]=glow?255:111*shade;
        p[3]=255;
    }
}
static void limb(float x0,float y0,float x1,float y1,float x2,float y2,float size,float light){
    // Sweep a tapered limb along a quadratic curve through the joint.
    for(int k=0;k<=24;k++){
        float t=k/24.f,s=1-t;
        float a=s*s*x0+2*t*s*x1+t*t*x2,b=s*s*y0+2*t*s*y1+t*t*y2;
        float radius=size*(1-.56f*t);
        oval(a,b,radius,radius,light,0);
    }
    float a=.04f*x0+.32f*x1+.64f*x2,b=.04f*y0+.32f*y1+.64f*y2;
    oval(a,b,size*.54f,.88f,1,1);
}
static void walk_frame(int phase,int running){
    memset(walking,0,sizeof walking);
    // The planted foot moves back four pixels per tick, cancelling travel.
    static const int stride[]={-8,-4,0,4,8,5,0,-5};
    static const int lift[]={0,0,0,0,0,4,7,4};
    int bob=phase%4==2?2:phase%4==0?0:1;
    int hip=39+(running?3:0),top=55-bob;
    for(int near=0;near<=1;near++){
        int k=(phase+near*4)%8;
        float swing=stride[k]*(running?1.42f:1.f);
        float raised=lift[k]*(running?1.42f:1.f);
        float side=near?1:-1,light=near?1.15f:.65f;
        if(near){
            oval(hip-2,top+11,10,16,1,0);
            oval(hip,top+16,12,12,1.12f,0);
            // Chest light
            oval(hip-7,top+6,2.6f,3,1,1);
            oval(hip-7,top+6,1.5f,2,.8f,0);
            oval(hip-7,top+4,1,2,1,1);
        }
        float leg=hip+side*1.5f;
        limb(leg,top+21,leg+swing*.5f-2-raised,84-raised,
             leg+swing,90-raised,6,light);
        float shoulder=hip-2+side*5;
        limb(shoulder,top+3,shoulder+side*5-swing*.4f,top+15,
             shoulder-swing*1.55f+side*3,top+19-fabsf(swing)*.65f,4.7f,light);
    }
    // Reuse the original fur and antenna at native resolution.
    for(int j=0;j<57;j++)for(int i=0;i<W;i++){
        const unsigned char *p=rgba+4*(j*W+i);
        if(p[3]<115 || (j>34 && p[2]>p[0]))continue;
        int u=i-(running?3:0),v=j+1-bob;
        if(u>=0 && v>=0)memcpy(walking[v][u],p,4);
    }
}
