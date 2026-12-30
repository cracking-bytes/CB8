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
static void limb(Point rootp,Point joint,Point tip,float radius,Color color,Color led){
    bar(rootp,joint,radius,radius*.79f,color,1);
    bar(joint,tip,radius*.8f,radius*.42f,color,1);
    Point cuff=between(joint,tip,.61f);
    float a=atan2f(tip.y-joint.y,tip.x-joint.x);
    float u=-sinf(a)*radius*.45f,v=cosf(a)*radius*.45f;
    line(offset(cuff,u,v),offset(cuff,-u,-v),.65f,led);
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
static void eye(Point p,float width,float open,float tilt,float glance,float fear){
    if(width<.7f)return;
    Color dark=0x261b1b;
    float r=width*(1+fear*.12f),h=(4.55f+fear*.8f)*open;
    if(h<1.2f){
        for(int k=-4;k<=4;k++){
            float u=k*.25f;
            egg(offset(p,u*r,1.1f*(1-u*u)+tilt*u*r),.93f,.65f,dark,0);
        }
        return;
    }
    egg(p,r+1.15f,h+1.1f,0xba8152,1);
    egg(p,r+.4f,h+.4f,dark,0);
    egg(p,r,h,0x35383b,1);
    Point iris=offset(p,glance*.65f,0);
    egg(iris,r*.88f,h*.92f,0x0b1017,1);
    egg(offset(iris,-.24f*r,-.44f*h),r*.28f,h*.24f,0xfffcf2,0);
    egg(offset(iris,.42f*r,-.14f*h),r*.13f,h*.12f,0xc5faff,0);
    egg(offset(iris,.13f*r,.65f*h),r*.38f,h*.11f,0x4b5353,0);
}
static void face(Point skull,float yaw,float roll,float pitch,float blink,float smile,
                 float fear,float antenna,Color led){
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
        eye(center,4.65f*sqrtf(fmaxf(.08f,cosf(a)))*ease((1.45f-fabsf(a))/.24f),1-blink,roll,yaw,fear);
    }
    Point mouth=rotated(skull,23*sinf(yaw),5.5f+pitch,c,s);
    if(fear>.25f){
        egg(mouth,1.5f+fear,1+2.1f*fear,0x45222a,0);
        egg(offset(mouth,0,1.25f*fear),1.25f,.85f*fear,0xf78281,0);
    }else for(int k=-5;k<=5;k++){
        float u=k*.2f;
        egg(rotated(mouth,u*3.1f*cosf(yaw),(.95f-2.35f*smile)*(u*u-.5f),c,s),.56f,.56f,0x49291a,0);
    }
    float badge=yaw+.86f;
    if(badge<1.35f)power_icon(rotated(skull,21*sinf(badge),-7,c,s),2.95f,led);
}
