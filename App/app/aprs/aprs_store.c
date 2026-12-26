/* SPDX-License-Identifier: Apache-2.0 */
#include "aprs_store.h"
#include "driver/py25q16.h"
#include "driver/crc.h"
#include "gogufw_storage.h"
#include "frequencies.h"
#include <string.h>
#include <stddef.h>

#define BANK_BYTES 8192u
#define BANK_MAGIC 0x41505232u /* v0.2.3 header */
#define RECORD_MAGIC 0x41505332u /* v0.2.3 SMS */
#define ITEMS (APRS_INBOX_MAX+APRS_SENT_MAX)
#define EMPTY UINT16_MAX
typedef struct {uint32_t magic,generation,order; APRS_Settings settings; uint8_t tone,volume; uint16_t crc;} BankHeader;
typedef struct {uint32_t magic; uint8_t item,reserved[3]; APRS_Message message; uint16_t crc;} Record;
#define RECORD_START 256u
#define RECORD_STRIDE 128u
#define RECORDS ((BANK_BYTES-RECORD_START)/RECORD_STRIDE)
_Static_assert(sizeof(APRS_Message)==92&&offsetof(APRS_Message,order)==88&&offsetof(APRS_Message,peer)==3,"v0.2.3 SMS layout");
_Static_assert(sizeof(APRS_Settings)==128&&offsetof(APRS_Settings,path)==14&&offsetof(APRS_Settings,filter_schema)==122&&offsetof(APRS_Settings,frequency_khz)==124,"v0.2.3 settings layout");
_Static_assert(sizeof(BankHeader)==144&&offsetof(BankHeader,crc)==142,"v0.2.3 header");
_Static_assert(sizeof(Record)==104&&offsetof(Record,message)==8&&offsetof(Record,crc)==100,"v0.2.3 record");

_Static_assert(RECORDS>ITEMS,"journal compact capacity");
_Static_assert(GOGU_APRS_VAULT_BASE==GOGU_MSG_VAULT_BASE+0x4000u,"legacy FSK reserved");
_Static_assert(GOGU_APRS_VAULT_BASE+2*BANK_BYTES==GOGU_APRS_LOG_BASE,"vault/log collision");
_Static_assert(GOGU_APRS_LOG_END==GOGU_MSG_VAULT_END && GOGU_APRS_LOG_END==GOGU_GUARD_BASE,"log boundary");
APRS_Settings gAprsSettings;
uint8_t gAprsCallTone,gAprsCallVol;
static APRS_Log packet_log;
static uint16_t offsets[ITEMS],next_record;
static uint32_t orders[ITEMS],born[ITEMS],generation,next_order,bank,log_boot_sequence;
static bool initialized,valid_bank,writable,log_ready,log_boot_known;
extern uint32_t SCHEDULER_GetTick10ms(void);
uint32_t APRS_ClockSeconds(void){return SCHEDULER_GetTick10ms()/100u;}
static uint16_t age_since(uint32_t start){uint32_t a=APRS_ClockSeconds()-start;return a>=APRS_AGE_OLD?APRS_AGE_OLD-1:a;}
#define CRC(p,n) CRC_CalculateSeed((p),(n),0xffffu)
static bool bounds(uint32_t a,size_t n){return a>=GOGU_APRS_VAULT_BASE&&a<=GOGU_APRS_LOG_END&&n<=GOGU_APRS_LOG_END-a;}
static bool flash_read(void *c,uint32_t a,void *p,size_t n){(void)c;if(!bounds(a,n))return false;PY25Q16_ReadBufferSafe(a,p,n);return true;}
static bool flash_program(void *c,uint32_t a,const void *p,size_t n){
    uint8_t buf[32];const uint8_t *s=p;if(!bounds(a,n))return false;
    for(size_t i=0;i<n;i+=sizeof buf){size_t k=n-i<sizeof buf?n-i:sizeof buf;flash_read(c,a+i,buf,k);for(size_t j=0;j<k;j++)if((buf[j]&s[i+j])!=s[i+j])return false;}
    PY25Q16_WriteBuffer(a,p,n,false);
    for(size_t i=0;i<n;i+=sizeof buf){size_t k=n-i<sizeof buf?n-i:sizeof buf;flash_read(c,a+i,buf,k);if(memcmp(buf,s+i,k))return false;}return true;
}
static bool blank(uint32_t a,size_t n){uint8_t b[32];while(n){unsigned k=n<sizeof b?n:sizeof b;flash_read(NULL,a,b,k);for(unsigned i=0;i<k;i++)if(b[i]!=255)return false;a+=k;n-=k;}return true;}
static bool flash_erase(void *c,uint32_t a){(void)c;if(a%4096||!bounds(a,4096))return false;PY25Q16_SectorErase(a);return blank(a,4096);}
static uint32_t addr(uint32_t b,uint16_t i){return b+RECORD_START+i*RECORD_STRIDE;}
static bool header_read(uint32_t b,BankHeader *h){flash_read(NULL,b,h,sizeof *h);return h->magic==BANK_MAGIC&&h->crc==CRC((uint8_t*)h+4,offsetof(BankHeader,crc)-4);}
static uint16_t record_crc(const Record *r){return CRC((const uint8_t*)r+4,96);}
static bool record_read(uint32_t b,uint16_t i,Record *r){flash_read(NULL,addr(b,i),r,sizeof *r);return r->magic==RECORD_MAGIC&&r->item<56u&&r->crc==record_crc(r)&&r->message.peer[9]==0&&r->message.id[5]==0&&r->message.text[67]==0;}
static bool record_write(uint32_t b,uint16_t i,uint8_t item,const APRS_Message *m){
    Record r;memset(&r,0,sizeof r);r.magic=RECORD_MAGIC;r.item=item;r.message=*m;r.crc=record_crc(&r);uint32_t a=addr(b,i);
    return flash_program(NULL,a+4,(uint8_t*)&r+4,sizeof r-4)&&flash_program(NULL,a,&r.magic,4);
}
bool APRS_StoreInit(void){
    if(initialized)return writable;
    initialized=true;
    memset(offsets,0xff,sizeof offsets);APRS_SettingsDefaults(&gAprsSettings);gAprsCallVol=1;gAprsCallTone=0;
    BankHeader a,b;bool va=header_read(GOGU_APRS_VAULT_BASE,&a),vb=header_read(GOGU_APRS_VAULT_BASE+BANK_BYTES,&b);
    bank=GOGU_APRS_VAULT_BASE; if(!va&&!vb){writable=blank(bank,2*BANK_BYTES);return writable;}
    bool use_b=vb&&(!va||(int32_t)(b.generation-a.generation)>0);BankHeader *h=use_b?&b:&a;
    bank+=use_b?BANK_BYTES:0;generation=h->generation;next_order=h->order;gAprsSettings=h->settings;
    if(!(gAprsSettings.filter&APRS_FILTER_V2))gAprsSettings.filter|=APRS_FILTER_V2|APRS_FILTER_BIT(APRS_PACKET_PRIVATE_MESSAGE);
    if(gAprsSettings.filter_schema!=APRS_FILTER_SCHEMA){
        gAprsSettings.filter&=~(APRS_FILTER_BIT(APRS_PACKET_MICE)|APRS_FILTER_BIT(APRS_PACKET_NMEA));
        if(gAprsSettings.filter&APRS_FILTER_BIT(APRS_PACKET_POSITION))gAprsSettings.filter|=APRS_FILTER_BIT(APRS_PACKET_MICE);
        if(gAprsSettings.filter&APRS_FILTER_BIT(APRS_PACKET_OTHER))gAprsSettings.filter|=APRS_FILTER_BIT(APRS_PACKET_NMEA);
        gAprsSettings.filter_schema=APRS_FILTER_SCHEMA;
    }
    gAprsCallTone=h->tone;gAprsCallVol=h->volume;valid_bank=writable=true;
    for(uint16_t i=0;i<RECORDS;i++){Record r;if(record_read(bank,i,&r)){if(r.item<ITEMS){offsets[r.item]=r.message.used?i:EMPTY;orders[r.item]=r.message.used?r.message.order:0;}if(r.message.order>next_order)next_order=r.message.order;next_record=i+1;}else if(!blank(addr(bank,i),sizeof r))next_record=i+1;}
    return true;
}
static bool get_item(uint8_t i,APRS_Message *m){Record r;if(i>=ITEMS||offsets[i]==EMPTY||!record_read(bank,offsets[i],&r))return false;*m=r.message;return true;}
static bool compact(void){
    if(!writable)return false;
    uint32_t target=valid_bank?(bank==GOGU_APRS_VAULT_BASE?bank+BANK_BYTES:bank-BANK_BYTES):bank;
    /* Never erase foreign storage. A valid active APRS bank establishes
       ownership of its companion bank, including interrupted compactions. */
    if(!flash_erase(NULL,target)||!flash_erase(NULL,target+4096))return false;
    uint16_t mapped[ITEMS],n=0;memset(mapped,0xff,sizeof mapped);
    for(uint8_t i=0;i<ITEMS;i++){APRS_Message m;if(get_item(i,&m)){if(!record_write(target,n,i,&m))return false;mapped[i]=n++;}}
    BankHeader h={.magic=BANK_MAGIC,.generation=generation+1,.order=next_order,.settings=gAprsSettings,.tone=gAprsCallTone,.volume=gAprsCallVol};
    h.crc=CRC((uint8_t*)&h+4,offsetof(BankHeader,crc)-4);
    if(!flash_program(NULL,target+4,(uint8_t*)&h+4,sizeof h-4)||!flash_program(NULL,target,&h.magic,4))return false;
    memcpy(offsets,mapped,sizeof offsets);bank=target;generation++;next_record=n;valid_bank=true;return true;
}
bool APRS_StoreProfile(void){return APRS_StoreInit()&&compact();}
/* Transport uses the two schema bytes to carry CALLTX settings with a
 * recognizable signature. The persisted schema marker is restored on write.
 * Only a complete profile is committed, via the normal power-safe journal. */
bool APRS_StoreChirpRead(uint8_t *data){
    if(!APRS_StoreInit())return false;
    memcpy(data,&gAprsSettings,APRS_CHIRP_SIZE);
    data[122]=0xa0u|gAprsCallTone;data[123]=0xc0u|gAprsCallVol;
    return true;
}
bool APRS_StoreChirpWrite(const uint8_t *data){
    if(!APRS_StoreInit()||data[0]>1||data[1]>1||data[2]>1||data[3]>2||
       data[10]||data[11]>15||data[14]>3||data[16]<'!'||data[16]>'~'||
       data[17]>1||data[31]>3||data[121]||data[122]<0xa0||data[122]>0xa4||
       (data[123]&0xfe)!=0xc0)return false;
    APRS_Settings old=gAprsSettings;
    uint8_t tone=gAprsCallTone,vol=gAprsCallVol;
    memcpy(&gAprsSettings,data,APRS_CHIRP_SIZE);
    APRS_Settings *s=&gAprsSettings;
    s->filter_schema=APRS_FILTER_SCHEMA;s->filter|=APRS_FILTER_V2;
    char address[10];
    if((s->callsign[0]&&!APRS_SettingsAddress(s,address))||
       (s->position_valid&&!APRS_PositionValid(s))||
       (s->symbol_table!='/'&&s->symbol_table!='\\')||
       s->frequency_khz<18000||s->frequency_khz>999999||RX_freq_check(s->frequency_khz*100u))goto fail;
    gAprsCallTone=data[122]&7u;gAprsCallVol=data[123]&1u;
    if(APRS_StoreProfile())return true;
fail:
    gAprsSettings=old;gAprsCallTone=tone;gAprsCallVol=vol;return false;
}
static uint8_t capacity(uint8_t k){return k==APRS_INBOX?APRS_INBOX_MAX:k==APRS_SENT?APRS_SENT_MAX:0;}
static uint8_t base(uint8_t k){return k==APRS_INBOX?0:APRS_INBOX_MAX;}
static uint8_t item_at(uint8_t k,uint8_t index){
    uint32_t upper=UINT32_MAX;uint8_t best=ITEMS;
    for(uint8_t rank=0;rank<=index;rank++){best=ITEMS;uint32_t order=0;for(uint8_t i=base(k);i<base(k)+capacity(k);i++)if(offsets[i]!=EMPTY&&orders[i]<upper&&orders[i]>order){order=orders[i];best=i;}if(best==ITEMS)break;upper=order;}return best;
}
uint8_t APRS_StoreCount(uint8_t k){APRS_StoreInit();uint8_t n=0;for(uint8_t i=base(k);i<base(k)+capacity(k);i++)n+=offsets[i]!=EMPTY;return n;}
bool APRS_StoreGet(uint8_t k,uint8_t index,APRS_Message *m){APRS_StoreInit();return get_item(item_at(k,index),m);}
static bool put_item(uint8_t i,const APRS_Message *m){
    if(i>=ITEMS||!writable)return false;
    if((!valid_bank||next_record>=RECORDS)&&!compact())return false;
    uint16_t n=next_record++;if(!record_write(bank,n,i,m))return false;
    offsets[i]=m->used?n:EMPTY;orders[i]=m->used?m->order:0;if(!m->used)born[i]=0;return true;
}
bool APRS_StorePut(uint8_t k,uint8_t index,const APRS_Message *m){APRS_StoreInit();return put_item(item_at(k,index),m);}
uint16_t APRS_StoreAge(uint8_t k,uint8_t index){uint8_t i=item_at(k,index);return i<ITEMS&&born[i]?age_since(born[i]-1):APRS_AGE_OLD;}
bool APRS_StoreAdd(uint8_t k,APRS_Message *m){if(!APRS_StoreInit()||!capacity(k))return false;uint8_t item=base(k);uint32_t oldest=UINT32_MAX;for(uint8_t i=base(k);i<base(k)+capacity(k);i++){if(offsets[i]==EMPTY){item=i;break;}if(orders[i]<oldest){oldest=orders[i];item=i;}}m->used=true;m->order=++next_order;if(!put_item(item,m))return false;born[item]=APRS_ClockSeconds()+1;return true;}
bool APRS_StoreUnread(void){APRS_StoreInit();APRS_Message m;for(uint8_t i=0;i<APRS_INBOX_MAX;i++)if(get_item(i,&m)&&m.unread)return true;return false;}
bool APRS_StoreDuplicate(const APRS_Sms *s){APRS_Message m;if(!s->id[0])return false;for(uint8_t i=0;i<APRS_INBOX_MAX;i++)if(get_item(i,&m)&&!strcmp(m.peer,s->from)&&!strcmp(m.id,s->id)&&!strcmp(m.text,s->text))return true;return false;}
bool APRS_StoreReceipt(const APRS_Sms *s){if(!s->id[0]||(s->type!=APRS_SMS_ACK&&s->type!=APRS_SMS_REJ))return false;APRS_Message m;for(uint8_t i=APRS_INBOX_MAX;i<ITEMS;i++)if(get_item(i,&m)&&!strcmp(m.peer,s->from)&&!strcmp(m.id,s->id)){uint8_t status=s->type==APRS_SMS_ACK?APRS_ACKED:APRS_REJECTED;if(m.status==APRS_ACKED||m.status==status)return false;m.status=status;return put_item(i,&m);}return false;}
uint16_t APRS_StoreNextId(void){return (uint16_t)((next_order+1)%65535u);}
static bool open_log(void){if(log_ready)return true;APRS_LogPort p={NULL,flash_read,flash_program,flash_erase,GOGU_APRS_LOG_BASE,8};log_ready=APRS_LogOpen(&packet_log,&p);if(log_ready&&!log_boot_known){log_boot_sequence=packet_log.sequence;log_boot_known=true;}return log_ready;}
bool APRS_PacketLogAppend(const APRS_Frame *f,uint32_t t,uint32_t freq,int16_t rssi){if(!open_log())return false;bool ok=APRS_LogAppend(&packet_log,f,t,freq,rssi);if(!ok)log_ready=false;return ok;}
bool APRS_PacketLogRead(uint8_t i,APRS_LogRecord *r){return i<APRS_LOG_LIMIT&&open_log()&&APRS_LogRead(&packet_log,i,r);}
uint16_t APRS_PacketLogAge(const APRS_LogRecord *r){return (int32_t)(r->sequence-log_boot_sequence)>0?age_since(r->uptime_seconds):APRS_AGE_OLD;}
uint32_t APRS_PacketLogHead(void){return packet_log.sequence;}
uint8_t APRS_PacketLogCount(void){if(!open_log())return 0;return packet_log.count>APRS_LOG_LIMIT?APRS_LOG_LIMIT:packet_log.count;}
#ifdef APRS_STORE_HOST_TEST
void APRS_StoreTestReboot(void){initialized=valid_bank=writable=log_ready=log_boot_known=false;memset(born,0,sizeof born);generation=next_order=bank=next_record=0;memset(&packet_log,0,sizeof packet_log);}
#endif
