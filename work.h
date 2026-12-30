// One four-second loop per activity. The live renderer keeps just the current
// pose, never a bank of frames. All coordinates are in desktop pixels.
typedef enum {
    LAPTOP, BOOK, NOTES, MUSIC, CARDS, MATHS, SKETCH, RESEARCH, TEA, LIST,
    TIMER, CODE, ACTIVITY_COUNT
} Activity;
static const struct { const char *name,*label; } activities[ACTIVITY_COUNT]={
    {"laptop","Type on laptop"},{"reading","Read a book"},
    {"notes","Take notes"},{"headphones","Listen to music"},
    {"flashcards","Study flashcards"},{"calculator","Use calculator"},
    {"sketch","Sketch a star"},{"research","Research"},
    {"tea","Sip tea"},{"checklist","Check off tasks"},
    {"timer","Wind a timer"},{"coding","Write code"}
};
enum { AUTO_WORK=-1, LOOP_MS=4000, ACTIVITY_MS=4*LOOP_MS };
static int work_choice=AUTO_WORK;
typedef struct { Activity id; float t,show; } Work;
static Work current_work(long t){
    long ms=t>action_at?t-action_at:0;
    int automatic=work_choice==AUTO_WORK;
    int id=automatic?(ms/ACTIVITY_MS)%ACTIVITY_COUNT:work_choice;
    float show=1;
    if(automatic){
        long pos=ms%ACTIVITY_MS;
        if(ms>=ACTIVITY_MS)show=ease(pos/340.f);
        show*=ease((ACTIVITY_MS-pos)/340.f);
    }
    if(blend_ms>0)show*=ease((t-transition)/(float)blend_ms);
    return (Work){id,(ms%LOOP_MS)/(float)LOOP_MS,show};
}
static float beat_at(float t,float cycles){return .5f-.5f*cosf(2*PI*t*cycles);}
static float page_turn(float t){return ease((t-.59f)/.32f);}
static float tea_lift(float t){return pulse(t,.12f,.86f,.235f);}
static Point lens(float t){return pt(40+11*sinf(t*2*PI),70-5*cosf(t*4*PI));}
static float task_step(float t){return 3*ease((t-.04f)/.82f);}
static Point task_point(int i){return pt(29,68+8*i);}
static Point check_tip(Point p,float f){
    Point q=offset(p,2,2);
    return f<.4f?between(p,q,f/.4f):between(q,offset(p,6,-3),(f-.4f)/.6f);
}
static Point star_point(int i){
    float a=i*4*PI/5;
    return pt(40+14*sinf(a),76-12*cosf(a));
}
static float star_step(float t){return 5*ease((t-.04f)/.72f);}
static Point star_tip(float t){
    float n=star_step(t);
    return between(star_point((int)n),star_point((int)n+1),n-(int)n);
}
// Pencil and ink use the same tip path. Lift between handwritten rows.
static Point pen_tip(float t){
    float n=3*ease((t-.025f)/.91f);
    int row=(int)fminf(n,2);
    float f=n-row,stroke=unit(f/.78f),back=row==2?0:ease((f-.78f)/.22f);
    return pt(29+20*(stroke-back),69+7*(row+back)+1.3f*sinf(stroke*10*PI)
              -5*sinf(PI*back));
}
static Point key_point(int i){
    static const int keys[]={0,4,2,7,3,5,8,1,0};
    int key=keys[i];
    return pt(31+9*(key%3),73+7*(key/3));
}
static void work_pose(Pose *p,Work w){
    float t=w.t,a=2*PI*t,breath=sinf(2*a),sway=sinf(a);
    float roll=.04f*sway,yaw=.11f*sway,bob=.75f*breath,pitch=2.25f;
    float shift=0,smile=.84f;
    Point left=pt(21,76),right_hand=pt(59,76);
    switch(w.id){
    case LAPTOP:case CODE:{
        float pause=pulse(t,.61f,.86f,.08f);
        float tapping=1-pause;
        shift=-4;yaw=.32f+.095f*sway;
        pitch=2.9f-2*pause;roll=.055f*breath-.11f*pause;
        bob+=1.5f*tapping+.55f*sinf(6*a);
        left=pt(19+3*breath,81-5*tapping*beat_at(t,9));
        right_hand=pt(31+2*sway,80-5*tapping*beat_at(t+.048f,10)-6*pause);
        break;
    }
    case BOOK:{
        float f=page_turn(t),turning=sinf(PI*f);
        yaw=.29f*sinf(2*a)-.22f*turning;
        roll=.07f*sinf(2*a-.55f);pitch+=.8f*breath;
        left=pt(18,75+breath);
        right_hand=between(pt(62,76),pt(60-35*f,67-8*turning),pulse(t,.50f,.995f,.09f));
        break;
    }
    case NOTES:case SKETCH:case LIST:{
        Point tip=pen_tip(t);
        if(w.id==SKETCH)tip=star_tip(t);
        if(w.id==LIST){
            float n=task_step(t);
            int i=(int)fminf(n,2);
            float f=n-i;
            tip=check_tip(task_point(i),unit(f/.62f));
            if(i<2)tip=between(tip,task_point(i+1),ease((f-.62f)/.38f));
        }
        left=pt(20,76+breath);right_hand=offset(tip,6,-7);
        float reset=ease((t-.94f)/.06f);
        Point start=w.id==SKETCH?star_point(0):w.id==LIST?task_point(0):pen_tip(0);
        right_hand=between(right_hand,offset(start,6,-7),reset);
        yaw=(right_hand.x-46)*.019f;roll=.105f+yaw*.25f;
        pitch=2.7f+.55f*breath;bob+=1.2f;break;
    }
    case MUSIC:
        roll=.19f*sway;pitch=.4f+breath;
        bob+=1.45f*cosf(4*a);shift=2.4f*sway;smile=1;
        p->closed=fmaxf(p->closed,pulse(t,.09f,.88f,.1f));
        left=pt(15+shift,47+3*breath);right_hand=pt(62,80-10*beat_at(t,4));break;
    case CARDS:{
        float answer=pulse(t,.43f,.90f,.065f);
        yaw=-.13f+.19f*answer;roll=-.17f+.27f*answer;
        bob-=2*answer;smile+=.16f*answer;
        left=pt(22,76-4*answer);right_hand=pt(58,76-4*answer);break;
    }
    case MATHS:{
        float n=t*8,f=n-(int)n;
        Point key=between(key_point((int)n),key_point((int)n+1),ease(f));
        right_hand=offset(key,0,-5*sinf(f*PI));
        left=pt(24,76);yaw=.02f*(key.x-40);roll=.08f*breath;
        bob+=.6f*cosf(8*a);break;
    }
    case RESEARCH:{
        Point q=lens(t);
        left=pt(19,79);right_hand=offset(q,10,12);
        shift=3*sway;yaw=.25f*sway;roll=-.12f*sway;pitch=3;
        bob+=2+1.1f*cosf(2*a);break;
    }
    case TEA:{
        float lift=tea_lift(t);
        left=pt(29,78-22*lift);right_hand=pt(51,78-22*lift);
        p->closed=fmaxf(p->closed,pulse(t,.34f,.64f,.07f));
        p->blush=pulse(t,.31f,.93f,.16f);
        pitch=1.8f-2*lift;roll*=.4f;yaw*=.2f;smile+=.16f*p->blush;break;
    }
    case TIMER:{
        float wind=sin(t*4*PI);
        left=pt(23,78);right_hand=pt(44+8*wind,61+3*wind*wind);
        yaw=.17f*wind;roll=.11f*wind;bob+=1.2f*wind;break;
    }
    case ACTIVITY_COUNT:break;
    }
    float show=w.show;
    p->chest=pt(40+shift*show,58+bob*show);
    p->hips=pt(40,76);p->pitch=pitch*show;p->smile=smile;
    p->yaw=yaw*show;p->roll=roll*show;
    for(int k=0;k<2;k++){
        float s=k?1:-1;
        p->feet[k]=pt(40+22*s,90);
        p->knees[k]=pt(40+16*s,77);
        p->hands[k]=between(pt(40+16*s,78),k?right_hand:left,show);
        p->elbows[k]=pt(p->chest.x+s*23,70+.38f*(p->hands[k].y-68));
    }
}

// Small rounded, shaded panels with an optional horizontal slant at the top.
static void panel(float x0,float y0,float x1,float y1,float radius,float slant,Color ink){
    if(y1<=y0 || x1<=x0)return;
    float r=fminf(radius,.5f*fminf(y1-y0,x1-x0));
    for(int j=iy(y0);j<=iy(y1);j++){
        float y=py(j),v=(y-y0)/(y1-y0);
        if(v<0 || v>1)continue;
        float dy=fmaxf(0,r-fminf(y-y0,y1-y));
        float shift=slant*(1-v),cut=r-sqrtf(fmaxf(0,r*r-dy*dy));
        float lo=x0+shift+cut,hi=x1+shift-cut;
        for(int i=ix(lo);i<=ix(hi);i++){
            float x=px(i);
            if(x<lo || x>hi)continue;
            float edge=fminf(fminf(x-lo,hi-x),fminf(y-y0,y1-y));
            float k=1.09f-.13f*v-.06f*(x-lo)/(x1-x0);
            if(edge<.8f)k*=y>y1-1 || x>hi-.8f?.72f:1.07f;
            buffer[j][i]=shade(ink,k);
        }
    }
}
static void sparkle(Point p,float r){
    line(offset(p,0,-r),offset(p,0,r),r*.24f,0xffdb65);
    line(offset(p,-r,0),offset(p,r,0),r*.24f,0xfff4bd);
}
static void check_mark(Point start,float f,float width){
    if(f<=0)return;
    Point q=check_tip(start,fminf(.4f,f));
    line(start,q,width,0x079875);
    if(f>.4f)line(q,check_tip(start,f),width,0x079875);
}
static void headphones(const Pose *p,Work w){
    float c=cosf(p->roll),s=sinf(p->roll);
    Point head=offset(p->skull,0,-30*(1-w.show));
    for(int layer=0;layer<2;layer++)for(int i=-56;i<=56;i++){
        float a=i*.029f;
        Point q=rotated(head,26*sinf(a),-23*cosf(a),c,s);
        if(!layer)egg(q,2.2f,2.2f,0x292749,0);
        else egg(offset(q,0,-1),.95f,.95f,0xba9cff,0);
    }
    for(int k=-1;k<=1;k+=2){
        Point ear=rotated(head,25*k,2,c,s);
        egg(ear,6.2f,10,0x242241,1);
        egg(offset(ear,k*1.8f,0),4.4f,8,0x926cee,1);
        egg(offset(ear,k*2.4f,0),2.4f,5,0x453779,1);
        line(offset(ear,k*2.6f,-1.6f),offset(ear,k*2.6f,1.6f),.8f,0x76fff0);
    }
    if(w.id==MUSIC)for(int k=0;k<2;k++){
        float f=fmodf(w.t*2+.5f*k,1),r=sinf(f*PI)*w.show;
        Point q=pt(k?71+2*cosf(f*PI):7+2*sinf(f*PI),31-21*f);
        Color ink=k?0xffbe5a:0x6af0de;
        egg(q,2.6f*r,1.9f*r,ink,0);
        line(offset(q,1.8f*r,0),offset(q,1.8f*r,-7*r),.85f*r,ink);
        line(offset(q,1.8f*r,-7*r),offset(q,5*r,-5*r),.88f*r,ink);
    }
}
static void leaf(float span,float lift,float y,Color paper){
    // The turning leaf narrows at the spine and rolls over to the other side.
    for(int i=ix(40+fminf(0,span));i<=ix(40+fmaxf(0,span));i++){
        float u=(px(i)-40)/span;
        if(u<0 || u>1)continue;
        float bend=sinf(PI*u),top=y-4*u-3*bend-lift*sqrtf(u);
        for(int j=iy(top);j<=iy(top+21);j++){
            float h=py(j)-top;
            Color col=h>19?0xb59d7f:paper;
            if(h<16 && h>4 && fmodf(h,3.3f)<.95f && u>.19f && u<.87f)
                col=h<6?0xd78763:0x91a3b6;
            buffer[j][i]=shade(col,.8f+.19f*ease(u*4)+.07f*bend);
        }
    }
}
static void open_book(Work w,float y){
    panel(15,y-4,65,y+23,3,0,0xa84e36);
    for(int k=-1;k<=1;k+=2){
        line(pt(40,y+22),pt(40+k*24,y+18),1.6f,0xed8d52);
        leaf(22*k,0,y,0xffedc7);
    }
    line(pt(40,y),pt(40,y+20),.55f,0xb28c69);
    float turn=page_turn(w.t);
    if(turn>0 && turn<1)leaf(22*cosf(PI*turn),9*sinf(PI*turn),y,0xfff7de);
    bar(pt(52,y+14),pt(52,y+24),1.7f,1.7f,0xe65149,0);
}
static void notebook(Work w,float y){
    int pad=w.id==SKETCH,task=w.id==LIST;
    panel(18,y,62,y+33,3,0,pad?0x7888aa:task?0xc2814b:0x8770cf);
    panel(21,y+2,59,y+30,1.6f,0,pad?0x19394d:0xfff4da);
    float clear=ease((w.t-.9f)/.1f);
    if(pad){
        float n=star_step(w.t);
        for(int j=0;j<n;j++){
            Point tip=between(star_point(j),star_point(j+1),unit(n-j));
            line(offset(star_point(j),0,y-60),offset(tip,0,y-60),1.4f,tint(0xffc441,0x19394d,clear));
        }
        if(n>=5)sparkle(pt(53,y+7),3*pulse(w.t,.76f,.99f,.09f));
        return;
    }
    if(task){
        panel(32,y-1,48,y+4,1.4f,0,0x506275);
        float n=task_step(w.t);
        for(int j=0;j<3;j++){
            Point q=offset(task_point(j),0,y-60);
            panel(27,q.y-3,34,q.y+3,.8f,0,0xd0dcd8);
            line(pt(39,q.y),pt(53-2*j,q.y),1,0x8796ab);
            check_mark(q,unit((n-j)/.62f),1.22f*(1-clear));
        }
    }else{
        for(int j=0;j<6;j++)bar(pt(24+6*j,y),pt(24+6*j,y+3),.9f,.9f,0x465067,1);
        for(int j=0;j<3;j++){
            float h=y+9+j*7;
            line(pt(25,h+2),pt(55,h+2),.45f,0xb7cbd8);
            if(w.id==NOTES){
                float n=unit((3*ease((w.t-.025f)/.91f)-j)/.78f);
                for(int i=0;i<40*n;i++){
                    float a=i/40.f,b=fminf(n,(i+1)/40.f);
                    line(pt(29+a*20,h+1.3f*sinf(10*PI*a)),pt(29+b*20,h+1.3f*sinf(10*PI*b)),.65f,tint(0x415893,0xfff4da,clear));
                }
            }else line(pt(26,h-1),pt(50+j*2,h-1),1,j==1?0xe0a344:0x7485a0);
        }
    }
}
static void calculator(float t,float y){
    panel(23,y,57,y+34,3,0,0x384369);
    panel(26,y+2,54,y+10,1,0,0x96e4c7);
    static const unsigned digits[]={63,6,91,79,102,109,125,7,127,111};
    static const int bars[][4]={{0,0,3,0},{3,0,3,2},{3,2,3,4},{0,4,3,4},{0,2,0,4},{0,0,0,2},{0,2,3,2}};
    for(int i=0;i<3;i++){
        unsigned mask=digits[((int)(8*t)*(i+3)+i)%10];
        for(int k=0;k<7;k++)if(mask&(1<<k)){
            const int *b=bars[k];Point q=pt(37+6*i,y+4);
            line(offset(q,b[0],b[1]),offset(q,b[2],b[3]),.56f,0x153d48);
        }
    }
    Point key=key_point((int)(t*8));
    for(int i=0;i<9;i++){
        Point q=pt(31+9*(i%3),y+14+7*(i/3));
        Color col=i%3==2?0xffaa4d:0xdde3ef;
        if(key.x==q.x && key.y==73+7*(i/3) && fmodf(t*8,1)<.23f)col=0x53ecd5;
        panel(q.x-3.4f,q.y-2.5f,q.x+3.4f,q.y+2.5f,1.1f,0,col);
    }
}
static void work_surface(const Pose *p,Work w){
    if(w.show<=0)return;
    float drop=40*(1-w.show);
    switch(w.id){
    case MUSIC:case CODE:headphones(p,w);
        if(w.id==MUSIC)break;
        // fall through
    case LAPTOP:
        panel(10,79+drop,65,92+drop,2,4,0x50637d);
        panel(10,78+drop,65,89+drop,2,4,0xb9cada);
        for(int j=0;j<2;j++)for(int i=0;i<5;i++){
            float a=15+5*i-j;
            panel(a,80+3*j+drop,a+4,82+3*j+drop,.6f,0,0x263850);
        }
        break;
    case BOOK:open_book(w,69+drop);break;
    case RESEARCH:case NOTES:case SKETCH:case LIST:notebook(w,60+drop);break;
    case MATHS:calculator(w.t,59+drop);break;
    case CARDS:
        panel(18,81+drop,55,93+drop,2,4,0x5977c2);
        panel(23,79+drop,60,90+drop,2,3,0xf1ba69);break;
    case TIMER:{
        Point center=pt(40,77+drop);
        egg(center,18,16,0xf35b4d,1);
        for(int i=-1;i<=1;i++)bar(offset(center,0,-14),offset(center,i*7,-18+3*abs(i)),2.4f,1.2f,0x72be65,1);
        egg(center,12,12,0xffebca,0);
        for(int i=0;i<12;i++){
            float a=i*PI/6;
            egg(offset(center,10*sinf(a),-10*cosf(a)),.78f,.78f,0x714741,0);
        }
        float a=w.t*2*PI;
        line(center,offset(center,8*sinf(a),-8*cosf(a)),1,0xdb4941);
        line(center,offset(center,-4,-3),1.25f,0x393747);
        egg(center,1.7f,1.7f,0x393747,0);break;
    }
    default:break;
    }
}
static void laptop(Work w,float drop){
    float y=65+drop;
    panel(33,y,70,y+27,3,5,0x34405a);
    panel(34,y+.5f,69,y+24.5f,2.4f,5,0x8098b5);
    line(pt(40,y+1.5f),pt(71,y+1.5f),.55f,0xd5e8fc);
    line(pt(13,y+24),pt(66,y+24),1,0x9bb4ce);
    power_icon(pt(54,y+12),5,0x7cfff6);
    if(w.id==CODE){
        float top=51+drop+1.2f*cosf(w.t*4*PI);
        panel(3,top,27,top+18,2,0,0x15263e);
        line(pt(5,top+2),pt(25,top+2),.85f,0x8567d5);
        line(pt(7,top+6),pt(10,top+9),.92f,0x62f5cd);
        line(pt(10,top+9),pt(7,top+12),.92f,0x62f5cd);
        for(int j=0;j<3;j++){
            float len=unit((w.t*4-j)*1.3f)*(j==1?7:10);
            if(len>0)line(pt(13,top+6+4*j),pt(13+len,top+6+4*j),.8f,j==1?0xffbe6e:0x83dedb);
        }
    }
}
static void mug(Work w,float drop){
    float lift=tea_lift(w.t),y=69+drop-22*lift;
    egg(pt(51,y+9),6,6.6f,0xffb357,0);
    egg(pt(51,y+9),3.4f,4,0x653b32,0);
    panel(29,y,51,y+20,5,0,0xf79449);
    egg(pt(40,y+1),11,3.8f,0xffedbf,0);
    egg(pt(40,y+1.5f),9,2.55f,0x6a3421,0);
    for(int k=-1;k<=1;k+=2)
        bar(pt(40+2*k,y+9),pt(40,y+13),2.4f,.8f,0xfff7e9,0);
    for(int k=0;k<2;k++){
        float f=fmodf(3*w.t+.5f*k,1);
        float r=.9f*sinf(f*PI)*(1-lift);
        for(int j=0;j<15;j++)
            egg(pt(36+7*k+1.25f*sinf(4*f+j*.29f),y-3-11*f-j*.44f),r,r,0xffedd3,0);
    }
}
static void work_front(const Pose *p,Work w){
    if(w.show<=0)return;
    float drop=40*(1-w.show);
    Point hand=p->hands[1];
    switch(w.id){
    case LAPTOP:case CODE:laptop(w,drop);break;
    case TEA:mug(w,drop);break;
    case NOTES:case LIST:case SKETCH:{
        Point tip=offset(hand,-6*w.show,7*w.show);
        Point end=offset(hand,7*w.show,-8*w.show);
        float tilt=ease((64-hand.y)/6);
        end=offset(end,2*tilt,4*tilt);
        line(tip,end,1.6f*w.show,w.id==SKETCH?0x91eeff:0xffb431);
        bar(tip,offset(tip,2,-2.4f),.5f,1.6f,0x513944,0);
        line(end,offset(end,-1.5f,1.9f),1.63f,w.id==SKETCH?0x5298cd:0xe26c70);
        egg(hand,2.9f,2.6f,0x23717b,1);break;
    }
    case CARDS:{
        float answer=pulse(w.t,.43f,.90f,.065f);
        float h=11*fabsf(cosf(PI*answer)),y=74+drop-4*answer;
        panel(22,y-h,58,y+h,2,0,answer>.5f?0x65e4bf:0xffcd69);
        if(h>1)panel(24,y-h+1,56,y+h-1,1.5f,0,0xfff6df);
        if(h>7){
            if(answer>.5f){
                line(pt(33,y),pt(38,y+5),1.9f,0x12966c);
                line(pt(38,y+5),pt(47,y-5),1.9f,0x12966c);
            }else{
                for(int i=0;i<=21;i++){
                    float a=-2.9f+i*.2f;
                    egg(pt(40+4*cosf(a),y-3+3.4f*sinf(a)),1.25f,1.25f,0x654a98,0);
                }
                line(pt(41,y),pt(40,y+2),1.2f,0x654a98);
                egg(pt(40,y+5.6f),1.45f,1.45f,0x654a98,0);
            }
        }
        break;
    }
    case RESEARCH:{
        Point q=offset(lens(w.t),0,drop);
        bar(offset(q,6,7),offset(q,14,16),2.7f,2.5f,0x483850,1);
        egg(q,10,10,0x254961,1);
        egg(q,8.2f,8.2f,0x96e6ee,0);
        for(int i=-1;i<=1;i++){
            float x=2*sinf(w.t*2*PI);
            line(offset(q,x-4,i*3.7f),offset(q,x+4,i*3.7f),1,i?0x5398ad:0xf19554);
        }
        line(offset(q,-5,0),offset(q,-2,-5),1.12f,0xf1ffff);
        egg(hand,2.8f,2.6f,0x23717b,1);break;
    }
    default:break;
    }
}
