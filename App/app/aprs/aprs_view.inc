/* Compact APRS position/Weather/message rendering helpers.
 * Included by aprs_ui.c, uses the resident font/symbol drawing routines.
 * No new static RAM, no writes to the APRS vault and no RF/ADC access. */
#include "aprs_view_assets.h"

/* Same fixed-point navigation as GeoNav (centi-arcseconds, whole-degree
 * cosine table, equirectangular radio-range approximation). */
static uint32_t view_abs(int32_t x){return x<0?(uint32_t)-x:(uint32_t)x;}
static uint32_t view_sqrt(uint32_t n)
{
    uint32_t root=0,bit=1u<<30;
    while(bit>n)bit>>=2;
    while(bit){if(n>=root+bit){n-=root+bit;root=(root>>1)+bit;}else root>>=1;bit>>=2;}
    return root;
}
static int32_t view_cosine(uint16_t d)
{
    uint16_t c; FW_ASSETS_Read(view_cos+d,&c,sizeof(c));return c;
}
static int32_t view_sine(uint16_t d)
{
    d%=360;
    bool neg=d>=180;
    if(neg)d-=180;
    if(d>90)d=180-d;
    int32_t s=view_cosine(90-d);return neg?-s:s;
}
static bool view_home(int32_t *lat,int32_t *lon)
{
    if(!APRS_PositionValid(&gAprsSettings))return false;
    const uint8_t *d=gAprsSettings.position;
    int32_t a=(d[0]*10+d[1])*360000L+(d[2]*1000+d[3]*100+d[4]*10+d[5])*60L;
    int32_t b=(d[6]*100+d[7]*10+d[8])*360000L+(d[9]*1000+d[10]*100+d[11]*10+d[12])*60L;
    *lat=gAprsSettings.hemisphere&1?-a:a;*lon=gAprsSettings.hemisphere&2?-b:b;return true;
}
static bool view_navigation(const geonav_handoff_t *target,uint32_t *metres,uint16_t *heading)
{
    int32_t lat,lon;
    if(!view_home(&lat,&lon))return false;
    int32_t n=target->lat_cas-lat,e=target->lon_cas-lon;
    if(e>64800000L)e-=129600000L;else if(e<-64800000L)e+=129600000L;
    uint16_t deg=(view_abs(lat/2+target->lat_cas/2)+180000u)/360000u;
    uint32_t unit=1;while(view_abs(n)/unit>30000||view_abs(e)/unit>30000)unit*=10;
    n/=(int32_t)unit;e/=(int32_t)unit;e=e*view_cosine(deg)/1000;
    uint32_t an=view_abs(n),ae=view_abs(e),mn=an<ae?an:ae,mx=an>ae?an:ae;
    uint32_t t=mx?(mn<<12)/mx:0;
    uint32_t a=(450u*t+((156u*t*(4096u-t))>>12)+2048u)>>12;
    if(ae>an)a=900-a;
    if(n<0)a=1800-a;
    if(e<0)a=3600-a;
    *heading=((a+5)/10)%360;
    uint32_t cas=view_sqrt(an*an+ae*ae)*unit;
    *metres=(cas/450u)*139u+((cas%450u)*139u+225u)/450u;
    return true;
}
static void view_segment(int16_t x,int16_t y,int16_t tx,int16_t ty)
{
    int16_t dx=tx>x?tx-x:x-tx,dy=ty>y?y-ty:ty-y;
    int16_t sx=x<tx?1:-1,sy=y<ty?1:-1,err=dx+dy;
    for(;;){
        UI_DrawPixelBuffer(gFrameBuffer,x,y,true);
        if(x==tx&&y==ty)return;
        int16_t d=2*err;
        if(d>=dy){err+=dy;x+=sx;}
        if(d<=dx){err+=dx;y+=sy;}
    }
}
static void view_arrow(uint16_t heading)
{
    const uint8_t cx=109,cy=30;
    /* Use the same cosine data for the arrow, keeping it inside the
       inner dotted range ring so labels are never overwritten. */
    int16_t x=cx+(int16_t)(view_sine(heading)*8/1000);
    int16_t y=cy-(int16_t)(view_sine(heading+90u)*7/1000);
    view_segment(cx,cy,x,y);
    for(int16_t d=-35;d<=35;d+=70){
        uint16_t a=(heading+360+d)%360;
        int16_t ax=cx+(int16_t)(view_sine(a)*4/1000);
        int16_t ay=cy-(int16_t)(view_sine(a+90)*4/1000);
        view_segment(ax,ay,x,y);
    }
}
static void view_compass(uint16_t heading)
{
    uint8_t column[35];
    for(uint8_t page=0;page<4;page++){
        FW_ASSETS_Read(view_dial+page*35,column,sizeof(column));
        for(uint8_t x=0;x<35;x++)for(uint8_t bit=0;bit<8;bit++)
            if(column[x]&(1u<<bit))UI_DrawPixelBuffer(gFrameBuffer,92+x,16+page*8+bit,true);
    }
    view_arrow(heading);
}
static void view_coord(char *b,int32_t value,bool lon)
{
    uint32_t v=(view_abs(value)+30)/60; /* nearest 1/100 minute */
    snprintf(b,34,lon?"LON %c%03u %02u.%02u'":"LAT %c%02u %02u.%02u'",
             value<0?(lon?'W':'S'):(lon?'E':'N'),(unsigned)(v/6000),(unsigned)(v/100%60),(unsigned)(v%100));
}
static void view_position(const geonav_handoff_t *target,const uint8_t *p,bool mic,
                          const uint8_t *end,char *b,bool preview)
{
    uint32_t metres;uint16_t heading;
    bool nav=view_navigation(target,&metres,&heading);
    if(nav){
        if(metres<1000)snprintf(b,34,"%um",(unsigned)metres);
        else if(metres<100000)snprintf(b,34,"%u.%ukm",(unsigned)(metres/1000),(unsigned)(metres/100%10));
        else snprintf(b,34,"%ukm",(unsigned)((metres+500)/1000));
        tiny(b,0,17);
        snprintf(b,34,"%03u",(unsigned)heading);
        tiny(b,52,17);
        for(uint8_t x=0;x<3;x++)for(uint8_t y=0;y<3;y++)
            if(x!=1||y!=1)UI_DrawPixelBuffer(gFrameBuffer,65+x,17+y,true);
        view_compass(heading);
    }else tiny("QTH NOT SET",0,17);
    view_coord(b,target->lat_cas,false);tiny(b,0,23);
    view_coord(b,target->lon_cas,true);tiny(b,0,29);
    if(p){
        bool c=!mic&&compressed_position(p);
        symbol_preview(p[mic?7:c?0:8],p[mic?6:c?9:18],73,17);
        const uint8_t *comment=p+(mic?8:c?13:19);
        /* Keep text left of compass. Preview has no footer, so use a third
           full-width row below the compass. RAW preserves the complete text. */
        for(uint8_t i=0;i<(preview?3:2)&&comment<end;i++){
            unsigned width=nav&&i<2?23:32,n=end-comment;
            if(n>width)n=width;
            memcpy(b,comment,n);b[n]=0;
            tiny(b,0,i==2?49:35+i*5);comment+=n;
        }
    }
}
static int view_digits(const uint8_t *p,unsigned n)
{
    int v=0;while(n--){if(*p<'0'||*p>'9')return -1;v=v*10+*p++-'0';}return v;
}
typedef struct {int16_t temp,humidity,wind,dir;uint16_t pressure;uint8_t flags;} ViewWX;
enum {WX_TEMP=1,WX_HUM=2,WX_WIND=4,WX_DIR=8,WX_PRESS=16};
/* Only recognize complete fields at the beginning of the weather report.
 * '...' and spaces are missing data. Do not scan free-text comments. */
static bool view_weather_parse(const uint8_t *p,const uint8_t *end,ViewWX *w)
{
    memset(w,0,sizeof(*w));
    if(end-p>=7&&p[3]=='/'){
        int d=view_digits(p,3),s=view_digits(p+4,3);
        if(d>=0&&d<=360){w->dir=d;w->flags|=WX_DIR;}
        if(s>=0){w->wind=(s*1609+500)/1000;w->flags|=WX_WIND;}
        p+=7;
    }
    while(p<end){
        uint8_t tag=*p++,n;
        switch(tag){case 'h':n=2;break;case 'b':n=5;break;
        case 'c':case 's':case 'g':case 't':case 'r':case 'p':case 'P':case 'L':case 'l':n=3;break;
        default:return w->flags!=0;}
        if(end-p<n)break;
        bool neg=tag=='t'&&p[0]=='-';
        int v=view_digits(p+neg,n-neg);p+=n;
        if(v<0)continue;
        if(neg)v=-v;
        switch(tag){
        case 't':{int t=(v-32)*50;w->temp=(t+(t<0?-4:4))/9;w->flags|=WX_TEMP;break;}
        case 'h':w->humidity=v?v:100;w->flags|=WX_HUM;break;
        case 'c':if(v<=360){w->dir=v;w->flags|=WX_DIR;}break;
        case 's':w->wind=(v*1609+500)/1000;w->flags|=WX_WIND;break;
        case 'b':if(v>0&&v<=65535){w->pressure=v;w->flags|=WX_PRESS;}break;
        }
    }
    return w->flags!=0;
}
static void view_weather(const ViewWX *w,char *b,uint8_t table,uint8_t code)
{
    if(w->flags&WX_TEMP){
        unsigned a=view_abs(w->temp);snprintf(b,34,"%s%u.%u C",w->temp<0?"-":"",a/10,a%10);
    }else strcpy(b,"-- C");
    tiny(b,0,18);tiny("TEMP",0,24);
    if(w->flags&WX_HUM)snprintf(b,34,"%u%%",(unsigned)w->humidity);else strcpy(b,"--%");
    tiny(b,61,18);tiny("HUMIDITY",61,24);
    if(w->flags&WX_WIND)snprintf(b,34,"WIND %ukm/h",(unsigned)w->wind);else strcpy(b,"WIND --");
    tiny(b,0,33);
    if(w->flags&WX_DIR){snprintf(b,34,"%03u deg",(unsigned)w->dir);tiny(b,74,33);}
    if(w->flags&WX_PRESS)snprintf(b,34,"PRESS %u.%uhPa",w->pressure/10u,w->pressure%10u);
    else strcpy(b,"PRESS --");
    tiny(b,0,39);symbol_preview(table,code,112,18);
}
