// Platform-independent controller. Call animate with monotonic milliseconds,
// then render the interpolated rig at the same timestamp.
#include <stdlib.h>
#include <string.h>
enum { W=80,H=96 };
typedef enum { PARK,ROAM,PLAY,REST,WORK,HOP,FALL,CHUTE,JET,BOOST,LAND } State;
static State mode=ROAM,prior;
static long deadline,next,play_end;
static int direction=-1,base,x,y,right,bottom,drag,moved,pointer_x,pointer_y;
static int limit(int v,int hi){return v<0?0:v>hi?hi:v;}
#include "poses.h"
static void place(int a,int b){
    x=limit(a,right);y=limit(b,bottom);
}
static void release_pet(long t){
    after_landing=PARK;
    int height=ground()-y;
    rescue=height>=230?CHUTE:height>=85?BOOST:0;
    fall_y=y;velocity=0;drift_x=x;scared=0;opening=0;
    enter(height>4?FALL:PARK,t,95);
}
static void land(long t){
    place(x,ground());
    enter(LAND,t,85);
    speed=0;opening=0;
}
static void descend(long t,float dt){
    float left=ground()-fall_y;
    if(mode==FALL){
        velocity+=1680*dt;
        if(velocity>=235 && rescue && (rescue!=CHUTE || fall_y>=EXTRA))
            enter(rescue,t,120);
    }
    if(mode==CHUTE){
        opening=ease((t-action_at)/230.f)*ease(left/30.f);
        velocity=fmaxf(115,velocity-1230*dt);
        x=limit(lroundf(drift_x+14*sinf((t-action_at)*.0035f)),right);
    }
    if(mode==BOOST)velocity=fmaxf(74,velocity-920*dt);
    fall_y+=velocity*dt;
    if(fall_y>=ground())land(t);
    else place(x,lroundf(fall_y));
}
static void look(long t,float dt){
    int a=pointer_x,b=pointer_y;
    float aim=clamp((a-x-40)/130.f,-1,1);
    if(abs(a-x)>430)aim=.72f*sinf((t%600000)*.0013f);
    gaze+=(aim-gaze)*(1-expf(-9*dt));
    look_y+=(clamp((b-y-34)/90.f,-2,2)-look_y)*(1-expf(-8*dt));
}
static float remainder_x,remainder_y;
static void travel(float vx,float vy,float dt){
    remainder_x+=vx*dt;remainder_y+=vy*dt;
    int a=lroundf(remainder_x),b=lroundf(remainder_y);
    remainder_x-=a;remainder_y-=b;
    int oldx=x,oldy=y;
    place(x+a,y+b);
    float distance=hypotf(x-oldx,y-oldy);
    gait=fmodf(gait+distance/(mode==PLAY?40:32),1);
}
static void roam(long t,float dt){
    static long resume;
    if(t<idle_until){speed=0;look(t,dt);return;}
    if(idle_until){idle_until=0;transition_from_here(t,240);}
    float room=direction>0?right-x:x;
    if(room<=0){
        direction=-direction;resume=t+270;speed=0;
    }
    if(t<resume)return;
    float prev=gait;
    speed=fminf(speed+220*dt,fminf(51,sqrtf(420*room)));
    travel(speed*direction,0,dt);
    if(gait<prev && rand()%10==0){
        speed=0;idle_until=t+3500+rand()%3600;
        transition_from_here(t,280);action_at=t;gaze=turn*.7f;
    }
}
static void chase(long t,float dt){
    if(t>=play_end){release_pet(t);return;}
    int a=pointer_x,b=pointer_y;
    float vx=a-x-40,vy=b-y-52,dist=hypotf(vx,vy);
    if(fabsf(vx)>23)direction=vx>0?1:-1;
    float target=clamp((dist-43)*5,0,186);
    if(direction*turn<0)target=0;
    speed+=clamp(target-speed,-1050*dt,780*dt);
    if(dist>1 && speed>1 && direction*turn>=0)travel(speed*vx/dist,speed*vy/dist,dt);
    look(t,dt);
}
static void animate(long t){
    float dt=clamp((t-last_frame)*.001f,.001f,.10f);
    last_frame=t;
    float age=(t-action_at)*.001f;
    if(t>blink_at+175)blink_at=t+2200+rand()%3400;
    next=t+33;
    if(drag && moved){
        drag_swing*=expf(-dt*5);
    }else switch(mode){
    case JET:{
        float f=unit((age-.13f)/1.65f);
        int target=limit(flight_x+direction*380,right);
        float peak=fminf(220,flight_y+10);
        int b=lroundf(mix(flight_y,ground(),ease(f))-peak*sinf(f*PI));
        place(lroundf(mix(flight_x,target,ease(f))),b);
        if(f>=1)land(t);
        break;
    }
    case FALL:case CHUTE:case BOOST:descend(t,dt);break;
    case LAND:{
        float rebound=unit((age-.12f)/.25f);
        place(x,ground()-lroundf(5*sinf(PI*rebound)));
        if(age>=.44f){enter(after_landing,t,210);after_landing=PARK;}
        break;
    }
    case HOP:{
        float f=unit((age-.11f)/.39f);
        place(x,base-lroundf(4*f*(1-f)*hop_height));
        if(age>=.66f){place(x,base);enter(prior,t,200);}
        break;
    }
    case PLAY:chase(t,dt);break;
    case ROAM:roam(t,dt);break;
    case PARK:look(t,dt);break;
    case WORK:next=t+50;break;
    case REST:break;
    }
    turn+=clamp(direction-turn,-dt*7.5f,dt*7.5f);
    if(!drag && t>transition+blend_ms && (mode==PARK || mode==REST ||
        (mode==ROAM && t<idle_until))){
        float cycle=fmodf(age,IDLE_SECONDS);
        int gesture=(cycle>1.2f && cycle<3.1f)||(cycle>6 && cycle<8.2f)||
            (cycle>8.9f && cycle<10.2f)||(cycle>10.9f && cycle<13)||
            (cycle>14 && cycle<16.6f)||(cycle>26 && cycle<29.7f);
        next=t+(mode==REST?210:gesture || t>=blink_at?40:95);
        if(mode!=REST && t<blink_at && next>blink_at)next=blink_at;
    }
    // Integrate in small substeps even on the low-frequency sleep timer.
    float target=shown.roll*12+shown.yaw*3+drag_swing*8;
    while(dt>0){
        float h=fminf(dt,.012f);
        antenna_v+=((target-antenna)*190-antenna_v*16)*h;
        antenna+=antenna_v*h;dt-=h;
    }

}
