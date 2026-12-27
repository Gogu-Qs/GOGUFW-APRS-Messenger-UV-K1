/* SPDX-License-Identifier: Apache-2.0 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "app/aprs/aprs_core.h"
#include "app/aprs/aprs_rx.h"
#include "app/aprs/aprs_watch.h"

/* Model a newly installed MultiBoot firmware before its asset upload
 * completes: production FW_ASSETS_Read returns zeros in this state. The
 * decoder must still initialize correctly and decode later samples. */
#ifdef ENABLE_FEAT_F4HWN_FW_ASSETS
void FW_ASSETS_Read(const void *src, void *dst, uint32_t len)
{
    (void)src;
    memset(dst, 0, len);
}
#endif

static int watched_frame(const char *dst, bool check_sms)
{
    uint8_t expected[APRS_FRAME_MAX],size[2];
    assert(fread(size,1,2,stdin)==2);
    unsigned len=size[0]+256u*size[1];
    assert(len<=sizeof expected && fread(expected,1,len,stdin)==len);
    APRS_Watch watch={0};
    assert(APRS_WatchStep(&watch,0,true,true,true,false,false,false)==APRS_WATCH_ENTER);
    uint8_t bytes[2];
    unsigned samples=0;
    while(fread(bytes,2,1,stdin)==1){
        APRS_RxFeedSample(bytes[0] | (uint16_t)bytes[1]<<8);
        if(++samples%(APRS_SAMPLE_RATE/100u))continue;
        unsigned ms=samples/(APRS_SAMPLE_RATE/100u)*10u;
        APRS_Frame frame;
        if(APRS_RxPop(&frame)){
            APRS_PacketInfo info;
            assert(frame.length==len && !memcmp(frame.bytes,expected,len));
            assert(APRS_DecodePacket(&frame,&info) && !strcmp(info.destination,dst));
            if(check_sms){
                APRS_Sms sms;
                assert(APRS_DecodeSms(&frame,"TA4CCG-3",&sms));
                assert(!strcmp(sms.from,"TA4CCG-6")&&!strcmp(sms.text,"K10 to K1")&&!strcmp(sms.id,"42"));
            }
            printf("PASS: %s>%s watched frame at %u ms\n",info.from,dst,ms);
            return 0;
        }
        if(APRS_WatchStep(&watch,ms,true,true,false,true,ms>=100,APRS_RxBusy())==APRS_WATCH_LEAVE){
            fprintf(stderr,"%s: left APRS before frame completion at %u ms\n",dst,ms);
            return 1;
        }
    }
    return 1;
}

int main(int argc,char **argv)
{
    APRS_RxInit();
    if(argc>1)return watched_frame(argv[1],argc==3);
    assert(!APRS_RxBusy());
    unsigned busy_samples=0;
    unsigned count = 0, addressed = 0, positions = 0, statuses = 0, third = 0;
    uint8_t bytes[2];
    while (fread(bytes, sizeof(bytes), 1u, stdin) == 1u) {
        APRS_RxFeedSample((uint16_t)bytes[0] | (uint16_t)bytes[1] << 8u);
        busy_samples+=APRS_RxBusy();
        APRS_Frame frame;
        while (APRS_RxPop(&frame)) {
            APRS_PacketInfo packet;
            APRS_Sms sms;
            assert(APRS_DecodePacket(&frame, &packet));
            ++count;
            if (packet.type == APRS_PACKET_POSITION) ++positions;
            if (packet.type == APRS_PACKET_STATUS) ++statuses;
            if (packet.third_party) ++third;
            if (APRS_DecodeSms(&frame, "TA2XYZ-3", &sms)) {
                ++addressed;
                assert(sms.type == APRS_SMS_TEXT);
                if (packet.third_party) assert(!strcmp(sms.from, "TA3DEF-4"));
            }
        }
    }
    assert(busy_samples>9600);
    APRS_RxDiscontinuity();
    assert(!APRS_RxBusy());
    assert(count == 5u && addressed == 2u && positions == 1u && statuses == 1u &&
           third == 1u && APRS_RxDropped() == 0u);
    printf("PASS: 5 distinct frames, 2 addressed SMS (direct + iGate), position/status, rejects bad FCS\n");
    return 0;
}
