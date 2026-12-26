/* SPDX-License-Identifier: Apache-2.0 */
#ifndef GOGU_APRS_RX_H
#define GOGU_APRS_RX_H

#include "aprs_core.h"

/* Single resident decoder using the upstream APRS MSG RX Bell 202 front-end.
 * Feed exactly one 12-bit sample per 1/9600 second. On target, sample timing
 * must be independent of the 10 ms UI scheduler.
 *
 * All operations must be serialized: the future radio adapter must mask its
 * sample interrupt for Pop/Discontinuity/Init (or feed in the foreground
 * from a timer/DMA ring). No Flash, display or RF calls occur in this module.
 */
void APRS_RxInit(void);
bool APRS_RxBusy(void);
void APRS_RxDiscontinuity(void); /* retune, ADC battery sample, TX or missed samples */
void APRS_RxFeedSample(uint16_t sample);
bool APRS_RxPop(APRS_Frame *out);
uint32_t APRS_RxDropped(void); /* complete frames lost to a full queue */

#endif
