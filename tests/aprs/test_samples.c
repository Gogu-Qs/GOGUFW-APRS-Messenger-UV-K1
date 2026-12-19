/* SPDX-License-Identifier: Apache-2.0 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "app/aprs/aprs_core.h"
#include "app/aprs/aprs_rx.h"

int main(void)
{
    APRS_RxInit();
    unsigned count = 0, addressed = 0, positions = 0, statuses = 0, third = 0;
    uint8_t bytes[2];
    while (fread(bytes, sizeof(bytes), 1u, stdin) == 1u) {
        APRS_RxFeedSample((uint16_t)bytes[0] | (uint16_t)bytes[1] << 8u);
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
    assert(count == 5u && addressed == 2u && positions == 1u && statuses == 1u &&
           third == 1u && APRS_RxDropped() == 0u);
    printf("PASS: 5 distinct frames, 2 addressed SMS (direct + iGate), position/status, rejects bad FCS\n");
    return 0;
}
