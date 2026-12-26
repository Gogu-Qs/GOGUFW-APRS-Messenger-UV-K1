/* SPDX-License-Identifier: Apache-2.0 */
#include "aprs_rx.h"
#include <stddef.h>
#include <string.h>
#include "../../apps/aprsmsg/aprsmsg_frame.h"
#define APRS_TRACK_ACTIVITY
#include "../../apps/aprsmsgrx/demod.h"

#define RX_QUEUE_SIZE 2u
#define DEDUP_WINDOW_SAMPLES (APRS_SAMPLE_RATE / 10u)

/* The linker places these after all other globals. They are disposable
 * during a synchronous overlay; no IRQ or callback may access them then. */
#ifdef __APPLE__
#define RX_WORK __attribute__((aligned(4)))
#else
#define RX_WORK __attribute__((section(".aprs_rx_work"), aligned(4)))
#endif
static dem_t dem RX_WORK;
static sl_t slicers[3] RX_WORK;
static APRS_Frame queue[RX_QUEUE_SIZE] RX_WORK;
static uint8_t first, count;
static uint32_t samples, dropped, last_sample, last_hash;
static uint16_t last_length;
static bool have_last;

/* Essential modem coefficients must be available even on the first boot
 * before UV Studio uploads/validates the new slot's external assets. */
static const int8_t cosines[56] = {
    127, 90, 0, -90, -127, -90, 0, 90,
    127, 17, -123, -49, 110, 77, -90, -101, 64, 117, -33, -126,
    0, 126, 33, -117, -63, 101, 90, -77, -110, 49, 123, -17,
    -127, -17, 123, 49, -110, -77, 90, 101, -64, -117, 33, 126,
    0, -126, -33, 117, 63, -101, -90, 77, 110, -49, -123, 17
};

/* Advisory snapshot only. The ISR owns the slicers. */
bool APRS_RxBusy(void)
{
    for(unsigned i=0;i<3;i++){
        const volatile sl_t *s=&slicers[i];
        if((s->pre && s->bits<24u)||(s->inframe && s->n && s->hdr))return true;
    }
    return false;
}

void APRS_RxDiscontinuity(void)
{
    memset(&dem, 0, offsetof(dem_t,cm));
    memset(slicers, 0, sizeof(slicers));
    dem.dc = 2048 << 4;
    dem.pm = dem.ps = 64;
    slicers[0].wa = 2; slicers[0].wb = 3;
    slicers[1].wa = 1; slicers[1].wb = 1;
    slicers[2].wa = 3; slicers[2].wb = 2;
    have_last = false;
}

void APRS_RxInit(void)
{
    first = count = 0;
    samples = dropped = 0;
    /* No dependency on runtime asset validity; no flash reads in the ISR. */
    memcpy((uint8_t *)&dem + offsetof(dem_t,cm), cosines, sizeof(cosines));
    APRS_RxDiscontinuity();
}

static void enqueue(const uint8_t *frame, uint16_t length)
{
    /* The three slicers can decode the same physical packet. Suppress only
     * their near-simultaneous copies, not later RF retransmissions. */
    uint32_t hash = 2166136261u;
    for (uint16_t i = 0; i < length; ++i)
        hash = (hash ^ frame[i]) * 16777619u;
    if (have_last && length == last_length && hash == last_hash &&
        samples - last_sample < DEDUP_WINDOW_SAMPLES) return;
    have_last = true;
    last_hash = hash;
    last_length = length;
    last_sample = samples;
    if (count == RX_QUEUE_SIZE) { ++dropped; return; }

    APRS_Frame *out = &queue[(first + count) % RX_QUEUE_SIZE];
    out->length = length;
    memcpy(out->bytes, frame, length);
    ++count;
}

void APRS_RxFeedSample(uint16_t sample)
{
    ++samples;
    int32_t mark, space;
    front(&dem, sample & 0x0fffu, &mark, &space);
    for (uint8_t i = 0; i < 3u; ++i) {
        sl_t *sl = &slicers[i];
        slice(sl, mark, space);
        if (sl->ready_len) {
            enqueue(sl->buf, sl->ready_len);
            sl->ready_len = 0;
        }
    }
}

bool APRS_RxPop(APRS_Frame *out)
{
    if (!count || !out) return false;
    out->length = queue[first].length;
    memcpy(out->bytes, queue[first].bytes, out->length);
    first = (uint8_t)((first + 1u) % RX_QUEUE_SIZE);
    --count;
    return true;
}

uint32_t APRS_RxDropped(void) { return dropped; }
