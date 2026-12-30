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

enum { MW=204,ROW=29,ROWS=9 };
static Display *d;
static Window root,pet,menu;
static GC gc;
static int mx,my,dx,dy,open_menu,work_menu;
static int minutes=25,close_apps,fd;
static char apps[512];
static long guard,menu_tick;
static volatile sig_atomic_t stop;

static long now(void){
    struct timespec t;
    clock_gettime(CLOCK_BOOTTIME,&t);
    return t.tv_sec*1000+t.tv_nsec/1000000;
}
#include "motion.h"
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
static int alpha,canopy;
static GC pet_gc;
static Visual *visual;
static int depth;
// Keep one direction of the steady walking cycle in server pixmaps.
// At 80 x 96 the cache is bounded to about 1 MiB, including input masks.
// Blinks, accelerations, turns and other actions always render live.
typedef struct { Pixmap pic,shape; Pose pose; } CachedFrame;
static CachedFrame frames[32];
static int cache_direction,cache_focus;
static void display_frame(Pixmap pic,Pixmap shape,int extra){
    XSetWindowBackgroundPixmap(d,pet,pic);
    if(extra!=canopy){
        canopy=extra;
        XMoveResizeWindow(d,pet,x,y-canopy,W,H+extra);
    }else XMoveWindow(d,pet,x,y-canopy);
    XShapeCombineMask(d,pet,alpha?ShapeInput:ShapeBounding,0,0,shape,ShapeSet);
    XClearWindow(d,pet);
}
static void sprite(long t){
    CachedFrame *slot=NULL;
    if(mode==ROAM && !drag && speed>=50 && turn==direction && t>=transition+blend_ms
       && (t<blink_at || t>blink_at+175)){
        if(cache_direction!=direction || cache_focus!=!!deadline){
            for(int i=0;i<32;i++)if(frames[i].pic){
                XFreePixmap(d,frames[i].pic);XFreePixmap(d,frames[i].shape);
                frames[i]=(CachedFrame){0};
            }
            cache_direction=direction;cache_focus=!!deadline;
        }
        slot=&frames[lroundf(gait*32)%32];
        if(slot->pic){
            shown=slot->pose;
            display_frame(slot->pic,slot->shape,0);
            return;
        }
    }
    render(t);
    int extra=mode==CHUTE?EXTRA:0;
    int height=H+extra;
    Pixmap pic=XCreatePixmap(d,root,W,height,depth);
    unsigned char mask[(H+EXTRA)*(W/8)]={0};
    XImage *im=XCreateImage(d,visual,depth,ZPixmap,0,calloc(W*height,4),W,height,32,0);
    for(int j=0;j<height;j++)for(int i=0;i<W;i++){
        int r=0,g=0,b=0,n=0;
        for(int v=0;v<2;v++)for(int u=0;u<2;u++){
            Color c=buffer[2*(j+EXTRA-extra)+v][2*i+u];
            if(c){r+=c>>16;g+=(c>>8)&255;b+=c&255;n++;}
        }
        if(n<(alpha?1:2))continue;
        mask[j*(W/8)+i/8]|=1<<(i%8);
        int div=alpha?4:n;
        unsigned pixel=(r/div<<16)|(g/div<<8)|(b/div);
        if(alpha)pixel|=(unsigned)(255*n/4)<<24;
        XPutPixel(im,i,j,pixel);
    }
    XPutImage(d,pic,pet_gc,im,0,0,0,0,W,height);XDestroyImage(im);
    Pixmap shape=XCreateBitmapFromData(d,root,(char*)mask,W,height);
    display_frame(pic,shape,extra);
    if(slot)*slot=(CachedFrame){pic,shape,shown};
    else {XFreePixmap(d,shape);XFreePixmap(d,pic);}
}
static int menu_rows(void){return work_menu?ACTIVITY_COUNT+2:ROWS;}
static void draw_menu(void){
    char timer[48];
    long sec=(deadline-now()+999)/1000;
    if(deadline)snprintf(timer,sizeof timer,"Stop focus  %02ld:%02ld",sec/60,sec%60);
    else snprintf(timer,sizeof timer,"Start focus  %d min",minutes);
    const char *items[]={"CB8    /   companion","Roam","Stay in corner","Chase cursor  15s","Nap",timer,"Jetpack flight","Work & study     >","Quit CB8"};
    XClearWindow(d,menu);
    for(int i=0;i<menu_rows();i++){
        const char *label=work_menu?(i==0?"< Back":i==1?"Auto rotate":activities[i-2].label):items[i];
        int active=work_menu?(mode==WORK && i-2==work_choice):i==5;
        XSetForeground(d,gc,i==0?0x57eee2:active?0xcab3ff:0xf2f5fa);
        XDrawString(d,menu,gc,14,i*ROW+20,label,strlen(label));
    }
}
static void show_menu(int a,int b,int work){
    work_menu=work;
    int height=ROW*menu_rows();
    mx=limit(a-20,right+W-MW);my=limit(b-20,bottom+H-height);
    XMoveResizeWindow(d,menu,mx,my,MW,height);XMapRaised(d,menu);draw_menu();
}
static State before_focus;
static int focus_work;
static void start_work(long t,int choice){
    work_choice=choice;
    speed=gait=0;idle_until=0;
    if(y<ground()-4){
        release_pet(t);after_landing=WORK;
    }else{
        place(x,ground());enter(WORK,t,320);
    }
}
static void toggle_focus(long t){
    deadline=deadline?0:t+minutes*60000L;publish();guard=t;
    if(deadline){
        focus_work=mode!=WORK;
        before_focus=mode==REST || mode==ROAM?mode:PARK;
        if(focus_work)start_work(t,AUTO_WORK);
    }else if(focus_work){
        if(mode==WORK)enter(before_focus,t,280);
        if(after_landing==WORK)after_landing=before_focus;
        if(mode==HOP && prior==WORK)prior=before_focus;
        focus_work=0;
    }
    sprite(t);
}
static void choose(int row){
    long t=now();
    if(work_menu){
        start_work(t,row-2);sprite(t);return;
    }
    if(row==5){toggle_focus(t);return;}
    if(row==8){stop=1;return;}
    if(row<1 || row>6)return;
    focus_work=0;
    idle_until=0;speed=0;gait=0;remainder_x=remainder_y=0;
    if(mode==HOP)place(x,base);
    if((row==1 || row==4) && y<ground()-4){
        release_pet(t);
        after_landing=row==1?ROAM:REST;
        return;
    }
    switch(row){
    case 1:
        if(x>right-36)direction=-1;
        else if(x<36)direction=1;
        enter(ROAM,t,240);break;
    case 2:place(right-12,ground());enter(PARK,t,220);break;
    case 3:play_end=t+15000;enter(PLAY,t,250);break;
    case 4:enter(REST,t,370);break;
    case 6:
        flight_x=x;flight_y=y;direction=x<right/2?1:-1;
        after_landing=PARK;enter(JET,t,190);break;
    }
    sprite(t);
}
static void event(XEvent *e){
    XButtonEvent b=e->xbutton;
    static long menu_since;
    if(e->type==Expose && e->xany.window==menu){draw_menu();return;}
    if(e->type==ConfigureNotify && e->xconfigure.window==root){bounds();place(x,y);sprite(now());}
    if(e->type==ButtonPress && open_menu){
        int inside=b.x_root>=mx && b.x_root<mx+MW && b.y_root>=my && b.y_root<my+ROW*menu_rows();
        int row=inside?(b.y_root-my)/ROW:-1;
        if((!work_menu && row==7) || (work_menu && row==0)){
            show_menu(b.x_root,b.y_root,!work_menu);return;
        }
        long paused=now()-menu_since;
        action_at+=paused;transition+=paused;last_frame+=paused;
        if(idle_until)idle_until+=paused;
        if(mode==PLAY)play_end+=paused;
        open_menu=0;XUngrabPointer(d,CurrentTime);XUnmapWindow(d,menu);
        if(inside)choose(row);
    }else if(e->type==ButtonPress && b.button==3 && !drag){
        if(!deadline)config();
        menu_since=now();open_menu=1;show_menu(b.x_root,b.y_root,0);
        XGrabPointer(d,menu,False,ButtonPressMask|ButtonReleaseMask,GrabModeAsync,GrabModeAsync,None,None,CurrentTime);
    }else if(e->type==ButtonPress && b.button==1){
        drag_swing=0;
        drag=1;moved=0;dx=b.x_root-x;dy=b.y_root-y;
    }else if(e->type==MotionNotify && drag){
        int a=e->xmotion.x_root-dx,c=e->xmotion.y_root-dy;
        if(abs(a-x)+abs(c-y)>3 || moved){
            if(!moved){enter(mode==WORK?WORK:PARK,now(),125);speed=0;}
            drag_swing=clamp(drag_swing-(a-x)*.025f,-1,1);
            moved=1;place(a,c);XMoveWindow(d,pet,x,y-canopy);
            int panic=ground()-y>=(scared?136:150);
            if(scared!=panic && moved)transition_from_here(now(),110);
            scared=panic;
        }
    }else if(e->type==ButtonRelease && b.button==1 && drag){
        drag=0;
        long t=now();
        drag_swing=0;
        if(moved){
            int resume=mode==WORK;
            release_pet(t);
            if(resume){
                if(mode==PARK)enter(WORK,t,280);
                else after_landing=WORK;
            }
        }else if(mode<=WORK){
            prior=mode==REST?ROAM:mode;base=y;hop_height=24;
            speed=0;enter(HOP,t,90);
        }
        sprite(t);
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
    int screen=DefaultScreen(d);
    depth=DefaultDepth(d,screen);visual=DefaultVisual(d,screen);
    XVisualInfo info;char compositor[48];
    snprintf(compositor,sizeof compositor,"_NET_WM_CM_S%d",screen);
    if(XGetSelectionOwner(d,atom(compositor)) && XMatchVisualInfo(d,screen,32,TrueColor,&info)){
        alpha=1;visual=info.visual;depth=info.depth;
    }
    XSetWindowAttributes pet_attrs=attrs;
    pet_attrs.background_pixel=pet_attrs.border_pixel=0;
    pet_attrs.colormap=XCreateColormap(d,root,visual,AllocNone);
    pet=XCreateWindow(d,root,0,0,W,H,0,depth,InputOutput,visual,flags|CWBorderPixel|CWColormap,&pet_attrs);
    pet_gc=XCreateGC(d,pet,0,NULL);
    menu=XCreateWindow(d,root,0,0,MW,ROW*ROWS,0,CopyFromParent,InputOutput,CopyFromParent,flags,&attrs);
    XStoreName(d,pet,"CB8");XStoreName(d,menu,"CB8 controls");
    XSelectInput(d,root,StructureNotifyMask);
    gc=XCreateGC(d,pet,0,NULL);
    XFontStruct *font=XLoadQueryFont(d,"9x15");
    if(font)XSetFont(d,gc,font->fid);
    long start=now();
    turn=direction;action_at=last_frame=start;next=start+60;
    idle_until=start+3000;blink_at=start+1800;
    place(right-12,ground());sprite(start);XMapRaised(d,pet);
    signal(SIGINT,finish);signal(SIGTERM,finish);
    while(!stop){
        while(XPending(d)){XEvent e;XNextEvent(d,&e);event(&e);}
        long t=now(),wake=t+60000;
        if(deadline && deadline<=t){toggle_focus(t);if(open_menu)draw_menu();}
        if(deadline){
            wake=deadline;
            if(*apps){if(t>=guard){enforce();guard=t+2000;}if(guard<wake)wake=guard;}
            if(open_menu){if(t>=menu_tick){draw_menu();menu_tick=t+1000;}if(menu_tick<wake)wake=menu_tick;}
        }
        if((!drag || moved) && !open_menu){
            if(t>=next){
                if(mode==PLAY || mode==PARK || (mode==ROAM && t<idle_until)){
                    Window r,w;int u,v;unsigned mask;
                    if(!XQueryPointer(d,root,&r,&w,&pointer_x,&pointer_y,&u,&v,&mask)){
                        pointer_x=x+40;pointer_y=y+40;
                    }
                }
                animate(t);sprite(t);
            }
            if(next<wake)wake=next;
        }
        XFlush(d);
        struct pollfd p={ConnectionNumber(d),POLLIN,0};
        if(!stop && !XPending(d))poll(&p,1,limit(wake-t,60000));
    }
    deadline=0;publish();XCloseDisplay(d);return 0;
}
