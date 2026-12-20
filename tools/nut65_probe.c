// SPDX-License-Identifier: GPL-2.0-or-later
// macOS, wired NUT65, one model per binary. Query vendor HID, never keyboard events.
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDManager.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/nut.h"

#ifndef NUT_MODEL
#    define NUT_MODEL 1
#endif
_Static_assert(NUT_MODEL==1 || NUT_MODEL==2, "NUT65 or NUT65 CU only");
#define NUT_PID (NUT_MODEL==1 ? 0xe51a : 0xe545)
static IOHIDDeviceRef device;
static uint8_t answer[32], pending[32], incoming[64];
static size_t prefix;
static bool ready;

static void on_report(void *ctx, IOReturn status, void *sender, IOHIDReportType type,
                      uint32_t id, uint8_t *buf, CFIndex len) {
    (void)ctx; (void)sender;
    if (status || type!=kIOHIDReportTypeInput || id || len!=32 || !prefix ||
        memcmp(buf,pending,prefix)) return;
    memcpy(answer,buf,32);
    ready=true;
}

static bool query(const uint8_t *cmd, size_t n) {
    memset(pending,0,sizeof pending);
    memcpy(pending,cmd,n);
    prefix=n;
    ready=false;
    if (IOHIDDeviceSetReport(device,kIOHIDReportTypeOutput,0,pending,32)!=kIOReturnSuccess)
        return false;
    CFAbsoluteTime limit=CFAbsoluteTimeGetCurrent()+1.5;
    while (!ready && CFAbsoluteTimeGetCurrent()<limit)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.05,true);
    prefix=0;
    return ready;
}

static bool config_valid(const uint8_t *b) {
    return !memcmp(b,(uint8_t[]){0xda,'N','6','5',NUT_VERSION,NUT_MODEL,0,1,0xac,0},10) && !(b[27]&0xc0) && !b[29] && !b[30] && !b[31] &&
        nut_valid((nut_settings_t){b[10],b[11],b[12],b[13]}) &&
        b[14]<=12 && b[15]<=4 && b[16]<=45 && b[19]<=160 &&
        nut_sleep_valid((nut_sleep_t){{b[23],b[24]},{b[25],b[26]}});
}

static bool probe(void) {
    if (!query((uint8_t[]){1},1) || answer[1]!=0 || answer[2]!=12 ||
        !query((uint8_t[]){2,4},2) || memcmp(answer+2,(uint8_t[]){0x4e,0x36,NUT_MODEL,NUT_VERSION},4) ||
        !query((uint8_t[]){0x11},1) || answer[1]!=5) {
        fprintf(stderr,"VIA, v1.1 model identity or 5-layer check failed.\n"); return false;
    }
    printf("NUT65 342D:%04X, VIA 000C, firmware 4E36%02X%02X, 5 layers\n",NUT_PID,NUT_MODEL,NUT_VERSION);
    const uint8_t positions[][3]={{0,0,14},{0,1,14},{0,2,14},{0,3,14},{0,4,11},{1,3,12},
                                   {2,0,14},{2,1,14},{2,2,14},{2,3,14},{2,4,11},{3,3,12},{4,0,0}};
    const uint16_t defaults[]={74,77,75,78,0x5221,0x5224,74,77,75,78,0x5223,0x5224,0x7c00};
    unsigned changed=0;
    for (unsigned i=0;i<sizeof defaults/sizeof *defaults;++i) {
        const uint8_t *pos=positions[i];
        if (!query((uint8_t[]){4,pos[0],pos[1],pos[2]},4)) return false;
        if ((answer[4]*256u+answer[5])!=defaults[i]) ++changed;
    }
    printf("13 VIA key positions queried, %u different from v1.1 defaults\n",changed);
    const uint16_t mac_fn[12]={0xbe,0xbd,0x7e1f,0x7e16,0x7e18,0x7e19,0xac,0xae,0xab,0xa8,0xaa,0xa9};
    unsigned hits=0;
    for (int i=0;i<12;i++) {
        if (!query((uint8_t[]){4,3,0,i+1},4)) return false;
        if ((answer[4]*256u+answer[5])==mac_fn[i]) ++hits;
    }
    printf("Mac Fn row: %u/12 matching v1.1 defaults\n",hits);
    if (!query((uint8_t[]){0xda,'N','6','5',NUT_VERSION,NUT_MODEL,0,1},8) || !config_valid(answer)) {
        fprintf(stderr,"v1.1 settings reply invalid.\n"); return false;
    }
    printf("v1.1 signals: cable=%u full_pin=%u fresh=%u mac_lock=%u win_lock=%u mac_mode=%u battery=%u age_s=%u (255=unknown)\n",
        !!(answer[27]&1),!!(answer[27]&2),!!(answer[27]&4),!!(answer[27]&8),!!(answer[27]&16),!!(answer[27]&32),answer[21],answer[28]);
    printf("Valid v1.1 settings: debounce %.1f/%.1f ms, SOCD %u, RGB %u, strip %u, RF %us/%umin, BT %us/%umin (254=off)\n",
        answer[10]/10.,answer[11]/10.,answer[12],answer[16],answer[13],answer[23],answer[24],answer[25],answer[26]);
    return true;
}

static bool compare_defaults(const uint8_t *keymap, bool strict) {
    const uint8_t factory[]={40,40,0,0,0,4,13,0,255,96,135,30,10,15,15};
    const char *names[]={"down","up","socd","strip","effect","level","main","hue","sat","val","speed","rfLight","rfDeep","btLight","btDeep"};
    uint8_t saved[sizeof factory], actual[900];
    unsigned changed=0;
    for(unsigned layer=0;layer<5;layer++) {
        for(unsigned r=0;r<6;r++) for(unsigned c=0;c<15;c++) {
            if(!query((uint8_t[]){4,layer,r,c},4)) return false;
            unsigned off=2*((layer*6+r)*15+c);
            actual[off]=answer[4]; actual[off+1]=answer[5];
            if(answer[4]!=keymap[off+1] || answer[5]!=keymap[off]) {
                printf("Key difference: layer=%u row=%u col=%u default=0x%02X%02X actual=0x%02X%02X\n",layer,r,c,keymap[off+1],keymap[off],answer[4],answer[5]);
                changed++;
            }
        }
        if (!query((uint8_t[]){0xda,'N','6','5',NUT_VERSION,NUT_MODEL,0,1},8) || !config_valid(answer)) return false;
        for(unsigned i=0;i<sizeof factory;i++) {
            uint8_t v=answer[i<11?10+i:12+i];
            if(!layer) {
                saved[i]=v;
                if(v!=factory[i]) printf("Setting difference: %s default=%u actual=%u\n",names[i],factory[i],v);
            } else if(saved[i]!=v) {fprintf(stderr,"Setting %s inconsistent\n",names[i]);return false;}
        }
    }
    for(unsigned off=0;off<900;off+=28) {
        unsigned len=900-off<28?900-off:28;
        if(!query((uint8_t[]){0x12,off>>8,off&255,len},4)||memcmp(answer+4,actual+off,len)) {
            fprintf(stderr,"Bulk mismatch near offset %u\n",off);return false;
        }
    }
    printf("Single and bulk match 450/450, non-default positions %u. 15/15 settings stable over five reads.\n",changed);
    return !strict || (!changed && !memcmp(factory,saved,sizeof saved));
}

static void match(CFMutableDictionaryRef filter, CFStringRef key, int value) {
    CFNumberRef number=CFNumberCreate(NULL,kCFNumberIntType,&value);
    CFDictionarySetValue(filter,key,number);
    CFRelease(number);
}

int main(int argc,char **argv) {
    if (argc==2 && !strcmp(argv[1],"--self-test")) {
        uint8_t data[32]={0xda,'N','6','5',NUT_VERSION,NUT_MODEL,0,1,0xac,0,40,40,0,0,0,4,13,0,255,96,135,80,0,30,10,15,15};
        if (!config_valid(data)) return 1;
        data[5]=3-NUT_MODEL;
        if (config_valid(data)) return 1;
        data[5]=NUT_MODEL; data[10]=81;
        if (config_valid(data)) return 1;
        data[10]=40; data[24]=4;
        if (config_valid(data)) return 1;
        puts("v1.1 mock replies: target accepted, wrong model, debounce and sleep errors rejected");
        return 0;
    }
    uint8_t keymap[5*6*15*2];
    bool strict=argc==3 && !strcmp(argv[1],"--compare");
    bool compare=strict || (argc==3 && !strcmp(argv[1],"--details"));
    if (compare) {
        FILE *f=fopen(argv[2],"rb");
        if (!f) return 2;
        bool valid=fread(keymap,1,sizeof keymap,f)==sizeof keymap && fgetc(f)==EOF && !ferror(f);
        fclose(f);
        if (!valid) return 2;
    } else if (argc!=2 || strcmp(argv[1],"--probe")) return 2;
    IOHIDManagerRef hid=IOHIDManagerCreate(NULL,0);
    if (!hid) return 1;
    CFMutableDictionaryRef filter=CFDictionaryCreateMutable(NULL,0,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
    match(filter,CFSTR(kIOHIDVendorIDKey),0x342d);
    match(filter,CFSTR(kIOHIDProductIDKey),NUT_PID);
    match(filter,CFSTR(kIOHIDDeviceUsagePageKey),0xff60);
    match(filter,CFSTR(kIOHIDDeviceUsageKey),0x61);
    CFDictionarySetValue(filter,CFSTR(kIOHIDTransportKey),CFSTR("USB"));
    IOHIDManagerSetDeviceMatching(hid,filter);
    CFRelease(filter);
    CFSetRef devices=IOHIDManagerCopyDevices(hid);
    bool ok=false;
    if (devices && CFSetGetCount(devices)==1) {
        const void *item;
        CFSetGetValues(devices,&item);
        device=(IOHIDDeviceRef)item;
        if (IOHIDDeviceOpen(device,0)==kIOReturnSuccess) {
            IOHIDDeviceRegisterInputReportCallback(device,incoming,sizeof incoming,on_report,NULL);
            IOHIDDeviceScheduleWithRunLoop(device,CFRunLoopGetCurrent(),kCFRunLoopDefaultMode);
            ok=probe() && (!compare || compare_defaults(keymap, strict));
            IOHIDDeviceUnscheduleFromRunLoop(device,CFRunLoopGetCurrent(),kCFRunLoopDefaultMode);
            IOHIDDeviceClose(device,0);
        } else fprintf(stderr,"Cannot open Raw HID device.\n");
    } else fprintf(stderr,"Expected exactly one matching wired NUT65 Raw HID interface.\n");
    if (devices) CFRelease(devices);
    CFRelease(hid);
    return ok ? 0 : 1;
}
