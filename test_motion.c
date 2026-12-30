// Deterministic checks for individual poses and motion between frames.
// No display server required.
#include <assert.h>
#include <stdio.h>
#include "motion.h"

static void frame(long t){
    animate(t);render(t);
    assert(x>=0 && x<=right && y>=0 && y<=bottom);
    assert(isfinite(shown.skull.x) && isfinite(shown.skull.y));
    // The neck must keep a solid connection even as shoulders and head turn.
    assert(hypotf(shown.skull.x-shown.chest.x,shown.skull.y-shown.chest.y)<19);
    for(int j=0;j<=16;j++){
        Point q=between(shown.chest,shown.skull,j/16.f);
        for(int u=-5;u<=5;u++)assert(buffer[iy(q.y)][ix(q.x+u)]);
    }
    assert(next>=t);
}
static void planted(int state,int dir){
    mode=state;
    speed=state==ROAM?51:170;
    direction=turn=dir;
    int stride=state==ROAM?32:40;
    float planted_x=0,forepaw_x=0;
    for(int i=0;i<=stride/2;i++){
        gait=(float)i/stride;
        Pose p=target_pose(1000);
        float foot=p.feet[0].x+dir*i;
        if(!i)planted_x=foot;
        if(state==PLAY){
            float hand=p.hands[1].x+dir*i;
            if(!i)forepaw_x=hand;
            assert(fabsf(hand-forepaw_x)<.01f);
            assert(fabsf(p.hands[1].y-90.5f)<.01f);
        }
        assert(fabsf(foot-planted_x)<.01f);
        assert(fabsf(p.feet[0].y-90)<.01f);
    }
}
static void drop(int height,State expected){
    drag=moved=0;
    place(200,ground()-height);
    last_frame=10000;release_pet(last_frame);
    int saw=0,opening_frames=0;
    for(long t=10033;t<18000 && mode!=PARK;t+=33){
        frame(t);
        if(mode==expected)saw=1;
        if(mode==CHUTE && opening>0 && opening<1)opening_frames++;
        if(mode==CHUTE || mode==BOOST)assert(mode==expected);
    }
    assert(saw && mode==PARK && y==ground());
    if(expected==CHUTE)assert(opening_frames>=4);
}
int main(void){
    right=720;bottom=504;pointer_x=100;pointer_y=460;
    for(int dir=-1;dir<=1;dir+=2){
        planted(ROAM,dir);planted(PLAY,dir);
    }
    enter(PARK,1000,0);last_frame=1000;blink_at=1300;
    place(360,ground());frame(1033);
    assert(shown.smile>.4f && shown.smile<1);
    float closed=0;
    for(long t=1066;t<=2000;t+=33){
        float old=shown.yaw;
        if(t>=1500)pointer_x=700;
        frame(t);
        assert(fabsf(shown.yaw-old)<.55f);
        closed=fmaxf(closed,shown.closed);
    }
    assert(closed>.9f && shown.closed==0 && shown.yaw>.9f);
    enter(REST,2000,360);
    for(long t=2000;t<2500;t+=33){
        float old=shown.skull.y;frame(t);
        assert(fabsf(shown.skull.y-old)<2.5f);
    }
    assert(shown.closed==1);
    enter(PARK,2500,0);
    for(int j=0;j<IDLE_SECONDS*25;j++){
        frame(2500+40*j);
        for(int k=0;k<2;k++){
            Point h=shown.hands[k];
            assert(buffer[iy(h.y)][ix(h.x)]);
        }
    }
    drag=moved=scared=1;
    for(int i=0;i<60;i++){
        drag_swing=sinf(i*.3f);
        frame(35000+i*33);
    }
    scared=0;
    drop(45,FALL);drop(84,FALL);drop(85,BOOST);drop(229,BOOST);
    drop(230,CHUTE);drop(500,CHUTE);
    puts("Foot contacts, smooth turns, blink, sleep and drop thresholds passed");
}
