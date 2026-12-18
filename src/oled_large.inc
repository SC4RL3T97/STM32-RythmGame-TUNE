/* 128 x 64. Keep all captions at least 14 pixels high. */
static void pair_large(uint8_t *p,const char *a,const char *b){
    int sa=4,sb=4;
    while(sa>2 && text_width(a,sa)>124)--sa;
    while(sb>2 && text_width(b,sb)>124)--sb;
    oled_center(p,a,(30-7*sa)/2,sa);
    oled_center(p,b,33+(30-7*sb)/2,sb);
}
static void large_status(uint8_t *p,const GameFrame *f,unsigned elapsed){
    char n[12];
    if(f->lesson){
        if(f->state==GAME_INTRO){pair_large(p,"TUTORIAL","START/SKIP");return;}
        const char *label[]={"TAP","CHORD","HOLD"};
        const char *hint[]={"ON LINE","TOGETHER","KEEP DOWN"};
        unsigned i=f->lesson<=3?f->lesson-1:2;
        pair_large(p,label[i],hint[i]);return;
    }
    switch(f->state){
    case GAME_SPLASH_BOOT:pair_large(p,"TUNE","ARCADE");break;
    case GAME_SPLASH_PROJECT:pair_large(p,"STM32","PROJECT");break;
    case GAME_TITLE:
        oled_center(p,"TUNE",3,5);
        oled_center(p,"START",40,3);break;
    case GAME_MENU:
        if(f->menu_cursor<GAME_MENU_OPTIONS){
            char level[]="LV 00";digits(level+3,f->stars,2);
            pair_large(p,song_modes[f->menu_cursor],level);
        }else pair_large(p,f->menu_cursor==GAME_MENU_OPTIONS?"OPTIONS":"BACK","START");
        break;
    case GAME_CALIBRATION:
        if(f->cal_count<CAL_TAPS){
            digits(n,f->cal_count,2);n[2]='/';n[3]='1';n[4]='6';n[5]=0;
            pair_large(p,f->cal_ready?"TAP A/B":"LISTEN",n);
        }else if(f->cal_unstable)pair_large(p,"UNEVEN","D RETRY");
        else{
            int ms=f->cal_suggested;
            n[0]=ms<0?'-':'+';
            digits(n+1,ms<0?-ms:ms,2);n[3]='M';n[4]='S';n[5]=0;
            pair_large(p,"OFFSET",n);
        }
        break;
    case GAME_OPTIONS:
        switch(f->menu_cursor){
        case OPTION_AUTOPLAY:pair_large(p,"AUTO PLAY",f->autoplay?"ON":"OFF");break;
        case OPTION_LIMITER:pair_large(p,"LIMITER",f->limiter_off?"OFF":"ON");break;
        case OPTION_VOLUME:
            digits(n,f->volume,3);n[3]='%';n[4]=0;
            pair_large(p,"MASTER",n+(f->volume<10?2:f->volume<100?1:0));break;
        case OPTION_TIMING:{
            int t=f->timing_ms;n[0]=t<0?'-':'+';
            digits(n+1,t<0?-t:t,2);n[3]='M';n[4]='S';n[5]=0;
            pair_large(p,"TIMING",n);break;}
        case OPTION_CALIBRATE:pair_large(p,"CALIBRATE",f->volume?"START":"VOL ZERO");break;
        case OPTION_SPEED:
            digits(n,f->speed,2);n[2]='/';n[3]='1';n[4]='5';n[5]=0;
            pair_large(p,"SPEED",n+(f->speed<10));break;
        default:pair_large(p,"BACK","START");break;
        }break;
    case GAME_PAUSE:pair_large(p,"PAUSED",f->menu_cursor==0?"RESUME":f->menu_cursor==1?"RETRY":"SELECT");break;
    case GAME_CELEBRATE:
        if(f->celebrate_tier==CELEBRATE_CLEAR)oled_center(p,"CLEAR",18,4);
        else if(f->celebrate_tier==CELEBRATE_FULL_COMBO)pair_large(p,"FULL","COMBO");
        else pair_large(p,"ALL","PERFECT");
        break;
    case GAME_RESULT:{
        char rank[]="RANK S";
        rank[5]=f->accuracy>=950?'S':f->accuracy>=850?'A':f->accuracy>=700?'B':f->accuracy>=500?'C':'D';
        oled_center(p,f->failed==FAIL_ACCURACY?"FAIL":f->failed?"STOPPED":rank,0,3);
        oled_line(p,5,23,118);
        digits(n,f->score,7);oled_center(p,n,26,3);
        digits(n,f->accuracy/10,3);n[3]='.';n[4]='0'+f->accuracy%10;n[5]='%';n[6]=0;
        oled_center(p,n+(f->accuracy<100?2:f->accuracy<1000?1:0),48,2);break;}
    default:oled_ready_render(p,elapsed);break;
    }
}
static void large_title(uint8_t *p,unsigned track,unsigned area){
    /* Preserve the exact catalogue spelling, including both hyphens. */
    if(track>=GAME_TRACK_COUNT)return;
    const char *title=game_tracks[track].title;
    char l[3][11]={{0}};
    int count=0;
    while(*title && count<3){
        int len=0,split=0;
        while(title[len] && len<10){
            if(title[len]==' ')split=len;
            if(title[len]=='-' && !split && len>0 && title[len-1]!=' ')split=len+1;
            ++len;
        }
        /* Break on a word only if the suffix fits in the remaining lines. */
        if(title[len] && title[len]!=' ' && split){
            int suffix=split,rest=0;
            while(title[suffix]==' ')++suffix;
            while(title[suffix+rest])++rest;
            if(rest<=(2-count)*10)len=split;
        }
        for(int i=0;i<len;i++)l[count][i]=title[i];
        ++count;title+=len;
        while(*title==' ')++title;
    }
    for(int i=0;i<count;i++){
        int scale=count==3?2:4;
        while(scale>2 && text_width(l[i],scale)>124)--scale;
        int height=count==1?4:count==2 && scale==2?3:scale;
        if(height>(int)area/(7*count))height=area/(7*count);
        int y=(2*i+1)*(int)area/(2*count)-height*7/2;
        int x=(128-(int)text_width(l[i],scale))/2;
        oled_scaled(p,l[i],x,y,scale,height);
    }
}
