/* All drawing is clipped to the active RGB565 strip. */
static const uint16_t ink=RGB(16,20,38), paper=0xffff, indigo=RGB(224,21,97);
static const uint8_t ripple[]={
12,13,13,14,14,15,15,16,17,17,18,18,19,19,20,20,20,21,21,22,22,22,23,23,23,23,23,24,24,24,24,24,24,24,24,24,24,24,23,23,23,23,23,22,22,22,21,21,20,20,20,19,19,18,18,17,17,16,15,15,14,14,13,13,12,11,11,10,10,9,9,8,7,7,6,6,5,5,4,4,4,3,3,2,2,2,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,2,2,2,3,3,4,4,4,5,5,6,6,7,7,8,9,9,10,10,11,11};
static void wash(TftBus *t,int x,int y,int w,int h,unsigned light,int waves) {
    int left=canvas_x>x ? canvas_x:x,right=canvas_x+canvas_w<x+w?canvas_x+canvas_w:x+w;
    for(int i=left;i<right;i++){
        int dx=(i-x)*320/w-160, r=dx<0?-dx:dx;
        /* White center, 32% indigo at the edges, quantized for RGB565. */
        unsigned alpha=r*82u/160u;
        uint16_t c=RGB(255-156*alpha/256,255-164*alpha/256,255);
        fill(t,i,y,1,h,color_mix(bg,c,light));
        if(waves) for(int j=0;j<7;j++){
            int phase=(i-x)*128/w+3*j;
            int py=y+h*(44+2*j+ripple[phase&127])/100;
            if(py>=canvas_y && py<canvas_y+canvas_h)
                fill(t,i,py,1,1,color_mix(bg,color_mix(c,indigo,4),light));
        }
    }
}
static void tile(TftBus *t,int x,int y,int w,int h,uint16_t color){
    for(int j=0;j<h;j++){
        int edge=j<h-1-j?j:h-1-j;
        int pad=edge==0?4:edge==1?2:edge<4?1:0;
        fill(t,x+pad,y+j,w-2*pad,1,color);
    }
}
static void chip(TftBus *t,int x,int i,const char *label){
    tile(t,x,208,19,19,ink);
    tile(t,x,206,19,19,lane_color[i]);
    text(t,x+7,212,keys[i],1,ink);
    text(t,x+24,212,label,1,ink);
}
static const uint16_t pink=RGB(251,27,127),cyan=RGB(0,236,234),night=RGB(17,13,43);
static const uint16_t signal_bg=0xffff,signal_dim=RGB(53,46,88);
static const uint16_t mode_color[3]={RGB(0,173,132),RGB(225,21,90),RGB(129,55,230)};
static void slash_panel(TftBus*t,int x,int y,int w,int h,int sl,uint16_t c){
    int lo=canvas_y>y?canvas_y:y,hi=canvas_y+canvas_h<y+h?canvas_y+canvas_h:y+h;
    for(int r=lo;r<hi;r++)fill(t,x+sl*(y+h-r-1)/h,r,w,1,c);
}
enum { STRIPE_PERIOD=44+14+30+63+10+8 };
static unsigned title_shift, title_hidden;
static void candy_shifted(TftBus*t,int full,int shift){
    static const uint16_t colors[]={RGB(55,18,146),RGB(116,32,241),RGB(255,206,28),RGB(255,30,137),RGB(14,11,46),RGB(0,231,238)};
    static const int widths[]={44,14,30,63,10,8};
    for(int r=canvas_y;r<canvas_y+canvas_h;r++){
        int x=-(r*3/4+37+shift)%STRIPE_PERIOD;
        for(int k=0;x<320;k=(k+1)%6){fill(t,x,r,widths[k],1,colors[k]);x+=widths[k];}
        if(!full && r>28 && r<207)fill(t,0,r,320,1,paper);
        if(!full && r>=29 && r<80)fill(t,0,r,80-r,1,colors[0]);
        if(!full && r>=105 && r<207){
            int w=(r-105)/2;
            fill(t,320-w,r,w,1,pink);
            fill(t,330-w,r,w>10?w-10:0,1,night);
            fill(t,340-w,r,w>20?w-20:0,1,cyan);
        }
        if(!full && r>=29 && r<170){
            int w=(170-r)/5;fill(t,0,r,w,1,pink);fill(t,0,r,w/2,1,night);
        }
        if(full)fill(t,0,r,51-r/2>0?51-r/2:0,1,colors[0]);
    }
    for(int y=5;y<65;y+=8)for(int x=4;x<60;x+=8)if(full?x+y/2<50:y>=30&&x+y<77)fill(t,x,y,3,3,paper);
}
static void candy(TftBus*t,int full){candy_shifted(t,full,0);}
static void signal_background(TftBus*t){candy(t,0);}
static void signal_card(TftBus *t,int x,int y,int w,int h,uint16_t c){
    if(y+h+5<=canvas_y || y>=canvas_y+canvas_h)return;
    tile(t,x,y+3,w,h,RGB(225,224,245));tile(t,x,y,w,h,c);
}
static void card(TftBus *t,int x,int y,int w,int h,uint16_t c){signal_card(t,x,y,w,h,c);}
static void fit_text(TftBus *t,int x,int y,int w,const char *name,int scale,uint16_t c){
    while(scale>1 && (int)text_width(name,scale)>w)scale--;
    text(t,x+(w-(int)text_width(name,scale))/2,y,name,scale,c);
}
static void footer(TftBus *t,const char *cta,int speed){
    group_at(2,-1);
    fill(t,0,205,320,35,paper);fill(t,0,235,320,5,pink);
    chip(t,14,0,"");chip(t,36,1,"MOVE");
    if(speed){chip(t,102,2,"");chip(t,124,3,speed==2?"CHANGE":"SPEED");}
    else chip(t,102,2,"BACK");
    tile(t,198,206,108,21,ink);
    centered_at(t,252,213,cta,1,paper);
}
static unsigned accent_offset(unsigned elapsed,unsigned span){
    unsigned phase=elapsed/64u%32u,q=phase<16?phase:31-phase;
    return span*q*q*(45u-2u*q)/3375u;
}
/* Keep the title and credit on a solid field, clear of the diagonal trim.
   Use the most balanced word break that fits both lines in 296 pixels. */
static void intro_edges(TftBus *t,unsigned ms){
    fill(t,0,29,320,2,cyan);
    fill(t,0,207,320,2,pink);
    int offset=(int)accent_offset(ms,272);
    fill(t,offset,29,48,2,paper);
    fill(t,272-offset,207,48,2,paper);
}

/* Only the two accent lines move after the common intro settles. */
static void intro_motion(TftBus *t,unsigned ms){
    for(int y=29;y<=207;y+=178){
        begin_patch(0,y,320,2);
        intro_edges(t,ms);
        send_patch(t);
        if(paint_failed)return;
    }
}
static void intro_track(TftBus *t,const GameFrame *f,unsigned ms){
    const GameTrack *track=&game_tracks[f->track];
    const char *name=track->title, *credit=track->author, *second=track->author2;
    int n=0,cut=0;
    while(name[n])n++;
    if(n>12){
        int best=n;
        for(int i=1;i<n-1;i++)if(name[i]==' '){
            int longest=i>n-i-1?i:n-i-1;
            if(longest<best){cut=i;best=longest;}
        }
    }
    char first[50];
    if(cut>0 && cut<(int)sizeof first){
        for(int i=0;i<cut;i++)first[i]=name[i];
        first[cut]=0;
    }else cut=0;
    const char *top=cut?first:name,*bottom=cut?name+cut+1:"";
    int size=5;
    while(size>1 && (text_width(top,size)>296 || text_width(bottom,size)>296))--size;
    int height=7*size, block=cut?2*height+7:height;
    int center=credit[0]?84:98;
    int y=center-block/2;
    candy(t,1);
    fill(t,0,29,320,180,night);
    intro_edges(t,ms);
    group_at(0,-1);
    centered(t,y,top,size,paper);
    if(cut)centered(t,y+height+7,bottom,size,paper);
    group_at(1,1);
    if(credit[0]){
        int scale=text_width(credit,2)+text_width(second,2)+12<=296?2:1;
        int width=(int)text_width(credit,scale);
        int gap=second[0]?6*scale:0;
        int x=(320-width-gap-(int)text_width(second,scale))/2;
        text(t,x,133,credit,scale,cyan);
        if(second[0])text(t,x+width+gap,133,second,scale,cyan);
    }
    group_at(2,-1);
    unsigned mode=f->song<3?f->song:2;
    char level[3],bpm[4];
    digits(level,track->modes[mode]->stars,2);
    digits(bpm,track->bpm,3);
    slash_panel(t,34,163,132,31,10,mode_color[mode]);
    slash_panel(t,170,163,106,31,10,paper);
    int left=105-((int)text_width(song_modes[mode],2)+34)/2;
    text(t,left,172,song_modes[mode],2,paper);
    text(t,left+(int)text_width(song_modes[mode],2)+12,172,level,2,paper);
    text(t,188,172,"BPM",2,ink);
    text(t,234,172,bpm,2,ink);
}
static void song_tile(TftBus*t,unsigned index,int offset){
    canvas_x-=offset;
    for(int i=0;i<3;i++){
        group_at(motionEntering?2-i:i,1);
        if(GAME_TRACK_COUNT==1 && i!=1)continue;
        unsigned id=(index+i+GAME_TRACK_COUNT-1)%GAME_TRACK_COUNT;int y=43+i*48,active=i==1;
        const char *title=game_tracks[id].title;
        int x=active?5:21;
        slash_panel(t,x,y,296-x,42,13,active?pink:night);
        if(active)slash_panel(t,x+3,y+3,290-x,36,13,paper);
        number(t,x+17,y+14,id+1,2,2,active?mode_color[1]:cyan);
        int scale=active && text_width(title,3)<235?3:2;
        if(text_width(title,2)>226){
            int n=0,cut=0;while(title[n])n++;
            for(int j=1;j<=17 && j<n;j++)if(title[j]==' ' && n-j<=19){
                int width=j>n-j-1?j:n-j-1;
                if(!cut || width<(cut>n-cut-1?cut:n-cut-1))cut=j;
            }
            if(cut && n-cut<=19){
                char part[19];for(int k=0;k<cut;k++)part[k]=title[k];part[cut]=0;
                fit_text(t,x+46,y+5,226,part,2,active?night:paper);
                fit_text(t,x+46,y+22,226,title+cut+1,2,active?night:paper);
            }else fit_text(t,x+46,y+17,226,title,1,active?night:paper);
        }else fit_text(t,x+46,y+(42-7*scale)/2,226,title,scale,active?night:paper);
    }
    group_at(1,-1);
    const GameTrack *s=&game_tracks[index];
    slash_panel(t,22,184,272,20,6,night);
    int size=s->author2[0] || text_width(s->author,2)>174 ? 1:2;
    text(t,29,size==2?187:190,s->author,size,paper);
    if(s->author2[0])text(t,116,190,s->author2,1,paper);
    int bx=s->author[0]?209:119;
    number(t,bx,187,s->bpm,3,2,cyan);text(t,bx+42,187,"BPM",2,cyan);
    canvas_x+=offset;
}
static void title_button(TftBus*t){
    slash_panel(t,74,187,159,33,13,cyan);
    slash_panel(t,78,190,151,27,13,night);
    centered(t,197,"PRESS START",2,paper);
}
/* A short lift settles on the same 32 ms clock as the scene flight.
   The selected value is always live, even on rapid direction changes. */
static unsigned lift, sweep_phase;
static uint32_t focus_start;
static void focus_reset(void){
    lift=0; sweep_phase=~0u;
}
static void title_scene(TftBus*t){
    candy_shifted(t,1,title_shift);group_at(1,1);
    for(int y=canvas_y;y<canvas_y+canvas_h;y++){
        int x=(85-y)*7;
        if(y>=85)x=0;
        int end=y<135?320:320-(y-135)*7;
        if(y>=40 && y<180 && end>x)fill(t,x,y,end-x,1,night);
    }
    group_at(0,-1);
    slash_panel(t,66,10,181,23,7,night);centered(t,18,"4 KEY RHYTHM GAME",1,paper);
    group_at(1,1);
    title_wordmark(t,2);title_wordmark(t,1);title_wordmark(t,0);
    group_at(2,-1);
    if(!title_hidden)title_button(t);
}
static void title_motion(TftBus*t,unsigned elapsed){
    /* Start after the entrance. One stripe period takes 8.45 seconds. */
    unsigned tick=elapsed>512 ? (elapsed-512)/50 : 0;
    unsigned shift=0;
    unsigned hidden=prompt_hidden(tick*50u); /* 900 ms on, 400 ms off, including the frame. */
    if(shift==title_shift && hidden==title_hidden)return;
    title_hidden=hidden;
    title_shift=shift;
    for(int y=187;y<220;y+=WIPE_ROWS){
        begin_patch(74,y,172,220-y<WIPE_ROWS?220-y:WIPE_ROWS);
        title_scene(t);
        send_patch(t);
        if(paint_failed){title_hidden=!hidden;return;}
    }
}
static void duo_screen(TftBus *t,const GameFrame *f){
    const GameTrack *s=&game_tracks[f->track];
    if(f->state==GAME_TITLE){
        title_scene(t);return;
    }
    signal_background(t);
    group_at(0,-1);
    fill(t,0,0,320,29,night);
    slash_panel(t,-12,0,181,28,14,mode_color[1]);
    if(f->state==GAME_TRACK_SELECT){
        text(t,10,7,"MUSIC SELECT",2,paper);
        number(t,242,7,f->track+1,2,2,paper);text(t,268,7,"/",2,paper);number(t,280,7,GAME_TRACK_COUNT,2,2,paper);
        song_tile(t,f->track,0);footer(t,"START SELECT",0);return;
    }
    text(t,11,7,"DIFFICULTY",2,paper);
    if(f->autoplay)text(t,192,7,"AUTO PLAY",2,cyan);
    group_at(1,1);
    fill(t,0,37,320,28,night);
    fit_text(t,0,44,320,s->title,2,paper);
    for(int i=0;i<3;i++){
        group_at(motionSign>0?i:2-i,1);
        int x=4+i*103,focus=f->menu_cursor==i,y=focus?72-(int)lift:83,h=focus?89:68;
        slash_panel(t,x,y,90,h,14,mode_color[i]);
        if(!focus)slash_panel(t,x+3,y+3,84,h-6,14,night);
        centered_at(t,x+54,y+(focus?13:8),song_modes[i],2,paper);
        char value[3];digits(value,s->modes[i]->stars,2);
        centered_at(t,x+43,y+(focus?40:32),value,4,paper);
        char grade[]={f->best_rank[i]?f->best_rank[i]:'-',0};
        int by=y+(focus?43:35);
        fill(t,x+70,by,16,20,night);
        text(t,x+73,by+3,grade,2,grade[0]=='S'?RGB(255,215,48):cyan);

    }
    group_at(2,-1);
    text(t,9,165,"SPEED",2,night);number(t,76,165,f->speed,2,2,night);
    text(t,135,165,"BEST",2,night);number(t,193,165,f->best,7,2,night);
    for(int i=0;i<2;i++){
        int x=104+i*112,active=f->menu_cursor==GAME_MENU_OPTIONS+i;
        int rise=active?(int)lift:0;
        slash_panel(t,x-48,183-rise,90,19,6,active?mode_color[1]:night);
        centered_at(t,x,189-rise,i?"BACK":"OPTIONS",1,paper);
    }
    footer(t,f->menu_cursor<3?"START PLAY":"START OK",f->menu_cursor<3);
}
static void calibration_screen(TftBus *t,const GameFrame *f){
    int done=f->cal_count==CAL_TAPS;
    candy(t,1);
    group_at(0,-1);
    slash_panel(t,-12,0,211,28,12,indigo);
    text(t,12,7,"CALIBRATION",2,paper);
    fill(t,0,32,320,198,night);
    group_at(1,1);
    if(!done){
        centered(t,45,f->cal_ready?"TAP A OR B TO THE BEAT":"LISTEN FOR 4 BEATS",2,paper);
        slash_panel(t,55,78,198,49,12,f->cal_pulse?cyan:signal_dim);
        centered(t,92,f->cal_ready?"TAP":"READY",3,f->cal_pulse?night:paper);
        char count[]="00 / 16";digits(count,f->cal_count,2);count[2]=' ';
        centered(t,141,count,2,cyan);
        for(int i=0;i<CAL_TAPS;i++)fill(t,33+i*16,166,13,8,i<f->cal_count?cyan:signal_dim);
    }else if(f->cal_unstable){
        centered(t,74,"UNEVEN TAPS",3,pink);
        centered(t,122,"PRESS D TO RETRY",2,paper);
    }else{
        centered(t,47,f->cal_limited?"OFFSET LIMIT":"SUGGESTED OFFSET",2,paper);
        int ms=f->cal_suggested;
        char v[]="+00MS";v[0]=ms<0?'-':'+';
        digits(v+1,ms<0?-ms:ms,2);v[3]='M';
        centered(t,82,v,5,cyan);
        slash_panel(t,54,140,200,36,12,indigo);
        centered(t,151,"START APPLY",2,paper);
    }
    group_at(2,-1);
    centered(t,200,"C CANCEL   D RETRY",2,paper);
}
enum { OPTION_Y=34, OPTION_STEP=24 };
static void signal_options(TftBus *t,const GameFrame *f){
    signal_background(t);
    group_at(0,-1);
    fill(t,0,0,320,30,night);text(t,14,8,"OPTIONS",2,paper);

    const char *labels[]={"AUTO PLAY","MASTER VOL","TIMING","SCROLL SPEED","CALIBRATION","LIMITER","BACK"};
    for(int i=0;i<=OPTION_BACK;i++){
        group_at(motionEntering?2-i/3:i/3,1);
        int y=OPTION_Y+i*OPTION_STEP,sel=f->menu_cursor==i;
        if(sel)y-=(int)lift;
        uint16_t fg=sel?paper:ink;
        signal_card(t,14,y,292,21,sel?indigo:paper);
        text(t,24,y+3,labels[i],2,fg);
        if(i==OPTION_BACK)continue;
        if(i==OPTION_LIMITER){
            text(t,f->limiter_off?260:272,y+3,f->limiter_off?"OFF":"ON",2,fg);
            continue;
        }
        if(i==OPTION_CALIBRATE){
            text(t,f->volume?236:200,y+3,f->volume?"START":"VOL ZERO",2,fg);
            continue;
        }
        char value[9]={0};
        if(i==OPTION_AUTOPLAY){text(t,f->autoplay?272:260,y+3,f->autoplay?"ON":"OFF",2,fg);}
        else{
            if(i==OPTION_VOLUME){digits(value,f->volume,3);value[3]='%';}
            if(i==OPTION_TIMING){value[0]=f->timing_ms<0?'-':'+';digits(value+1,f->timing_ms<0?-f->timing_ms:f->timing_ms,2);value[3]='M';value[4]='S';}
            if(i==OPTION_SPEED){digits(value,f->speed,2);value[2]='/';value[3]='1';value[4]='5';}
            text(t,294-(int)text_width(value,2),y+3,value,2,sel?paper:indigo);
            if(i==OPTION_VOLUME || i==OPTION_SPEED){
                int max=i==OPTION_VOLUME?10:15,level=i==OPTION_VOLUME?f->volume/10:f->speed;
                for(int k=0;k<max;k++)fill(t,170+k*4,y+7,3,7,k<level?(sel?paper:indigo):color_mix(sel?indigo:paper,signal_dim,2));
            }
        }
    }
    footer(t,"START SELECT",2);
}
/* Right align real values, without zero padding on short charts. */
static void result_value(TftBus*t,int edge,int y,unsigned value,int scale,uint16_t color){
    char buf[8];
    digits(buf,value,7);
    const char *p=buf;
    while(*p=='0' && p[1])++p;
    text(t,edge-(int)text_width(p,scale),y,p,scale,color);
}
static void signal_result(TftBus *t,const GameFrame *f){
    const uint16_t gold=RGB(255,215,48),mint=RGB(48,247,189),rose=RGB(255,80,137);
    const uint16_t accent=f->failed?rose:f->accuracy>=950?gold:mint;
    unsigned mode=f->song<3?f->song:2;
    candy(t,1);
    group_at(0,-1);
    slash_panel(t,-16,0,133,26,12,indigo);
    text(t,12,6,"RESULT",2,paper);
    slash_panel(t,162,0,170,26,12,night);
    text(t,182,6,song_modes[mode],2,paper);
    number(t,283,6,game_tracks[f->track].modes[mode]->stars,2,2,cyan);
    fill(t,0,29,320,26,night);
    fit_text(t,0,35,320,game_tracks[f->track].title,2,paper);
    group_at(1,motionSign);
    fill(t,0,55,320,149,night);
    if(f->detail){
        const char *names[]={"FAST","ON TIME","SLOW"};
        unsigned counts[]={f->fast,f->timed_hits-f->fast-f->slow,f->slow};
        uint16_t colors[]={cyan,mint,rose};
        for(int i=0;i<3;i++){
            int x=4+105*i;
            slash_panel(t,x,63,95,62,7,RGB(42,34,82));
            fill(t,x+7,63,95,3,colors[i]);
            centered_at(t,x+53,73,names[i],2,colors[i]);
            char n[5];digits(n,counts[i],4);
            const char *v=n;while(*v=='0' && v[1])++v;
            centered_at(t,x+49,96,v,3,paper);
        }
        group_at(2,-motionSign);
        text(t,15,136,"AVG OFFSET",2,cyan);
        if(f->timed_hits){
            int m=f->mean_ms;
            text(t,m<=-100 || m>=100?216:m<=-10 || m>=10?228:240,136,m<0?"-":m>0?"+":" ",2,paper);
            result_value(t,263,136,m<0?-m:m,2,paper);
            text(t,277,136,"MS",2,paper);
        }else text(t,278,136,"--",2,paper);
        fill(t,14,158,292,2,signal_dim);
        text(t,15,169,"VS BEST",2,cyan);
        if(f->previous_best){
            int d=(int)f->score-(int)f->previous_best;
            int x=282;
                for(int n=d<0?-d:d;n>=10;n/=10)x-=12;
                text(t,x,169,d<0?"-":d>0?"+":" ",2,d<0?rose:mint);
            result_value(t,305,169,d<0?-d:d,2,d<0?rose:mint);
        }else text(t,278,169,"--",2,paper);
        centered(t,192,"ON TIME  UNDER 20 MS",1,mint);
    }else{
        slash_panel(t,4,60,108,95,13,RGB(78,51,165));
        slash_panel(t,4,57,108,95,13,accent);
        char rank[]={f->accuracy>=950?'S':f->accuracy>=850?'A':'B',0};
        if(f->failed){
            centered_at(t,68,73,"FAIL",4,night);
            centered_at(t,65,111,f->failed==FAIL_ACCURACY?"80% TO CLEAR":"STOPPED",1,night);
        }else{
            centered_at(t,69,62,rank,6,night);
            if(f->full_combo)centered_at(t,63,113,f->good?"FULL COMBO":"ALL PERFECT",1,night);
            else centered_at(t,63,109,"CLEAR",2,night);
        }
        char pct[7];digits(pct,f->accuracy/10,3);pct[3]='.';pct[4]='0'+f->accuracy%10;pct[5]='%';pct[6]=0;
        centered_at(t,60,131,pct+(f->accuracy<100?2:f->accuracy<1000?1:0),2,night);
        group_at(2,-motionSign);
        text(t,136,60,"SCORE",2,cyan);
        const char *tag=f->autoplay?(f->attract?"DEMO PLAY":"AUTO PLAY"):f->new_record?"NEW RECORD":"";
        if(*tag){
            slash_panel(t,220,58,83,17,6,gold);
            centered_at(t,264,63,tag,1,night);
        }
        result_value(t,308,81,f->score,4,paper);
        fill(t,135,114,173,2,signal_dim);
        text(t,135,121,"BEST",2,cyan);result_value(t,308,121,f->best,2,paper);
        text(t,135,140,"MAX COMBO",2,cyan);result_value(t,308,140,f->max_combo,2,paper);
        group_at(1,-1);
        const char *names[]={"PERFECT","GOOD","MISS"};
        const unsigned counts[]={f->perfect,f->good,f->miss};
        const uint16_t colors[]={mint,gold,rose};
        for(int i=0;i<3;i++){
            int x=4+105*i;
            slash_panel(t,x,161,96,39,7,RGB(42,34,82));
            slash_panel(t,x+7,161,96,2,0,colors[i]);
            centered_at(t,x+53,167,names[i],2,colors[i]);
            char n[5]; digits(n,counts[i],4);
            const char *p=n;while(*p=='0' && p[1])++p;
            centered_at(t,x+50,184,p,2,paper);
        }
    }
    group_at(2,-1);
    fill(t,0,208,320,32,night);
    if(!f->autoplay){
        text(t,10,217,"C",2,cyan);
        text(t,27,217,f->detail?"SCORE":"STATS",2,paper);
    }
    text(t,104,217,"D",2,cyan);text(t,121,217,"RETRY",2,paper);
    text(t,194,217,"START",2,cyan);text(t,258,220,"SELECT",1,paper);

}
/* Only two scanlines change at rest. Keep the accent off text and
   out of the song-list rectangle while the list is moving. */
static void focus_sweep(TftBus *t,const GameFrame *f,unsigned elapsed){
    elapsed=0;
    unsigned phase=elapsed/64u%32u;
    if(phase==sweep_phase)return;
    int x=184,y=26,w=120;
    uint16_t base=night;
    if(f->state==GAME_MENU){
        int i=f->menu_cursor;
        if(i<3){x=12+103*i;y=157-(int)lift;w=74;base=mode_color[i];}
        else{x=64+112*(i-3);y=199-(int)lift;w=76;base=mode_color[1];}
    }else if(f->state==GAME_OPTIONS){
        x=24;y=OPTION_Y+18+OPTION_STEP*f->menu_cursor-(int)lift;w=272;base=indigo;
    }else if(f->state==GAME_RESULT){
        x=44;y=235;w=232;base=night;
    }
    int pos=x+(int)accent_offset(elapsed,w-24);
    begin_patch(x,y,w,2);
    fill(t,x,y,w,2,base);
    fill(t,pos,y,6,2,color_mix(base,cyan,4));
    fill(t,pos+8,y,16,2,cyan);
    send_patch(t);
    if(!paint_failed)sweep_phase=phase;
}
static void focus_redraw(TftBus *t,const GameFrame *f,int x,int y,int w,int end){
    for(;y<end && !paint_failed;y+=WIPE_ROWS){
        begin_patch(x,y,w,end-y<WIPE_ROWS?end-y:WIPE_ROWS);
        if(f->state==GAME_CALIBRATION)calibration_screen(t,f);
        else if(f->state==GAME_OPTIONS)signal_options(t,f);
        else if(f->state==GAME_RESULT)signal_result(t,f);
        else duo_screen(t,f);
        send_patch(t);
    }
}
static void redraw_choice(TftBus *t,const GameFrame *f,int i){
    if(i<3)focus_redraw(t,f,4+i*103,70,104,161);
    else focus_redraw(t,f,56+112*(i-3),181,96,203);
}
static void focus_update(TftBus *t,const GameFrame *f,uint32_t now){
    int opt=f->state==GAME_OPTIONS,i=f->menu_cursor;
    int moved=i!=previous.menu_cursor;
    int changed=moved || f->speed!=previous.speed || f->autoplay!=previous.autoplay ||
        (opt?(f->limiter_off!=previous.limiter_off || f->volume!=previous.volume || f->timing_ms!=previous.timing_ms ):f->best!=previous.best);
    if(changed)focus_start=now;
    unsigned age=now-focus_start;
    unsigned next=0;
    (void)age;
    if(changed || next!=lift){
        lift=next;sweep_phase=~0u;
        if(opt){
            /* Several inputs can arrive between frames or during entry.
               Repaint every affected row, including values no longer focused. */
            for(int row=0;row<=OPTION_BACK;row++){
                int dirty=row==i || (moved && row==previous.menu_cursor);
                switch(row){
                case OPTION_AUTOPLAY:dirty|=f->autoplay!=previous.autoplay;break;
                case OPTION_LIMITER:dirty|=f->limiter_off!=previous.limiter_off;break;
                case OPTION_VOLUME:dirty|=f->volume!=previous.volume;break;
                case OPTION_TIMING:dirty|=f->timing_ms!=previous.timing_ms;break;
                case OPTION_SPEED:dirty|=f->speed!=previous.speed;break;
                case OPTION_CALIBRATE:dirty|=(f->volume==0)!=(previous.volume==0);break;
                }
                if(dirty){
                    int y=OPTION_Y+OPTION_STEP*row;
                    focus_redraw(t,f,14,y-2,292,y+OPTION_STEP);
                }
            }
        }else{
            if(moved)redraw_choice(t,f,previous.menu_cursor);
            redraw_choice(t,f,i);
            if(changed)focus_redraw(t,f,0,164,320,179);
            if((i<3)!=(previous.menu_cursor<3))focus_redraw(t,f,0,205,320,229);
            if(f->autoplay!=previous.autoplay)focus_redraw(t,f,184,7,136,21);
        }
    }
    if(!paint_failed)focus_sweep(t,f,now-scene_started);
}
/* Repaint text over its original panel in one pass, without a blank frame. */
static void refresh_picker(TftBus *t,const GameFrame *f){
    focus_redraw(t,f,242,7,22,21);
    for(int i=0;i<3;i++){
        int x=i==1?5:21,y=43+48*i;
        focus_redraw(t,f,x+17,y+14,22,y+28);
        focus_redraw(t,f,x+46,y+5,226,y+36);
    }
    focus_redraw(t,f,29,187,258,201);
}
