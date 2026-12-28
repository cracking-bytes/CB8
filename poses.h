// The face is sampled on a rounded surface. Yaw moves the eyes more than
// the outline. Roll pivots the skull and the antenna around the neck.
static int phase,stepping,scared,tick,canopy;
static long blink_at,blink_end,idle_until;
static float gaze,velocity,fall_y;
static int rescue,flight_x,flight_y;
static long launch;
static int ground(void){return bottom>4?bottom-4:0;}
static float wave(void){return sinf(tick*.55f);}

static void ink(int a,int b,unsigned color){
    if(a<0||a>=W||b<0||b>=H)return;
    unsigned char *p=walking[b][a];
    p[0]=color>>16;p[1]=color>>8;p[2]=color;p[3]=255;
}
static void head(float roll,float yaw,int bob,int blink,int afraid){
    float c=cosf(roll),s=sinf(roll);
    for(int j=0;j<90;j++)for(int i=0;i<W;i++){
        float u=i-(mode==PLAY?29:37),v=j-43-bob;
        if(v<-25)u+=.13f*(-25-v)*sinf(tick*.55f-.9f);
        float px=37+c*u+s*v,py=43-s*u+c*v;
        if(py<0 || py>56 || px<1 || px>77)continue;
        float nx=(px-37)/27,ny=(py-34)/23;
        float depth=1-nx*nx-ny*ny;
        int a=lroundf(px-yaw*10*fmaxf(0,depth)),b=lroundf(py);
        if(a<0||a>=W)continue;
        const unsigned char *p=rgba+4*(b*W+a);
        if(p[3]<115 || (b>34 && p[2]>p[0]))continue;
        int ex=a-(a<36?25:46),ey=b-(a<36?34:32);
        if(blink && ex*ex+ey*ey<=30){
            p=rgba+4*((b+9)*W+a);
            if(abs(ex)<=4 && ey==1-ex*ex/10){
                ink(i,j,0x44291e);continue;
            }
        }
        if(afraid && (a-35)*(a-35)*2+(b-38)*(b-38)<=10){
            ink(i,j,b>=40?0xff8891:0x321921);continue;
        }
        if(mode==HOP && abs(a-35)<=3 && b>=36 && b<=39){
            ink(i,j,b==38-(a-35)*(a-35)/4?0x39281d:0xefcc8a);continue;
        }
        memcpy(walking[j][i],p,4);
    }
}
static void rocket(int side){
    int a=40+side*15;
    oval(a,65,6,12,.6f,0);
    for(int j=-9;j<=10;j++)for(int i=-4;i<=4;i++){
        unsigned color=abs(j)==6?0x55ffff:i<0?0x57728a:0x304259;
        ink(a+i,65+j,color);
    }
    int len=10+(tick*7+side*3+5)%9;
    for(int j=0;j<len;j++)for(int i=-5;i<=5;i++){
        if(abs(i)*len<=5*(len-j))
            ink(a+i,76+j,abs(i)*len<2*(len-j)?0xfff9bc:j<7?0xffb139:0xff6331);
    }
}
// A low diagonal trot. Opposite paws travel together, with a brief
// suspension between contacts. At rest the paws remain planted as he looks up.
static void trot(int blink){
    int bounce=stepping?phase%4==2?4:phase%4==0?0:2:0;
    for(int near=0;near<=1;near++){
        if(near){
            oval(51,69-bounce,22,13,1.12f,0);
            oval(61,66-bounce,12,12,1,0);
        }
        for(int rear=0;rear<=1;rear++){
            int k=(phase+4*(near^rear))%8;
            float angle=k*.785398f;
            int joint=(rear?61:35)+(near?3:-3);
            float paw=joint+(stepping?8*cosf(angle):0);
            float up=stepping?fmaxf(0,8*sinf(angle)):0;
            limb(joint,69-bounce,joint+(rear?5:-5),80-up,paw,90-up,5.6f,near?1.14f:.66f);
        }
    }
    float look=stepping?-.6f:.95f*sinf(tick*.17f);
    int dip=stepping?17-bounce:18+roundf(4*wave());
    head(.12f+.23f*look,look,dip,blink,0);
}
static void pose(long t){
    float w=wave();
    int blink=t<blink_end;
    int panic=(drag && moved && scared)||mode==FALL;
    int held=drag && moved;
    if(mode==PLAY && !held){
        memset(walking,0,sizeof walking);
        trot(blink);
        return;
    }
    if(stepping && !held){
        walk_frame(phase);
        head(.075f*sinf(phase*.7854f),-.62f+.13f*w,phase%4==2?-1:phase%4==0?1:0,blink,0);
        return;
    }
    memset(walking,0,sizeof walking);
    int nap=mode==REST && !held,land=mode==LAND && !held;
    int fly=mode==JET || mode==BOOST;
    int bob=nap?12+(int)roundf(w):land?step<3?6:2:panic?(tick%2)*2:1+(int)roundf(w);
    int top=54+bob;
    float tilt=.12f+.08f*w;
    if(nap)tilt=-.34f;
    if(panic)tilt=.16f*sinf(tick*1.9f);
    if(mode==CHUTE)tilt=.16f*w;
    if(fly)tilt=-.14f;
    if(mode==HOP)tilt=.2f*w;
    for(int side=-1;side<=1;side+=2){
        float kick=side*w;
        float foot=40+side*9,heel=90;
        if(nap || land){foot+=side*6;heel=89;}
        if(held || mode==FALL || mode==CHUTE || fly || mode==HOP){
            foot+=side*4+w*5;heel=85+kick*5;
            if(panic){foot+=side*5;heel=81+side*8*sinf(tick*1.7f);}
        }
        limb(40+side*6,top+19,foot,heel-7,foot,heel,6,1);
        if(fly)rocket(side);
    }
    oval(40,top+10,10,14,1,0);
    oval(40,top+15,12,nap?10:13,1.16f,0);
    oval(40,top+8,3,3,1,1);oval(40,top+8,2,2,1,0);
    oval(40,top+6,.85f,2,1,1);
    head(tilt,panic?0:gaze,bob,nap||land||(!panic&&blink),panic);
    for(int side=-1;side<=1;side+=2){
        float hand=40+side*(17+2*w),height=top+17,elbow=top+10;
        if(held){hand+=side*4;height+=side*w*5;}
        if(panic || mode==HOP || mode==CHUTE){
            hand=40+side*29;height=48+side*w*(panic?11:3);elbow=63;
        }else if(fly){hand=40+side*25;height=61+side*w*4;}
        else if(nap){hand=40+side*4;height=top+16;}
        else if(!held && !stepping && tick%80<10 && side==1 && !land){
            hand=68+4*w;height=49+5*w;
        }
        limb(40+side*8,top+5,40+side*19,elbow,hand,height,4.6f,1.1f);
    }
    if(nap){
        for(int k=0;k<2;k++){
            int a=60+k*8,b=26-10*k-(tick%5);
            for(int n=0;n<6;n++){ink(a+n,b,0xafffff);ink(a+n,b+5,0xafffff);ink(a+5-n,b+n,0xafffff);}
        }
    }
    if(panic){
        for(int j=0;j<9;j++)for(int i=-1;i<=1;i++)
            if(j!=6)ink(69+i,15+j,0xff7356);
    }
}
