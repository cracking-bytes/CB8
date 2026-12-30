// Software rasterizer. World coordinates are desktop pixels, with 44 pixels
// of headroom for the parachute. Resolve four samples per output pixel.
#include <math.h>
#define PI 3.14159265f
#ifdef CB8_EXPORT
enum { SCALE=4, TEXTURE=3 };
#else
enum { SCALE=2, TEXTURE=1 };
#endif
enum { EXTRA=44, PW=W*SCALE, PH=(H+EXTRA)*SCALE };
typedef struct { float x,y; } Point;
typedef unsigned Color;
static Color buffer[PH][PW];
static const unsigned char fur[]={
#ifdef CB8_EXPORT
#include "build/fur-hd.h"
#else
#include "fur.h"
#endif
};
_Static_assert(sizeof fur == 128*108*3*TEXTURE*TEXTURE,"unexpected fur texture size");
static float clamp(float a,float lo,float hi){return a<lo?lo:a>hi?hi:a;}
static float unit(float a){return clamp(a,0,1);}
static float ease(float a){a=unit(a);return a*a*(3-2*a);}
static float mix(float a,float b,float t){return a+(b-a)*t;}
static Point pt(float a,float b){return (Point){a,b};}
static Point offset(Point p,float a,float b){return pt(p.x+a,p.y+b);}
static Point between(Point p,Point q,float t){return pt(mix(p.x,q.x,t),mix(p.y,q.y,t));}
static Color rgb(float r,float g,float b){
    return ((unsigned)clamp(r,0,255)<<16)|((unsigned)clamp(g,0,255)<<8)|(unsigned)clamp(b,0,255);
}
static Color shade(Color c,float k){return rgb((c>>16)*k,((c>>8)&255)*k,(c&255)*k);}
static int ix(float n){return limit(floorf(n*SCALE),PW-1);}
static int iy(float n){return limit(floorf((n+EXTRA)*SCALE),PH-1);}
static float px(int i){return (i+.5f)/SCALE;}
static float py(int j){return px(j)-EXTRA;}
static void egg(Point p,float rx,float ry,Color color,int glossy){
    if(rx<=0 || ry<=0)return;
    int ax=ix(p.x-rx),bx=ix(p.x+rx),ay=iy(p.y-ry),by=iy(p.y+ry);
    for(int j=ay;j<=by;j++)for(int i=ax;i<=bx;i++){
        float u=(px(i)-p.x)/rx,v=(py(j)-p.y)/ry,r=1-u*u-v*v;
        if(r<0)continue;
        float light=.5f+.56f*sqrtf(r)-.23f*u-.22f*v;
        buffer[j][i]=glossy?shade(color,light):color;
    }
}
// Tapered segments with continuous lighting across the shaft and rounded tips.
static void bar(Point p,Point q,float a,float b,Color color,int glossy){
    float vx=q.x-p.x,vy=q.y-p.y,inv=1/(vx*vx+vy*vy+.0001f);
    int ax=ix(fminf(p.x-a,q.x-b)),bx=ix(fmaxf(p.x+a,q.x+b));
    int ay=iy(fminf(p.y-a,q.y-b)),by=iy(fmaxf(p.y+a,q.y+b));
    for(int j=ay;j<=by;j++)for(int i=ax;i<=bx;i++){
        float u=px(i)-p.x,v=py(j)-p.y,t=unit((u*vx+v*vy)*inv);
        float nx=u-vx*t,ny=v-vy*t,r=mix(a,b,t),z=r*r-nx*nx-ny*ny;
        if(z<0 || r<=0)continue;
        float light=.5f+(.54f*sqrtf(z)-.24f*nx-.16f*ny)/r;
        buffer[j][i]=glossy?shade(color,light):color;
    }
}
static void line(Point p,Point q,float width,Color color){bar(p,q,width,width,color,0);}
// A single tapered curve for the whole limb. Pick the nearest section before
// shading so the elbow and knee do not have a seam between two end caps.
static void limb(Point rootp,Point joint,Point tip,float radius,Color color,Color led){
    enum { N=5 };
    Point path[N+1],delta[N];
    float inv[N],lo=rootp.x,hi=lo,up=rootp.y,down=up;
    for(int k=0;k<=N;k++){
        float t=(float)k/N;
        Point p=between(between(rootp,joint,t),between(joint,tip,t),t);
        path[k]=p;
        lo=fminf(lo,p.x);hi=fmaxf(hi,p.x);up=fminf(up,p.y);down=fmaxf(down,p.y);
        if(k){
            Point v=offset(p,-path[k-1].x,-path[k-1].y);
            delta[k-1]=v;inv[k-1]=1/(.0001f+v.x*v.x+v.y*v.y);
        }
    }
    int ax=ix(lo-radius),bx=ix(hi+radius),ay=iy(up-radius),by=iy(down+radius);
    for(int j=ay;j<=by;j++)for(int i=ax;i<=bx;i++){
        float best=radius*radius,u=0,v=0,t=0;
        for(int k=0;k<N;k++){
            float a=px(i)-path[k].x,b=py(j)-path[k].y;
            Point d=delta[k];
            float f=unit((a*d.x+b*d.y)*inv[k]);
            a-=f*d.x;b-=f*d.y;
            float dist=a*a+b*b;
            if(dist<best){u=a;v=b;best=dist;t=(k+f)/N;}
        }
        float r=radius*(1-t*(.33f+.24f*t));
        if(best>=r*r)continue;
        float z=sqrtf(r*r-best)/r;
        float l=.43f+.63f*z-.27f*u/r-.14f*v/r;
        // Sweep the light ring around the surface rather than painting a line.
        float band=fabsf(t-.80f+.045f*z);
        Color c=band<.044f?shade(led,.78f+.26f*z):
                shade(color,l*(band<.082f?.68f:1));
        buffer[j][i]=c;
    }
}
static void power_icon(Point p,float r,Color led){
    egg(p,r,r,0x122d3a,1);
    for(int k=0;k<16;k++){
        float a=.63f+k*.335f;
        egg(offset(p,sinf(a)*r*.63f,-cosf(a)*r*.63f),.52f,.52f,led,0);
    }
    line(offset(p,0,-r*.8f),offset(p,0,-.14f*r),.55f,led);
}
static Point rotated(Point p,float u,float v,float c,float s){
    return offset(p,c*u-s*v,s*u+c*v);
}
static Color tint(Color a,Color b,float amount){
    return rgb(mix(a>>16,b>>16,amount),mix((a>>8)&255,(b>>8)&255,amount),
               mix(a&255,b&255,amount));
}
// Upper and lower lids travel over a fixed glossy eyeball. Highlights and
// pupil stay round as the lids cover them.
static void eye(Point p,float width,float open,float tilt,float glance,float fear,float joy){
    if(width<.7f)return;
    float r=width*(1+fear*.12f),h=4.7f+fear*.75f;
    int ax=ix(p.x-r-3),bx=ix(p.x+r+3),ay=iy(p.y-h-3),by=iy(p.y+h+3);
    float c=cosf(tilt),s=sinf(tilt);
    for(int j=ay;j<=by;j++)for(int i=ax;i<=bx;i++){
        float a=px(i)-p.x,b=py(j)-p.y,u=(c*a+s*b)/r,v=(-s*a+c*b)/h;
        float d=u*u+v*v;
        float curve=(.22f-.54f*joy)*(1-u*u);
        float arc=sqrtf(unit(1-u*u));
        float lid=mix(curve,-arc,open),lower=mix(curve,arc,open);
        Color *dst=&buffer[j][i];
        if(!*dst)continue;
        if(d<2.2f)*dst=shade(*dst,1-.38f*open*ease((2.2f-d)*.85f));
        if(fabsf(u)<1.03f && fabsf(v-lid)<.11f && (d<1.14f || open<.18f)){
            *dst=0x37221e;continue;
        }
        if(d>1.06f || v<lid || v>lower)continue;
        float z=sqrtf(unit(1-d));
        float dist=(u-glance*.13f)*(u-glance*.13f)+v*v;
        float rim=unit((dist-.4f)*2)*z;
        float sky=unit(-v-.12f)*z;
        Color iris=rgb(9+44*rim+58*sky,12+35*rim+70*sky,18+16*rim+80*sky);
        if(d>.9f)iris=tint(iris,0x36211b,.66f);
        float spec=(u+.30f)*(u+.30f)+(v+.41f)*(v+.41f);
        float pin=(u-.36f)*(u-.36f)+(v+.18f)*(v+.18f);
        iris=tint(iris,0xefffff,unit((.086f-spec)*24));
        iris=tint(iris,0xffffff,unit((.022f-pin)*85));
        if(v>.38f)iris=tint(iris,0x87dded,.36f*ease(1-fabsf(d-.65f)*6));
        *dst=iris;
    }
}
static void face(Point skull,float yaw,float roll,float pitch,float blink,float smile,
                 float fear,float antenna,Color led,float blush,float wink,float yawn){
    float c=cosf(roll),s=sinf(roll);
    Point top=rotated(skull,0,-16,c,s);
    Point bead=offset(top,4+antenna+roll*7,-12+fabsf(antenna)*.21f);
    bead.y=fmaxf(3.7f,bead.y);
    Point bend=between(top,bead,.52f);
    bend.x-=1.6f;
    bar(top,bend,1.7f,1.2f,0x425159,1);
    bar(bend,bead,1.2f,1,0x425159,1);
    egg(bead,5.8f,3.35f,0x174c59,1);
    egg(bead,5.45f,3.05f,led,1);
    egg(offset(bead,-1.3f,-1.25f),1.65f,.6f,0xfaffff,0);
    // The fur shell rotates independently of the projecting facial features.
    int ax=ix(skull.x-32),bx=ix(skull.x+32),ay=iy(skull.y-29),by=iy(skull.y+29);
    for(int j=ay;j<=by;j++)for(int i=ax;i<=bx;i++){
        float u=px(i)-skull.x,v=py(j)-skull.y;
        float a=(c*u+s*v)*2.16f+64,b=(-s*u+c*v)*2.16f+54;
        if(a<0||a>=128||b<0||b>=108)continue;
        const unsigned char *tex=fur+3*((int)(b*TEXTURE)*128*TEXTURE+(int)(a*TEXTURE));
        if(tex[0]<127 || tex[0]<tex[2]+10)continue;
        float light=1.035f-.004f*u-.003f*v;
        buffer[j][i]=rgb(tex[0]*light,tex[1]*light,tex[2]*light);
    }
    for(int side=-1;side<=1;side+=2){
        float a=yaw+side*.47f;
        if(fabsf(a)>1.45f)continue;
        Point center=rotated(skull,21.6f*sinf(a),1.3f+pitch,c,s);
        if(blush>.01f){
            Point cheek=rotated(skull,22*sinf(a)+side*1.1f,7.3f+pitch,c,s);
            for(int j=iy(cheek.y-3);j<=iy(cheek.y+3);j++)
            for(int i=ix(cheek.x-5);i<=ix(cheek.x+5);i++){
                float u=(px(i)-cheek.x)/5,v=(py(j)-cheek.y)/2.8f;
                if(buffer[j][i])buffer[j][i]=tint(buffer[j][i],0xff7259,.66f*blush*unit(1-u*u-v*v));
            }
        }
        float close=side==1?fmaxf(blink,wink):blink;
        eye(center,4.65f*sqrtf(fmaxf(.08f,cosf(a)))*ease((1.45f-fabsf(a))/.24f),1-close,roll,yaw,fear,smile);
    }
    Point mouth=rotated(skull,23*sinf(yaw),5.5f+pitch,c,s);
    if(yawn>.08f){
        egg(mouth,2.6f*yawn,3.7f*yawn,0x472328,0);
        egg(offset(mouth,0,1.75f*yawn),1.65f*yawn,1.25f*yawn,0xf48a86,0);
    }else if(fear>.25f){
        egg(mouth,1.5f+fear,1+2.1f*fear,0x45222a,0);
        egg(offset(mouth,0,1.25f*fear),1.25f,.85f*fear,0xf78281,0);
    }else for(int k=-5;k<=5;k++){
        float u=k*.2f;
        egg(rotated(mouth,u*3.1f*cosf(yaw),(.95f-2.35f*smile)*(u*u-.5f),c,s),.56f,.56f,0x49291a,0);
    }
    float badge=yaw+.86f;
    float visible=ease((1.37f-badge)/.3f);
    if(visible>.15f)power_icon(rotated(skull,22*sinf(badge),-8,c,s),2.95f*visible,led);
}
