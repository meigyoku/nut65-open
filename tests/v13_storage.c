// SPDX-License-Identifier: GPL-2.0-or-later
// Real flash_spi.c, wear_leveling_flash_spi.c, wear_leveling.c and
// eeprom_wear_leveling.c. Only the SPI NOR chip is simulated: programming can
// only clear bits, and power may be lost before any byte or inside any erase.
#include <assert.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "timer.h"
#include "wear_leveling.h"
#define dprint(...) ((void)0)
#define dprintf(...) ((void)0)
#define wait_ms(n) ((void)0)
static uint32_t ms;
uint32_t timer_read32(void) { return ms; }
uint32_t timer_elapsed32(uint32_t t) { return ms-t; }
void nut_radio_flash_pause(uint32_t e) { (void)e; }
typedef int16_t spi_status_t;
#define SPI_STATUS_SUCCESS 0
#define SPI_STATUS_ERROR -1
#define SPI_STATUS_TIMEOUT -2
enum { SIZE=65536, SECTOR=4096 };
static uint8_t chip[SIZE], op;
static bool weak[SIZE/SECTOR]; // Erase lost power: reads blank, programs badly.
static bool no_sector_erase;
static unsigned addr, sectors, blocks, programmed;
static unsigned bad_from=1, bad_to;
static long cut=-1; // Remaining steps. One per byte, three per erase.
static jmp_buf power;
static unsigned rnd(void){static uint32_t x=1;x^=x<<13;x^=x>>17;x^=x<<5;return x;}
static void spend(void){ if(cut==0) longjmp(power,1); if(cut>0) --cut; }
static void spi_init(void) {}
static bool spi_start(int p,bool l,uint8_t m,uint16_t d){(void)p;(void)l;(void)m;(void)d;op=0;return true;}
static void spi_stop(void) {}
static spi_status_t spi_write(uint8_t b){op=b;return 0;}
static spi_status_t spi_read(void){assert(op==0x05);return 0;}
static void erase(unsigned from,unsigned size){
    assert(from%size==0);
    spend();
    for(unsigned i=from;i<from+size;++i)chip[i]|=rnd();
    spend(); // Half erased.
    memset(chip+from,0xff,size);
    for(unsigned i=from;i<from+size;i+=SECTOR)weak[i/SECTOR]=true;
    spend(); // Looks blank, but was not finished.
    for(unsigned i=from;i<from+size;i+=SECTOR)weak[i/SECTOR]=false;
}
static spi_status_t spi_transmit(const uint8_t *p,uint16_t n){
    if(!op){
        assert(n==4);op=p[0];addr=((unsigned)p[1]<<16)|(p[2]<<8)|p[3];
        assert(addr<SIZE); // Never leave the block V12 already owned.
        if(op==0xd8){++blocks;erase(addr,SIZE);}
        else if(op==0x20){++sectors;if(!no_sector_erase)erase(addr,SECTOR);}
        else assert(op==2||op==3);
    }else{
        assert(op==2);
        for(unsigned i=0;i<n;++i){
            spend();++programmed;chip[addr+i]&=p[i];
            if(weak[(addr+i)/SECTOR]&&(addr+i)%97==5)chip[addr+i]&=~1u;
        }
    }
    return 0;
}
static spi_status_t spi_receive(uint8_t *p,uint16_t n){
    assert(op==3);
    if(addr>=bad_from&&addr<bad_to)return SPI_STATUS_ERROR;
    memcpy(p,chip+addr,n);return 0;
}
#include "flash_spi.c"
#include "eeprom_wear_leveling.c"
static bool boot(void){eeprom_driver_init();return !nut_storage_fault;}
static uint8_t rd(unsigned a){uint8_t v;wear_leveling_read(a,&v,1);return v;}
static void wr(unsigned a,uint8_t v){eeprom_write_block(&v,(void*)(uintptr_t)a,1);}
enum {A=40,B=1200};
typedef struct {uint8_t chip[SIZE]; bool weak[SIZE/SECTOR];} state_t;
static state_t full, during;
static void save(state_t *s){memcpy(s->chip,chip,SIZE);memcpy(s->weak,weak,sizeof weak);}
static void load(const state_t *s){memcpy(chip,s->chip,SIZE);memcpy(weak,s->weak,sizeof weak);}
static void blank(void){memset(chip,0xff,SIZE);memset(weak,0,sizeof weak);cut=-1;assert(boot());}
static unsigned entries;
static void fill(unsigned upto){for(;entries<upto;++entries)wr(B,entries&1?0x11:0x22);}
// First consolidation starts from an unhashed base, later ones from a hashed base.
static void prepare(unsigned rounds){
    blank();entries=0;
    for(;entries<100;++entries)wr(3000+entries,entries+1);
    wr(A,0x5a);++entries;
    fill(510);
    for(unsigned i=0;i<rounds;++i){wr(B,0x40+i);entries=0;fill(510);}
}
static bool good(uint8_t before,uint8_t after){
    if(rd(A)!=0x5a||(rd(B)!=before&&rd(B)!=after))return false;
    for(unsigned i=0;i<100;++i)if(rd(3000+i)!=i+1)return false;
    return true;
}
static void still_saves(void){wr(A,0x77);wr(A+1,0x78);assert(boot()&&rd(A)==0x77&&rd(A+1)==0x78);}

static void consolidation(unsigned rounds,bool reboot){
    prepare(rounds);if(reboot)assert(boot());
    save(&full);
    const uint8_t before=rd(B),after=before^0x33;
    // Count the steps of one uninterrupted replacement.
    cut=1000000;sectors=blocks=programmed=0;wr(B,after);
    const long steps=1000000-cut;cut=-1;
    const unsigned erased=sectors;
    assert(!blocks&&!nut_storage_fault&&boot()&&rd(B)==after&&good(after,after));
    unsigned torn=0,again=0;
    for(long k=0;k<steps;++k){
        load(&full);cut=-1;assert(boot());
        // spare_blank only survives without a reboot. Reproduce that case too.
        if(!reboot&&rounds)spare_blank=false;
        cut=k;
        if(!setjmp(power)){wr(B,after);assert(!"power cut expected");}
        cut=-1;save(&during);
        assert(boot());
        if(!good(before,after)){assert(k<8);++torn;continue;}
        still_saves();
        // Lose power again at several points of the recovery itself, twice.
        if(k%17==0)for(long j=0;j<9000;j+=211){
            load(&during);cut=j;
            if(!setjmp(power)){(void)boot();cut=-1;}
            else {
                cut=j/2;
                if(!setjmp(power)){(void)boot();cut=-1;}
            }
            cut=-1;assert(boot()&&good(before,after));still_saves();++again;
        }
    }
    printf("  %u earlier rounds, %s: %ld power cuts, 0 locked, 0 lost, %u torn in the final 8-byte journal entry, "
           "%u repeated cuts, %u sector erases\n",rounds,reboot?"after a boot":"same session",steps,torn,again,erased);
    assert(torn<=1);
}

// Settings written by V12 load unchanged, and a V13 image keeps V12's layout.
static void layout(void){
    prepare(1);wr(B,0x99);assert(boot());
    uint64_t hash;memcpy(&hash,chip+4096,8);
    for(unsigned i=0;i<4096;++i)assert((uint8_t)~chip[i]==rd(i));
    uint8_t image[4096];for(unsigned i=0;i<4096;++i)image[i]=rd(i);
    assert(~hash==fnv_64a_buf(image,4096,FNV1A_64_INIT));
    for(unsigned i=4104;i<8192;++i)assert(chip[i]==0xff);
    puts("  V12 primary image and journal layout unchanged");
}

static void damage(void){
    prepare(1);wr(B,0x99);wr(A,0x5a);assert(boot());save(&full);
    // Damage without a pending copy, or an unreadable base, is never erased.
    chip[100]^=1;sectors=blocks=programmed=0;
    for(unsigned i=0;i<5;++i){assert(!boot());eeprom_driver_erase();wr(A,0x12);}
    assert(!sectors&&!blocks&&!programmed);
    chip[100]^=1;assert(boot()&&good(0x99,0x99));
    for(unsigned a=0;a<=4096;a+=4096){
        bad_from=a;bad_to=a+8;assert(!boot());eeprom_driver_erase();
        bad_from=1;bad_to=0;assert(!sectors&&!blocks&&!programmed&&boot()&&good(0x99,0x99));
    }
    // Trouble in the spare area alone must not disable readable settings.
    bad_from=8192;bad_to=16384;assert(boot()&&good(0x99,0x99));
    bad_from=1;bad_to=0;still_saves();
    load(&full);for(unsigned i=8192;i<16384;++i)chip[i]=rnd();
    assert(boot()&&good(0x99,0x99));
    entries=0;for(unsigned i=0;i<1200;++i)wr(B,i&1?0x11:0x22);
    assert(boot()&&good(0x11,0x11));
    // Deliberate factory reset, as hs_reset_settings() does.
    chip[100]^=1;assert(!boot());
    nut_storage_fault=false;eeprom_driver_format(false);
    assert(!nut_storage_fault&&!rd(3000));still_saves();
    puts("  Unreadable settings are kept, spare damage is ignored, only a deliberate reset erases and saves again");
}

static void no_sector(void){
    // A chip ignoring 0x20 must work as before V13, through the block erase.
    no_sector_erase=true;prepare(1);blocks=0;
    for(unsigned i=0;i<1200;++i)wr(B,i&1?0x11:0x22);
    assert(blocks>=2&&!nut_storage_fault&&boot()&&good(0x11,0x11));
    no_sector_erase=false;
    puts("  4 KB erase unavailable: verified fallback to the 64 KB erase OK");
}

// The spare is erased again in deep idle, never while it may be the only copy.
static void idle(void){
    prepare(1);sectors=0;nut_storage_idle();nut_storage_idle();assert(sectors==1);
    sectors=0;wr(B,0x31);assert(sectors==2&&boot()&&good(0x31,0x31));
    prepare(1);cut=8+4096+16+1;if(!setjmp(power)){wr(B,0x32);assert(0);}cut=-1;save(&during);
    bad_from=0;bad_to=8;assert(!boot());sectors=blocks=programmed=0; // Restore fails, spare is still pending.
    for(unsigned i=0;i<5;++i)nut_storage_idle();
    assert(!sectors&&!blocks&&!programmed);
    bad_from=1;bad_to=0;assert(boot()&&good(0x32,0x32));
    puts("  Deep idle erases the spare once, and never after a failure");
}

// A spare sector whose last erase was cut short looks blank, but cannot hold data.
static void marginal(void){
    prepare(1);assert(boot()&&spare_blank);weak[2]=true;save(&full);
    for(long k=8;k<12600;k+=37){
        load(&full);assert(boot());cut=k;
        if(!setjmp(power)){wr(B,0x55);cut=-1;}
        cut=-1;assert(boot()&&rd(A)==0x5a&&(rd(B)==0x55||good(rd(B),rd(B))));still_saves();
    }
    puts("  Half-erased spare is detected and erased again before the primary is touched");
}

static void endurance(void){
    blank();sectors=blocks=0;uint32_t n=0;
    for(unsigned round=0;round<700;++round){
        for(unsigned i=0;i<511;++i)wr(B+(n%50),(uint8_t)(n*7+n/50+1)),++n;
        if(round%64==0)assert(boot());
        assert(!nut_storage_fault);
    }
    uint8_t copy[50];for(unsigned i=0;i<50;++i)copy[i]=rd(B+i);
    assert(boot()&&!blocks);for(unsigned i=0;i<50;++i)assert(copy[i]==rd(B+i));
    printf("  %u writes, record list wrapped, %u sector erases, no block erase\n",n,sectors);
}

int main(void){
    layout();
    consolidation(0,true);consolidation(1,true);consolidation(3,false);
    damage();no_sector();idle();marginal();endurance();
    puts("V13 storage OK");
}
