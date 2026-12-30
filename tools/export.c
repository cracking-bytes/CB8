// Offline sampler of the desktop rig. One process per action keeps its initial
// conditions independent of the previous action, including the gait clock.
#include <stdio.h>
#define CB8_EXPORT
#include "../motion.h"

static const char *clip;
static int is(const char *name){return !strcmp(clip,name);}
static int group(const char *name){return !strncmp(clip,name,strlen(name));}

static void output(void){
    // Check the actual rendered pixels along a 10 px bridge between the
    // shoulder line and the skull, including all tween frames.
    for(int v=0;v<=16;v++){
        Point q=between(shown.chest,shown.skull,v/16.f);
        for(int u=-5;u<=5;u++)if(!buffer[iy(q.y)][ix(q.x+u)]){
            fprintf(stderr,"Missing neck contact in %s\n",clip);
            exit(2);
        }
    }
    enum { STEP=SCALE/2 };
    unsigned char frame[(H+EXTRA)*2][W*2][4]={0};
    for(int j=0;j<(H+EXTRA)*2;j++)for(int i=0;i<W*2;i++){
        unsigned r=0,g=0,b=0,n=0;
        for(int v=0;v<STEP;v++)for(int u=0;u<STEP;u++){
            Color c=buffer[j*STEP+v][i*STEP+u];
            if(c){r+=c>>16;g+=(c>>8)&255;b+=c&255;n++;}
        }
        if(n){
            unsigned char *p=frame[j][i];
            p[0]=r/n;p[1]=g/n;p[2]=b/n;p[3]=255*n/(STEP*STEP);
        }
    }
    printf("%d %d\n",x,y);
    if(fwrite(frame,1,sizeof frame,stdout)!=sizeof frame)exit(1);
}

int main(int argc,char **argv){
    if(argc!=3)return 2;
    clip=argv[1];
    int count=atoi(argv[2]);
    long start=100000;
    right=1300;bottom=504;place(600,ground());
    pointer_x=x+40;pointer_y=y+34;
    last_frame=action_at=start;blink_at=start+60000;
    direction=strstr(clip,"right")?1:-1;turn=direction;
    mode=PARK;play_end=start+20000;
    if(group("focus"))deadline=start+60000;
    if(group("work-")){
        for(int k=0;k<ACTIVITY_COUNT;k++)if(!strcmp(clip+5,activities[k].name))
            work_choice=k;
        if(work_choice==AUTO_WORK || count*40!=LOOP_MS)return 2;
        mode=WORK;deadline=start+60000;blink_at=start+2460;
        // Warm up the antenna spring for a clean wrap to frame zero.
        action_at=last_frame=start-LOOP_MS;
        for(long t=action_at;t<start;t+=40){animate(t);render(t);}
    }
    if(is("blink"))blink_at=start+240;
    if(is("wave"))action_at-=1100;
    if(is("curious"))action_at-=3500;
    if(is("wink"))action_at-=8800;
    if(is("love"))action_at-=13800;
    if(is("yawn"))action_at-=18200;
    if(is("shy"))action_at-=21800;
    if(is("dance"))action_at-=25800;
    if(is("stretch"))action_at-=6000;
    if(is("scratch"))action_at-=10800;
    if(is("sleep") || is("wake"))mode=REST;
    if(is("landing"))mode=LAND;
    if(is("pickup") || is("swing") || is("scared") || is("catch") || group("drop")){
        drag=moved=1;scared=is("scared") || is("catch") || is("drop-parachute");
        y-=scared?300:is("drop-short")?55:130;
    }
    render(start);
    if(is("nap"))enter(REST,start,370);
    if(is("wake"))enter(PARK,start,220);
    if(is("hop")){prior=PARK;base=y;hop_height=24;enter(HOP,start,90);}
    if(group("jetpack-")){flight_x=x;flight_y=y;enter(JET,start,190);}
    if(group("drop") || is("catch")){drag=moved=0;release_pet(start);}
    if(group("turn-")){mode=ROAM;turn=-direction;place(direction==1?0:right,ground());direction=-direction;}
    if(is("chase-turn") || is("crouch"))enter(PLAY,start,250);
    if(is("fall"))mode=FALL;
    if(is("parachute")){mode=CHUTE;opening=1;}
    if(is("braking"))mode=BOOST;
    for(int i=0;i<count;i++){
        long t=start+40*i;
        if(is("look"))pointer_x=640+roundf(132*sinf(i*2*PI/count));
        if(is("swing"))drag_swing=.9f*sinf(i*2*PI/count);
        if(is("catch") && i==18){drag=moved=scared=1;enter(PARK,t,125);}
        if(is("chase-turn")){pointer_x=i<18?150:1150;pointer_y=y+52;}
        if(is("crouch")){pointer_x=x+40;pointer_y=y+52;}
        if(group("walk-") || group("focus-walk-") || group("run-")){
            // Complete one exact stride in place, recording the translation
            // separately. No random stops or incidental blinks in a cycle.
            mode=group("run-")?PLAY:ROAM;
            speed=mode==PLAY?125:50;
            gait=(float)i/count;
            x=600+direction*lroundf(gait*(mode==PLAY?40:32));
        }else if(is("fall") || is("parachute") || is("braking")){
            // Sustained poses, independent of the finite descent clips.
            antenna=2*sinf(i*2*PI/count);
        }else if(is("idle") || is("focus-idle")){
            action_at=t;
            animate(t);
        }else animate(t);
        // Match the joint targets at the seam, without cross-fading pixels.
        // Leave one-shot actions and the distance-driven gait untouched.
        if(is("look"))gaze=.96f*sinf(i*2*PI/count);
        if(i>=count-9 && (is("idle") || is("focus-idle") || is("look") ||
                          is("pickup") || is("swing") || is("scared") || is("fall") ||
                          is("braking") || is("parachute") || is("sleep"))){
            source=target_pose(t-40*count);
            transition=start+count*40;blend_ms=-360;
            float f=ease((count-i)/9.f);
            antenna*=f;
        }
        render(t);output();
    }
    return fflush(stdout)!=0;
}
