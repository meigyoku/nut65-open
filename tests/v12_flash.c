// SPDX-License-Identifier: GPL-2.0-or-later
// Host-only SPI NOR and millisecond clock. No USB or real storage access.
#include "radio.inc"
#include "wear_leveling.h"
bool nut_storage_fault;
#undef timer_read32
#undef timer_elapsed32
uint32_t timer_read32(void) { return ms; }
uint32_t timer_elapsed32(uint32_t t) { return ms-t; }
#define dprint(...) ((void)0)
#define dprintf(...) ((void)0)
#define wait_ms(n) ((void)0)
typedef int16_t spi_status_t;
#define SPI_STATUS_SUCCESS 0
#define SPI_STATUS_ERROR -1
#define SPI_STATUS_TIMEOUT -2
static uint8_t chip[EXTERNAL_FLASH_BLOCK_SIZE], op;
static unsigned addr, erases, polls, busy_ms, erase_ms, page_ms;
static void spi_init(void) {}
static bool spi_start(int pin, bool lsb, uint8_t mode, uint16_t div) { op=0; return true; }
static void spi_stop(void) {}
static spi_status_t spi_write(uint8_t b) { op=b;return 0; }
static spi_status_t spi_read(void) {
    assert(op==0x05);
    ++polls;
    if (!busy_ms) return 0;
    --busy_ms; ++ms; return 1;
}
static spi_status_t spi_transmit(const uint8_t *p, uint16_t n) {
    if (!op) {
        assert(n==4);
        op=p[0]; addr=((unsigned)p[1]<<16)|(p[2]<<8)|p[3];
        if (op==0x20) { // V13 replaces the two primary 4 KB sectors.
            assert(!(addr%EXTERNAL_FLASH_SECTOR_SIZE) && addr<sizeof chip);
            ++erases; memset(chip+addr,0xff,EXTERNAL_FLASH_SECTOR_SIZE); busy_ms=erase_ms;
        } else assert(op==2 || op==3);
    } else {
        assert(op==2 && addr+n<=sizeof chip);
        for (unsigned i=0;i<n;++i) chip[addr+i]&=p[i];
        busy_ms=page_ms;
    }
    return 0;
}
static spi_status_t spi_receive(uint8_t *p,uint16_t n) {
    assert(op==3 && addr+n<=sizeof chip);
    memcpy(p,chip+addr,n);
    return 0;
}
#include "flash_spi.c"

static unsigned failures;
static void rollover(unsigned mult, unsigned wait) {
    uint32_t start=ms=UINT32_MAX-500u;
    busy_ms=wait; polls=0;
    flash_status_t result=spi_flash_wait_while_busy_multiplier(mult);
    unsigned timeout=1000*mult;
    if (!polls || result!=(wait<timeout ? FLASH_STATUS_SUCCESS : FLASH_STATUS_TIMEOUT)
            || ms-start!=MIN(wait,timeout)) ++failures;
    printf("wrap x%u, WIP %u ms: polls=%u elapsed=%u status=%d\n",mult,wait,polls,ms-start,(int)result);
}

// A consolidation writes 16 pages of cache and one checksum. The journal
// append that immediately precedes it must retain the ordinary time budget.
static void stall(uint8_t slot, unsigned erase, unsigned program, unsigned prior, bool aux, bool wrap) {
    ms=1000; tx=ack=busy_ms=erases=erase_ms=page_ms=0;
    memset(chip,0xff,sizeof chip);
    assert(wear_leveling_init()!=WEAR_LEVELING_FAILED);
    uint8_t v=0;
    for (unsigned i=0;i<510;++i) {
        v^=1;
        assert(wear_leveling_write(32,&v,1)==WEAR_LEVELING_SUCCESS);
        assert(wear_leveling_write(32,&v,1)==WEAR_LEVELING_SUCCESS);
    }
    assert(!erases);
    if (wrap) ms=UINT32_MAX-80;
    wireless_init(); wls_devs=slot; *md_getp_state()=MD_STATE_CONNECTED;
    nut_radio_reset(); drain(); tx=0;
    if (aux) extra(REPORT_ID_CONSUMER,0xe9);
    else wireless_send_keyboard(&(report_keyboard_t){.keys={4}});
    assert(count+aux_count==1);
    unsigned budget_before=prior+program;
    ms+=prior;
    erase_ms=erase; page_ms=program;
    v^=1;
    wear_leveling_status_t result=wear_leveling_write(32,&v,1);
    if (result!=WEAR_LEVELING_CONSOLIDATED) {
        ++failures;
        printf("slot=%u wrap=%u unexpected storage result=%d\n",slot,wrap,result);
        return;
    }
    assert(erases==2);
    unsigned elapsed=timer_elapsed32(progress_at);
    uint16_t old_stale=stale_count, old_rec=recovery_count;
    tick();
    bool stalled=budget_before>=250;
    if (elapsed!=budget_before || repairing!=stalled ||
        (uint16_t)(stale_count-old_stale)!=stalled || (uint16_t)(recovery_count-old_rec)!=stalled ||
        tx!=1 || log_tx[0][0]!=(stalled?0xa6:aux?0xa3:0xa1) ||
        (!stalled && !aux && log_tx[0][3]!=4)) ++failures;
    printf("slot=%u aux=%u wrap=%u erase=%u page=%u ordinary=%u counted=%u repair=%u first=%02x\n",
        slot,aux,wrap,erase,program,budget_before,elapsed,repairing,log_tx[0][0]);
}
int main(void) {
    rollover(1,650); rollover(1,1100);
    rollover(3,1050); rollover(3,3200);
    const uint8_t slots[]={DEVS_2G4,DEVS_BT1,DEVS_BT2,DEVS_BT3};
    for (unsigned i=0;i<sizeof slots;++i) {
        stall(slots[i],260,0,0,false,false);
        stall(slots[i],230,2,3,true,false);
        stall(slots[i],300,0,249,false,true);
        stall(slots[i],300,0,250,false,false);
    }
    printf("V12 flash: 4 WIP and 16 journal/radio cases, failures=%u\n",failures);
    return failures!=0;
}
