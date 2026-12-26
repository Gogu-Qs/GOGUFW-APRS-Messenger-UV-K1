/* HOST TEST declarations only: not an implementation of the radio store or RF service. */
#ifndef APRS_VIEW_TEST_SERVICE_H
#define APRS_VIEW_TEST_SERVICE_H
#include "app/aprs/aprs_store.h"
bool APRS_ServiceEnabled(void);
bool APRS_ServiceSend(const char *,const char *);
void APRS_ServiceDrawSendNotice(bool);
void APRS_ServiceRefreshUnread(void);
bool APRS_StorePut(uint8_t,uint8_t,const APRS_Message*);
bool APRS_StoreGet(uint8_t,uint8_t,APRS_Message*);
uint8_t APRS_StoreCount(uint8_t);
uint16_t APRS_StoreAge(uint8_t,uint8_t);
bool APRS_StoreProfile(void);
bool APRS_PacketLogRead(uint8_t,APRS_LogRecord*);
uint8_t APRS_PacketLogCount(void);
uint16_t APRS_PacketLogAge(const APRS_LogRecord*);
#endif
