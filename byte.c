#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/extensions/shape.h>
#include <sys/file.h>
#include <poll.h>
#include <unistd.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <signal.h>

enum { W=80,H=96,MW=204,ROW=29,ROWS=8 };
static const unsigned char rgba[]={
#include "pixels.h"
};
static Display *d;
static Window root,pet,menu;
static GC gc;
static int x,y,right,bottom,mx,my,drag,dx,dy,moved,open_menu;
static int minutes=25,close_apps,fd;
static char apps[512];
static long deadline,next,play_end,guard,menu_tick;
static enum { PARK,ROAM,PLAY,REST,HOP,FALL,CHUTE,JET,BOOST,LAND } mode=ROAM,prior;
static int direction=-1,base,step;
static volatile sig_atomic_t stop;

static long now(void){
    struct timespec t;
    clock_gettime(CLOCK_BOOTTIME,&t);
    return t.tv_sec*1000+t.tv_nsec/1000000;
}
static int limit(int v,int hi){return v<0?0:v>hi?hi:v;}
static Atom atom(const char *s){return XInternAtom(d,s,False);}
static void finish(int sig){(void)sig;stop=1;}
static int errors(Display *display,XErrorEvent *e){
    if(e->error_code!=BadWindow) fprintf(stderr,"X11 error %d on request %d\n",e->error_code,e->request_code);
    (void)display;return 0;
}
static void config(void){
    FILE *f=fopen("focus.conf","r");
    char line[520]; int n;
    minutes=25; apps[0]=0;close_apps=0;
    if(!f)return;
    while(fgets(line,sizeof line,f)){
        line[strcspn(line,"\r\n")]=0;
        if(sscanf(line,"minutes=%d",&n)==1 && n>0 && n<=240) minutes=n;
        if(!strncmp(line,"apps=",5)) snprintf(apps,sizeof apps,"%.511s",line+5);
        if(!strcmp(line,"action=close"))close_apps=1;
    }
    fclose(f);
}
// The active pet holds a lock. A crash or exit invalidates the deadline.
static void publish(void){
    pwrite(fd,&deadline,sizeof deadline,0);
}
static int bridge(void){
    long last=-1;
    struct pollfd p={STDIN_FILENO,POLLIN,0};
    for(;;){
        long end=0;
        if(flock(fd,LOCK_SH|LOCK_NB)==0) flock(fd,LOCK_UN);
        else if(pread(fd,&end,sizeof end,0)!=sizeof end) end=0;
        if(end<=now())end=0;
        if(end!=last){
            char msg[100];
            uint32_t len=snprintf(msg,sizeof msg,"{\"remaining\":%ld}",end?end-now():0);
            if(fwrite(&len,4,1,stdout)!=1 || fwrite(msg,len,1,stdout)!=1 || fflush(stdout))return 1;
            last=end;
        }
        if(poll(&p,1,1000)!=0)return 0;
    }
}
static unsigned long *property(const char *key,Atom type,unsigned long *n){
    Atom actual; int format; unsigned long rest; unsigned char *data=NULL;
    *n=0;
    if(XGetWindowProperty(d,root,atom(key),0,4096,False,type,&actual,&format,n,&rest,&data)!=Success ||
       actual!=type || format!=32){XFree(data);*n=0;return NULL;}
    return (unsigned long*)data;
}
static void bounds(void){
    unsigned long n,*area=property("_NET_WORKAREA",XA_CARDINAL,&n);
    right=DisplayWidth(d,DefaultScreen(d))-W;
    bottom=DisplayHeight(d,DefaultScreen(d))-H;
    if(n>=4){right=limit(area[0]+area[2]-W,right);bottom=limit(area[1]+area[3]-H,bottom);}
    XFree(area);
}
static void enforce(void){
    if(!apps[0])return;
    unsigned long n,*list=property("_NET_CLIENT_LIST",XA_WINDOW,&n);
    for(unsigned long i=0;i<n;i++){
        Window w=list[i]; XClassHint h={0}; XWindowAttributes a;
        if(w==pet || w==menu || !XGetWindowAttributes(d,w,&a) || a.map_state!=IsViewable || !XGetClassHint(d,w,&h))continue;
        char copy[sizeof apps]; strcpy(copy,apps);
        for(char *s=strtok(copy," ,\t");s;s=strtok(NULL," ,\t")){
            if(!h.res_class || strcasecmp(h.res_class,s))continue;
            if(!close_apps) XIconifyWindow(d,w,DefaultScreen(d));
            else {
                XEvent ev={0};
                ev.xclient=(XClientMessageEvent){.type=ClientMessage,.window=w,.message_type=atom("_NET_CLOSE_WINDOW"),.format=32};
                ev.xclient.data.l[1]=2;
                XSendEvent(d,root,False,SubstructureRedirectMask|SubstructureNotifyMask,&ev);
            }
            break;
        }
        XFree(h.res_name);XFree(h.res_class);
    }
    XFree(list);
}
#include "walk.h"
#include "poses.h"
static void place(int a,int b){
    x=limit(a,right); y=limit(b,bottom);
    XMoveWindow(d,pet,x,y-canopy);
}
static void sprite(void){
    pose(now());
    int extra=mode==CHUTE?44:0;
    if(extra!=canopy){
        canopy=extra;
        XMoveResizeWindow(d,pet,x,y-canopy,W,H+canopy);
    }
    int height=H+canopy;
    Pixmap pic=XCreatePixmap(d,root,W,height,DefaultDepth(d,DefaultScreen(d)));
    unsigned char mask[(H+44)*10]={0};
    XImage *im=XCreateImage(d,DefaultVisual(d,DefaultScreen(d)),DefaultDepth(d,DefaultScreen(d)),ZPixmap,0,calloc(W*height,4),W,height,32,0);
    for(int j=0;j<H;j++)for(int i=0;i<W;i++){
        int col=direction>0?W-1-i:i;
        const unsigned char *p=walking[j][col];
        if(p[3]<115)continue;
        mask[(j+canopy)*10+i/8]|=1<<(i%8);
        unsigned c=p[0]*65536+p[1]*256+p[2];
        if(c!=0xafffff && p[2]>140 && p[1]>p[0]+30){
            if(deadline)c=0xb28aff;
            else if(mode==REST)c=0x617d85;
            else if(mode==HOP)c=0xff86b4;
        }
        XPutPixel(im,i,j+canopy,c);
    }
    if(canopy){
        // Scalloped alternating fabric panels with four suspension lines.
        for(int i=1;i<W-1;i++){
            float u=(i-40)/39.f;
            int rim=29-(int)(4*fabsf(sinf(i*.15708f)));
            int crown=28-(int)(26*sqrtf(1-u*u));
            for(int j=crown;j<=rim;j++){
                unsigned color=(i/20)%2?0x20cfc9:0xff775c;
                if(j==crown || j==rim || i%20==0)color=0xffefce;
                XPutPixel(im,i,j,color);
                mask[j*10+i/8]|=1<<(i%8);
            }
        }
        for(int k=0;k<4;k++)for(int j=26;j<94;j++){
            int a=(int[]){2,21,59,77}[k],b=k<2?11:69;
            int i=a+(b-a)*(j-26)/68;
            if(j>=canopy && (mask[j*10+i/8]&(1<<(i%8))))continue;
            XPutPixel(im,i,j,0xc8edec);
            mask[j*10+i/8]|=1<<(i%8);
        }
    }
    XPutImage(d,pic,gc,im,0,0,0,0,W,height); XDestroyImage(im);
    Pixmap shape=XCreateBitmapFromData(d,root,(char*)mask,W,height);
    XShapeCombineMask(d,pet,ShapeBounding,0,0,shape,ShapeSet);
    XSetWindowBackgroundPixmap(d,pet,pic); XClearWindow(d,pet);
    XFreePixmap(d,shape); XFreePixmap(d,pic);
}
static void stride_to(int a,int b){
    int oldx=x,oldy=y;
    place(a,b);
    if(x!=oldx)direction=x>oldx?1:-1;
    if(x==oldx && y==oldy){
        if(!stepping)return;
        stepping=0;
    }else{
        phase=stepping?(phase+1)%8:0;
        stepping=1;
    }
    sprite();
}
static void draw_menu(void){
    char timer[48];
    long sec=(deadline-now()+999)/1000;
    if(deadline)snprintf(timer,sizeof timer,"Stop focus  %02ld:%02ld",sec/60,sec%60);
    else snprintf(timer,sizeof timer,"Start focus  %d min",minutes);
    const char *items[]={"CB8    /   companion","Roam","Stay in corner","Chase cursor  15s","Nap",timer,"Jetpack flight","Quit CB8"};
    XClearWindow(d,menu);
    for(int i=0;i<ROWS;i++){
        XSetForeground(d,gc,i==0?0x57eee2:i==5?0xcab3ff:0xf2f5fa);
        XDrawString(d,menu,gc,14,i*ROW+20,items[i],strlen(items[i]));
    }
}
static void choose(int row){
    long t=now();
    if(mode==HOP){place(x,base);mode=prior;}
    stepping=0;
    next=t;idle_until=0;
    switch(row){
    case 1:mode=ROAM;next=t;break;
    case 2:mode=PARK;place(right-12,bottom-4);break;
    case 3:mode=PLAY;play_end=t+15000;next=t;break;
    case 4:mode=REST;break;
    case 5:deadline=deadline?0:t+minutes*60000L;publish();guard=t;break;
    case 6:
        mode=JET;launch=t;flight_x=x;flight_y=y;
        direction=x<right/2?1:-1;next=t;break;
    case 7:stop=1;break;
    }
    sprite();
}
static void event(XEvent *e){
    XButtonEvent b=e->xbutton;
    if(e->type==Expose && e->xany.window==menu){draw_menu();return;}
    if(e->type==ConfigureNotify && e->xconfigure.window==root){bounds();place(x,y);}
    if(e->type==ButtonPress && open_menu){
        open_menu=0;XUngrabPointer(d,CurrentTime);XUnmapWindow(d,menu);
        if(b.x_root>=mx && b.x_root<mx+MW && b.y_root>=my && b.y_root<my+ROW*ROWS)
            choose((b.y_root-my)/ROW);
    }else if(e->type==ButtonPress && b.button==3 && !drag){
        if(!deadline)config();
        mx=limit(b.x_root-20,right+W-MW);my=limit(b.y_root-20,bottom+H-ROWS*ROW);
        XMoveWindow(d,menu,mx,my);XMapRaised(d,menu);
        open_menu=1;draw_menu();
        XGrabPointer(d,menu,False,ButtonPressMask|ButtonReleaseMask,GrabModeAsync,GrabModeAsync,None,None,CurrentTime);
    }else if(e->type==ButtonPress && b.button==1){
        if(stepping){stepping=0;sprite();}
        drag=1;moved=0;dx=b.x_root-x;dy=b.y_root-y;
    }else if(e->type==MotionNotify && drag){
        int a=e->xmotion.x_root-dx,c=e->xmotion.y_root-dy;
        if(abs(a-x)+abs(c-y)>3 || moved){
            if(!moved){mode=PARK;next=now();}
            moved=1;place(a,c);
            scared=ground()-y>=150;
        }
    }else if(e->type==ButtonRelease && b.button==1 && drag){
        drag=0;
        if(moved){
            int height=ground()-y;
            rescue=height>=230?CHUTE:height>=85?BOOST:0;
            mode=height>4?FALL:PARK;
            fall_y=y;velocity=0;next=now();scared=0;
        }
        else if(mode<=REST){prior=mode==REST?ROAM:mode;base=y;step=0;mode=HOP;next=now();}
        sprite();
    }
}
static void animate(long t){
    tick++;
    if(t>=blink_at){blink_end=t+125;blink_at=t+2500+rand()%3000;}
    if(drag && moved){
        gaze=0;next=t+(scared?55:100);sprite();return;
    }
    if(mode==JET){
        float progress=fminf(1,(t-launch)/1750.f);
        float arc=sinf(progress*3.14159f);
        int target=limit(flight_x+direction*380,right);
        int a=flight_x+(target-flight_x)*progress*progress*(3-2*progress);
        int b=flight_y+(ground()-flight_y)*progress-arc*220;
        place(a,b);next=t+40;
        if(progress>=1){place(target,ground());mode=LAND;step=0;}
        sprite();return;
    }
    if(mode==FALL || mode==CHUTE || mode==BOOST){
        float left=ground()-fall_y;
        if(mode==FALL){
            velocity+=2.3f;
            if(velocity>=11 && rescue && (rescue!=CHUTE || fall_y>=44))mode=rescue;
        }
        if(mode==CHUTE)velocity=fmaxf(4.2f,velocity-2);
        if(mode==BOOST)velocity=fmaxf(2,velocity-1.4f);
        fall_y+=velocity;
        int drift=mode==CHUTE?roundf(2*wave()):0;
        if(left<=velocity){
            mode=LAND;step=0;fall_y=ground();
        }
        place(x+drift,(int)fall_y);next=t+35;sprite();return;
    }
    if(mode==LAND){
        static const int rebound[]={0,0,2,6,7,5,2,0};
        place(x,ground()-rebound[step]);
        if(++step>=8){mode=PARK;idle_until=0;}
        next=t+55;sprite();return;
    }
    if(mode==PARK || mode==REST || (mode==ROAM && t<idle_until)){
        Window r,w;int a,b,u,v;unsigned mask;
        if(mode!=REST && XQueryPointer(d,root,&r,&w,&a,&b,&u,&v,&mask)){
            float target=(a-x-40)/140.f*(direction>0?-1:1);
            target=fmaxf(-1,fminf(1,target));
            if(abs(a-x)>420)target=wave()*.8f;
            gaze+=(target-gaze)*.45f;
        }
        next=t+(mode==REST?500:t<blink_end?125:180);
        sprite();return;
    }
    if(mode==HOP){
        int heights[]={6,12,16,18,16,12,6,0};
        place(x,base-heights[step++]);next=t+48;
        if(step==8)mode=prior;
        sprite();
    }else if(mode==PLAY){
        Window r,w;int a,b,u,v;unsigned mask;
        XQueryPointer(d,root,&r,&w,&a,&b,&u,&v,&mask);
        int vx=a-x-W/2,vy=b-y-H/2;
        if(t>=play_end){
            mode=FALL;rescue=ground()-y>=230?CHUTE:BOOST;fall_y=y;velocity=0;next=t;stepping=0;
        }else{
            if(abs(vx)+abs(vy)>55)stride_to(x+limit(vx+9,18)-9,y+limit(vy+9,18)-9);
            else {stepping=0;sprite();}
            next=t+65;
        }
    }else if(mode==ROAM){
        if(stepping && phase==7 && rand()%11==0){
            stride_to(x,y);idle_until=t+4500;next=t+150;return;
        }
        if(x+4*direction<0 || x+4*direction>right)direction=-direction;
        stride_to(x+4*direction,y<bottom-4?y+4:bottom-4);
        next=t+85;
    }
}
int main(int argc,char **argv){
    char path[4096];ssize_t len=readlink("/proc/self/exe",path,sizeof path-1);
    if(len<0)return 1;
    path[len]=0;*strrchr(path,'/')=0;
    if(chdir(path))return 1;
    snprintf(path,sizeof path,"%s/byte-%d.focus",getenv("XDG_RUNTIME_DIR")?: "/tmp",getuid());
    fd=open(path,O_RDWR|O_CREAT|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0){perror("focus file");return 1;}
    if(argc>1 && !strncmp(argv[1],"chrome-extension://",19))return bridge();
    for(int retry=0;flock(fd,LOCK_EX|LOCK_NB);retry++){
        if(retry<3){usleep(5000);continue;}fprintf(stderr,"CB8 already running\n");return 1;}
    publish();config();
    d=XOpenDisplay(NULL);
    if(!d){fprintf(stderr,"CB8 needs an X11 display\n");return 1;}
    XSetErrorHandler(errors);root=DefaultRootWindow(d);bounds();
    XSetWindowAttributes attrs={.override_redirect=True,.background_pixel=0x142431,.event_mask=ButtonPressMask|ButtonReleaseMask|ButtonMotionMask|ExposureMask};
    unsigned long flags=CWOverrideRedirect|CWBackPixel|CWEventMask;
    pet=XCreateWindow(d,root,0,0,W,H,0,CopyFromParent,InputOutput,CopyFromParent,flags,&attrs);
    menu=XCreateWindow(d,root,0,0,MW,ROW*ROWS,0,CopyFromParent,InputOutput,CopyFromParent,flags,&attrs);
    XStoreName(d,pet,"CB8");XStoreName(d,menu,"CB8 controls");
    XSelectInput(d,root,StructureNotifyMask);
    gc=XCreateGC(d,pet,0,NULL);
    XFontStruct *font=XLoadQueryFont(d,"9x15");
    if(font)XSetFont(d,gc,font->fid);
    place(right-12,bottom-4);sprite();XMapRaised(d,pet);next=now()+150;idle_until=now()+3000;blink_at=now()+1800;
    signal(SIGINT,finish);signal(SIGTERM,finish);
    while(!stop){
        while(XPending(d)){XEvent e;XNextEvent(d,&e);event(&e);}
        long t=now(),wake=t+60000;
        if(deadline && deadline<=t){deadline=0;publish();sprite();if(open_menu)draw_menu();}
        if(deadline){
            wake=deadline;
            if(*apps){if(t>=guard){enforce();guard=t+2000;}if(guard<wake)wake=guard;}
            if(open_menu){if(t>=menu_tick){draw_menu();menu_tick=t+1000;}if(menu_tick<wake)wake=menu_tick;}
        }
        if((!drag || moved) && !open_menu){
            if(t>=next)animate(t);
            if(next<wake)wake=next;
        }
        XFlush(d);
        struct pollfd p={ConnectionNumber(d),POLLIN,0};
        if(!stop && !XPending(d))poll(&p,1,limit(wake-t,60000));
    }
    deadline=0;publish();XCloseDisplay(d);return 0;
}
