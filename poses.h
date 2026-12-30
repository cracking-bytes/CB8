#include "renderer.h"

// All actions share these joints. Transitions interpolate joint targets before
// drawing so there is only ever one head, body and set of paws on screen.
typedef struct {
    Point skull,hips,chest,feet[2],knees[2],hands[2],elbows[2];
    float blush,wink,yawn,heart_y;
    float yaw,roll,pitch,closed,smile,fear,lean,crouch,flame,heart,zzz;
} Pose;
static Pose shown,source;
static State after_landing=PARK;
static int has_pose,scared,flight_x,flight_y,rescue;
static long transition,blend_ms,blink_at,idle_until,action_at,last_frame;
static float gait,speed,gaze,look_y,turn,drag_swing,antenna,antenna_v;
static float fall_y,velocity,drift_x,opening,hop_height;
static int ground(void){return bottom>4?bottom-4:0;}
static float pulse(float t,float start,float end,float edge){
    return ease((t-start)/edge)*ease((end-t)/edge);
}
#include "work.h"
static void blend_pose(Pose *p,float f){
    if(f>=1)return;
#define BLEND_POS(field) p->field=between(source.field,p->field,f)
#define BLEND_VALUE(field) p->field=mix(source.field,p->field,f)
    BLEND_POS(hips);BLEND_POS(chest);
    for(int k=0;k<2;k++){
        BLEND_POS(feet[k]);BLEND_POS(knees[k]);BLEND_POS(hands[k]);BLEND_POS(elbows[k]);
    }
    BLEND_VALUE(yaw);BLEND_VALUE(roll);BLEND_VALUE(pitch);
    BLEND_VALUE(closed);BLEND_VALUE(smile);BLEND_VALUE(fear);
    BLEND_VALUE(lean);BLEND_VALUE(crouch);BLEND_VALUE(flame);
    BLEND_VALUE(heart);BLEND_VALUE(zzz);BLEND_VALUE(heart_y);
    BLEND_VALUE(blush);BLEND_VALUE(wink);BLEND_VALUE(yawn);
#undef BLEND_POS
#undef BLEND_VALUE
}
static void transition_from_here(long t,int ms){
    source=shown;transition=t;blend_ms=has_pose?ms:0;
}
static void enter(State state,long t,int ms){
    transition_from_here(t,ms);
    mode=state;action_at=t;next=t;
}
enum { IDLE_SECONDS=32 };
static float paw_reach(float phase){
    return phase<.5f?1-4*phase:-cosf(2*PI*(phase-.5f));
}
static float paw_lift(float phase){
    if(phase<.5f)return 0;
    float a=sinf((phase-.5f)*2*PI);
    return a*a;
}
static Pose target_pose(long t){
    float sec=(t%600000)*.001f,age=(t-action_at)*.001f;
    float breath=sinf(sec*2.55f),sway=sinf(sec*1.7f);
    float cycle=fmodf(age,IDLE_SECONDS);
    float wave=pulse(cycle,1.3f,3,.33f),stretch=pulse(cycle,6.2f,8,.48f);
    float scratch=pulse(cycle,11,12.8f,.33f);
    float curious=pulse(cycle,3.7f,5.5f,.46f);
    float wink=pulse(cycle,9,10.1f,.24f);
    float love=pulse(cycle,14,16.6f,.42f);
    float yawn=pulse(cycle,18.4f,20.7f,.63f);
    float shy=pulse(cycle,22,24.4f,.45f);
    float dance=pulse(cycle,26,29.6f,.32f);
    float rhythm=sinf((cycle-26)*PI*2);
    int held=drag && moved,nap=mode==REST,play=mode==PLAY;
    int idle=!held && (mode==PARK || (mode==ROAM && t<idle_until));
    int fly=mode==JET || mode==BOOST;
    float run=play?unit(speed/115):0,walk=mode==ROAM?unit(speed/45):0;
    float stride=walk+run;
    float beat=sinf(2*PI*gait),bounce=beat*beat;
    float squish=mode==LAND?6*pulse(age,0,.28f,.085f):0;
    float joy=mode==HOP?pulse(age,.025f,.65f,.14f):0;
    if(mode==HOP)squish=4*pulse(age,0,.16f,.075f)+3*pulse(age,.45f,.63f,.075f);
    if(walk>0){
        breath=mix(breath,cosf(4*PI*gait),walk);
        sway=mix(sway,beat,walk);
    }
    float lower=nap?12:play?16-4*run*bounce:squish;
    float bob=lower+breath*.86f-2.55f*walk*bounce;
    if(idle)bob-=stretch*3;
    if(mode==JET)bob+=3*pulse(age,0,.21f,.10f);
    if(held)bob=1.5f*sinf(sec*5);
    Pose p={0};
    p.crouch=play;
    p.lean=turn*stride;
    p.hips=pt(40-(play?turn*18:0),70+lower*.65f-(play?13:0)-2*walk*bounce);
    p.chest=pt(40+turn*(play?7:2*walk),56+bob);
    p.yaw=idle?gaze:turn*(mode==ROAM?.76f:0);
    if(mode==ROAM && !idle)p.yaw+=.06f*sinf(PI*2*gait);
    p.roll=.045f*sway+.073f*beat*stride;
    if(play){
        p.roll=mix(p.roll,.09f*beat,run);
        p.chest.y-=breath*.86f*run;
    }
    p.pitch=idle?look_y:0;
    p.closed=pulse((t-blink_at)*.001f,0,.168f,.074f);
    if(idle){
        p.roll+=.19f*gaze+.16f*wave-.19f*scratch;
        p.closed=fmaxf(p.closed,stretch);
        p.chest.x+=sway*.45f+gaze*1.5f;
        p.wink=wink;p.yawn=yawn;
        p.blush=fmaxf(love,fmaxf(shy,wink));
        p.closed=fmaxf(p.closed,fmaxf(yawn,shy));
        p.smile=mix(.85f,1.f,fmaxf(wave,fmaxf(dance,p.blush)));
        p.heart=pulse(cycle,14.6f,16.55f,.35f);
        p.heart_y=26-11*(cycle-14.6f);
        p.yaw*=1-fmaxf(love,fmaxf(shy,fmaxf(wink,dance)));
        p.roll=mix(p.roll,.32f,curious);
        p.roll+=.16f*wink-.17f*shy+.14f*dance*rhythm;
        p.pitch+=1.7f*shy-1.9f*yawn;
        p.chest.x+=dance*rhythm*3.4f;
        p.hips.x+=dance*rhythm*2;
        p.chest.y+=3*shy-2*yawn-2.8f*dance*rhythm*rhythm;
        p.hips.y-=1.6f*dance*rhythm*rhythm;
    }
    if(nap){
        p.roll=-.32f+.035f*breath;p.closed=1;p.zzz=1;
        p.chest.x-=1.3f;p.pitch=1.9f;
    }
    if(play){
        p.pitch=-1.5f+1.8f*run;
        p.yaw=mix(gaze,turn*1.05f,run);
        p.roll+=.16f*(1-run)*sway;
        p.chest.y+=1.25f*(1-run)*breath;p.smile=.8f;
    }
    if(held || mode==FALL){
        p.fear=held?(scared?1:0):rescue?1:.36f;
        p.roll=drag_swing*.28f+p.fear*.13f*sinf(sec*17);
        p.pitch=2.3f;p.hips.x+=drag_swing*9;p.chest.x+=drag_swing*2;
        if(p.fear>.5f)p.closed=0;
    }
    if(mode==CHUTE){p.roll=.14f*sinf(age*4);p.pitch=1;p.smile=.7f;}
    if(fly){
        p.flame=1;p.roll=mode==JET?direction*.19f:0;
        p.yaw=mode==JET?direction*.78f:0;p.pitch=-1;p.smile=1;
    }
    if(mode==LAND)p.closed=fmaxf(p.closed,pulse(age,0,.24f,.06f));
    if(mode==HOP){p.smile=1;p.heart=joy;p.heart_y=27-23*age;p.blush=joy;p.roll=-.18f*joy;}
    for(int k=0;k<2;k++){
        float side=k?1:-1,sw=side*sinf(sec*5.6f);
        float phase=fmodf(gait+.5f*k,1);
        // A stance takes half a cycle. During it the paw moves exactly
        // opposite to the window. Swing returns it on a lifted arc.
        float reach=paw_reach(phase);
        float lift=paw_lift(phase);
        float step=turn*reach*stride*(play?10:8);
        float foot=side*(9-6*stride)+step;
        p.feet[k]=offset(p.hips,foot,90-p.hips.y-lift*stride*8);
        p.hands[k]=pt(40+side*(17-10*walk)+1.5f*sway-1.55f*step,
                      74+bob-5*walk*fabsf(reach));
        if(play){
            p.feet[k].x=p.hips.x+side*3+step;
            float front=fmodf(phase+.5f,1);
            p.hands[k]=pt(p.chest.x+side*3+turn*10*paw_reach(front)*run,
                          90.5f-paw_lift(front)*8*run);
        }else if(idle){
            float greet=k?wave:0,itch=k?0:scratch;
            p.hands[k]=between(p.hands[k],pt(72+4*sinf(age*14),43+4*cosf(age*14)),greet);
            p.hands[k]=between(p.hands[k],pt(16+2*sinf(age*19),39+3*sinf(age*18)),itch);
            p.hands[k]=between(p.hands[k],pt(40+32*side,37),stretch);
            p.hands[k]=between(p.hands[k],pt(40+side*1.8f,67),love);
            p.hands[k]=between(p.hands[k],pt(40+side*15,53),shy);
            if(k)p.hands[k]=between(p.hands[k],pt(43,51),yawn);
            p.hands[k]=between(p.hands[k],pt(40+side*27,54-side*rhythm*14),dance);
            p.feet[k].x-=dance*rhythm*2;
            p.feet[k].y-=dance*fmaxf(0,-side*rhythm)*7;
            p.feet[k].x+=dance*side*fmaxf(0,-side*rhythm)*5;
        }else if(nap){
            p.feet[k]=pt(40+side*15,90);p.hands[k]=pt(40+side*4,81+breath);
        }else if(held || mode==FALL){
            float flail=side*sinf(sec*16);
            p.hands[k]=pt(40+side*(21+8*p.fear)+drag_swing*6,
                          72+sw*4-p.fear*(23+flail*10));
            p.feet[k]=pt(p.hips.x+side*(10+5*p.fear)+drag_swing*6,
                         86+sw*3-p.fear*(5+flail*7));
        }else if(fly || mode==CHUTE){
            p.hands[k]=pt(40+side*(fly?26:29),fly?61+sw*4:49);
            p.feet[k]=pt(40+side*(fly?6:11)+3*sway,84+sw*4);
        }else if(mode==HOP){
            p.hands[k]=between(p.hands[k],pt(40+side*30,44+side*4),joy);
            p.feet[k]=offset(p.feet[k],side*6*joy,-joy*(6+side*3));
        }else if(mode==LAND)p.feet[k].x+=side*squish;
        p.knees[k]=offset(between(p.hips,p.feet[k],.56f),
            side*(4-3*stride)+turn*lift*stride*5+side*squish*.6f,0);
        p.elbows[k]=offset(between(p.chest,p.hands[k],.57f),
            side*(play?2:6)-turn*walk*3,play?0:3);
        if(idle){
            float fold=fmaxf(love,fmaxf(shy,k?yawn:0));
            p.elbows[k]=between(p.elbows[k],pt(40+side*18,75),fold);
        }
    }
    if(mode==WORK && !held)work_pose(&p,current_work(t));
    return p;
}
static void parachute(Pose *p,float age){
    float f=opening;
    if(f<=0)return;
    float radius=37*f,center=40+2*sinf(age*4),rim=2-17*f;
    for(int k=0;k<4;k++){
        Point anchor=pt(center+radius*(k-1.5f)/1.5f,rim-1);
        line(anchor,p->hands[k/2],.56f,0xe4f4e6);
    }
    for(int i=ix(center-radius);i<=ix(center+radius);i++){
        float u=(px(i)-center)/radius;
        if(fabsf(u)>1)continue;
        float dome=sqrtf(1-u*u),top=rim-25*f*dome;
        float sector=(u+1)*3;
        float low=rim-3*f*fabsf(cosf(sector*PI));
        for(int j=iy(top);j<=iy(low);j++){
            float v=(py(j)-top)/(1+low-top);
            float panel=sector+.18f*u*(1-v);
            float satin=.82f+.22f*fabsf(sinf(panel*PI))+.17f*(1-v);
            Color c=(int)panel%2?0xff7963:0x17c9c8;
            buffer[j][i]=(j==iy(top)||j==iy(low))?0xffedce:shade(c,satin);
        }
    }
}
static void rocket(Point engine,float age,float power){
    if(power<.01f)return;
    float length=(13+3*sinf(age*42+engine.x))*power;
    Point nozzle=offset(engine,0,9);
    bar(nozzle,offset(nozzle,0,length),4*power,.3f,0xff6233,0);
    bar(nozzle,offset(nozzle,0,length*.76f),3*power,.3f,0xffb139,0);
    bar(nozzle,offset(nozzle,0,length*.48f),2*power,.3f,0xfffac9,0);
    bar(offset(engine,0,-7),offset(engine,0,6),5.2f,5,0x46596e,1);
    for(int k=-1;k<=1;k+=2)
        line(offset(engine,-4,k*5),offset(engine,4,k*5),.85f,0x58faff);
}
// Solve after blending. The pivot stays inside both the shoulder mass and
// the fur, even partway through a roll, panic swing or four-paw transition.
static void attach_head(Pose *p){
    float reach=17.7f-.7f*p->zzz-1.1f*p->crouch;
    float arc=10.f;
    p->skull=offset(p->chest,arc*sinf(p->roll)+1.6f*p->yaw+2*p->lean*p->crouch,
                    -reach+arc*(1-cosf(p->roll)));
}
static void chin_shadow(const Pose *p){
    // Shade the existing shoulder surface only. No painted collar or halo.
    float c=cosf(p->roll),s=sinf(p->roll);
    for(int j=iy(p->chest.y-8);j<=iy(p->chest.y+10);j++)
    for(int i=ix(p->chest.x-15);i<=ix(p->chest.x+15);i++){
        if(!buffer[j][i])continue;
        float u=px(i)-p->skull.x,v=py(j)-p->skull.y;
        float a=(c*u+s*v)/26,b=(-s*u+c*v)/21;
        float f=ease((a*a+b*b-.93f)*1.6f);
        buffer[j][i]=shade(buffer[j][i],.56f+.44f*f);
    }
}
static void render(long t){
    float age=(t-action_at)*.001f;
    Pose p=target_pose(t);
    if(blend_ms)blend_pose(&p,ease((float)(t-transition)/blend_ms));
    attach_head(&p);
    shown=p;has_pose=1;
    memset(buffer,0,sizeof buffer);
    Color led=deadline?0xc5a5ff:p.fear>.6f?0xff7356:mode==REST?0x779696:
              mode==HOP?0xff9eb8:0x55ffff;
    if(mode==CHUTE)parachute(&p,age);
    int working=mode==WORK && !(drag && moved);
    Work w=working?current_work(t):(Work){0};
    int far=p.lean>0?1:0;
    int raised[2];
    for(int k=0;k<2;k++)
        raised[k]=working || (p.crouch<.2f && (p.hands[k].y<59 ||
                  (fabsf(p.hands[k].x-40)<10 && p.blush>.15f)));
    for(int n=0;n<2;n++){
        int k=n?1-far:far;
        float side=k?1:-1;
        Color material=n?0x216970:0x17515a;
        if(n){
            bar(p.chest,p.hips,10.1f,12,0x226970,1);
            if(p.crouch<.68f)
                power_icon(offset(p.chest,5*p.lean,8.7f),3.5f,led);
        }
        rocket(offset(p.hips,side*15,-5),age,p.flame);
        limb(offset(p.hips,side*5,4),p.knees[k],p.feet[k],5.9f,material,led);
        if(!raised[k])
            limb(offset(p.chest,side*7,3),p.elbows[k],p.hands[k],4.75f,material,led);
    }
    chin_shadow(&p);
    float flex=antenna;
    if(mode==ROAM)flex=mix(flex,turn*2.2f+1.5f*sinf(2*PI*gait-.8f),unit(speed/50));
    face(p.skull,p.yaw,p.roll,p.pitch,p.closed,p.smile,p.fear,flex,led,p.blush,p.wink,p.yawn);
    if(working)work_surface(&p,w);
    // Draw a raised arm in one continuous pass. Anchor the shoulder inside
    // the suit, just below the cheek, including during two-handed gestures.
    for(int k=0;k<2;k++)if(raised[k]){
        float side=k?1:-1;
        float lift=ease((59-p.hands[k].y)/8);
        Point shoulder=working?offset(p.chest,side*8.5f,6):offset(p.chest,side*(7+lift),3+2.5f*lift);
        limb(shoulder,p.elbows[k],p.hands[k],
             4.75f-.4f*lift,0x216970,led);
    }
    if(working)work_front(&p,w);
    if(p.heart>.1f){
        Point h=pt(68,p.heart_y);
        for(int k=-1;k<=1;k+=2)
            bar(offset(h,k*2*p.heart,0),offset(h,0,5*p.heart),2.8f*p.heart,.6f,0xff6592,0);
    }
    if(p.zzz>.1f)for(int k=0;k<2;k++){
        Point z=pt(59+9*k+1.4f*sinf(age*2+k),31-10*k-fmodf(age*5,8));
        line(z,offset(z,5,0),.79f,0xafffff);
        line(offset(z,5,0),offset(z,0,6),.79f,0xafffff);
        line(offset(z,0,6),offset(z,5,6),.79f,0xafffff);
    }
    if(p.fear>.65f){
        line(pt(71,13),pt(71,19),1.25f,0xff7356);
        egg(pt(71,22),1.25f,1.25f,0xff7356,0);
    }
}
