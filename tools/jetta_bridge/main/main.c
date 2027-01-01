// ESP32-S3 with a 3.3 V CAN transceiver and its native USB port on the radio.
// Normal build: listens to the powertrain CAN and never transmits.
// JB_RADIO build: the same listener on the infotainment CAN behind the radio.
// JB_OBD build: asks through the OBD socket. See README.md.
#ifdef JB_OBD
#include "car_bridge.h"
#else
#include "car_listen.h"
#include "nvs.h"
#include "nvs_flash.h"
#endif
#include "driver/twai.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tinyusb.h"
#include "tusb.h"
#ifndef JB_OBD
#include "net_share.h"
#endif

#define CAN_TX GPIO_NUM_4
#define CAN_RX GPIO_NUM_5
static uint32_t clock_ms(void *c) {(void)c;return (uint32_t)(esp_timer_get_time()/1000);}
#ifdef JB_OBD
enum { QUIET_MS=60000, MODULES_MS=600000, REPEAT_MS=5000 };

static int can_send(void *c,unsigned id,const uint8_t *d,unsigned n) {
    (void)c;
    twai_message_t m={.identifier=id,.data_length_code=(uint8_t)n};
    memcpy(m.data,d,n);
    return twai_transmit(&m,pdMS_TO_TICKS(20))==ESP_OK;
}
static int can_receive(void *c,unsigned *id,uint8_t d[8],unsigned ms) {
    (void)c;
    twai_message_t m;
    if(twai_receive(&m,pdMS_TO_TICKS(ms)+1)!=ESP_OK || m.extd || m.rtr || m.data_length_code>8)return -1;
    *id=m.identifier;memcpy(d,m.data,m.data_length_code);
    return m.data_length_code;
}

#endif

#ifdef JB_OBD
enum { NET_LEN=0,INTERFACES=1 };
#else
enum { NET_LEN=85,INTERFACES=3 };
#endif
static tusb_desc_device_t device={
    .bLength=sizeof(tusb_desc_device_t),.bDescriptorType=TUSB_DESC_DEVICE,.bcdUSB=0x0200,
#ifdef JB_OBD
    .bDeviceClass=TUSB_CLASS_VENDOR_SPECIFIC,
#else
    .bDeviceClass=TUSB_CLASS_MISC,.bDeviceSubClass=MISC_SUBCLASS_COMMON,.bDeviceProtocol=MISC_PROTOCOL_IAD,
#endif
    .bMaxPacketSize0=CFG_TUD_ENDPOINT0_SIZE,
    .idVendor=CAR_USB_VENDOR,.idProduct=CAR_USB_PRODUCT,.bcdDevice=0x0100,
    .iManufacturer=1,.iProduct=2,.bNumConfigurations=1};
// The network class writes its address over one of the spare strings.
static const char *text[]={(const char[]){0x09,0x04},"Visteon Studio","Jetta readings, read only","-","-","-","-","-"};
// The class driver wants a pair of endpoints. What arrives on OUT is dropped unread.
static uint8_t configuration[]={
    TUD_CONFIG_DESCRIPTOR(1,INTERFACES,0,TUD_CONFIG_DESC_LEN+TUD_VENDOR_DESC_LEN+NET_LEN,0,100),
    TUD_VENDOR_DESCRIPTOR(0,0,0x01,0x81,64),
#ifndef JB_OBD
    8,11,1,2,2,0x0d,0,0,            // interfaces 1 and 2 are one network card
    9,4,1,0,1,2,0x0d,0,0,           // control
    5,0x24,0,0x10,0x01,
    5,0x24,6,1,2,
#define NET_MAC_AT (TUD_CONFIG_DESC_LEN+TUD_VENDOR_DESC_LEN+8+9+5+5+3)
    13,0x24,15,0,0,0,0,0,0xea,0x05,0,0,0,  // 1514 bytes a frame, address string set at start
    6,0x24,0x1a,0x00,0x01,0,
    7,5,0x82,3,64,0,50,
    9,4,2,0,0,0x0a,0,1,0,           // data, idle
    9,4,2,1,2,0x0a,0,1,0,           // data, running
    7,5,0x83,2,64,0,0,
    7,5,0x03,2,64,0,0,
#endif
};
#ifndef JB_OBD
_Static_assert(sizeof configuration==TUD_CONFIG_DESC_LEN+TUD_VENDOR_DESC_LEN+NET_LEN,"descriptor size");
uint8_t tusb_get_mac_string_id(void);
#endif

static void publish(const uint8_t *p) {
    if(tud_mounted() && tud_vendor_write_available()>=CAR_PACKET){
        tud_vendor_write(p,CAR_PACKET);tud_vendor_write_flush();
    }
    if(tud_vendor_available())tud_vendor_read_flush();
}

static void start_usb(bool access_point) {
    if(access_point)device.bcdDevice=0x0200;       // the radio reads which network this is
#ifndef JB_OBD
    configuration[NET_MAC_AT]=tusb_get_mac_string_id();
#endif
    const tinyusb_config_t usb={.device_descriptor=&device,.string_descriptor=text,
        .string_descriptor_count=sizeof text/sizeof *text,.configuration_descriptor=configuration};
    ESP_ERROR_CHECK(tinyusb_driver_install(&usb));
#ifndef JB_OBD
    ESP_ERROR_CHECK(net_usb());
#endif
}
static void start_can(twai_mode_t mode) {
    const twai_general_config_t g=TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX,CAN_RX,mode);
#ifdef JB_RADIO
    const twai_timing_config_t t=TWAI_TIMING_CONFIG_100KBITS();   // infotainment CAN, behind the radio
#else
    const twai_timing_config_t t=TWAI_TIMING_CONFIG_500KBITS();
#endif
    const twai_filter_config_t f=TWAI_FILTER_CONFIG_ACCEPT_ALL();
    ESP_ERROR_CHECK(twai_driver_install(&g,&t,&f));
    ESP_ERROR_CHECK(twai_start());
}

#ifndef JB_OBD
enum { ENGINE_MS=50, LAMPS_MS=2000, AIR_MS=250 };
void app_main(void) {
    static struct jl_listener l;
    struct car_engine e;
    struct car_module m;
    struct car_climate air;
    uint8_t packet[CAR_PACKET];
    uint16_t serial=0;
    uint32_t engine_at=0,lamps_at=0,air_at=0;
    nvs_handle_t store=0;
    // The outside pressure is learnt with the engine at rest. The radio may
    // power this board after the start, so the last one is kept.
    if(nvs_flash_init()==ESP_OK && nvs_open("jetta",NVS_READWRITE,&store)==ESP_OK) {
        uint8_t kept=0;
        if(nvs_get_u8(store,"baro",&kept)==ESP_OK && kept>=60 && kept<=110)l.baro=kept;
    }else store=0;
    uint8_t saved=l.baro;
    start_usb(net_own(store));
    start_can(TWAI_MODE_LISTEN_ONLY);
    net_wifi(store);
    for(;;) {
        twai_message_t f;
        const int got=twai_receive(&f,pdMS_TO_TICKS(10))==ESP_OK;
        const uint32_t now=clock_ms(0);
        if(got && !f.extd && !f.rtr)jl_frame(&l,now,f.identifier,f.data,f.data_length_code);
        // One count of ripple is no reason to write the flash.
        if(store && (l.baro>saved+1 || l.baro+1<saved)) {
            saved=l.baro;
            if(nvs_set_u8(store,"baro",saved)==ESP_OK)nvs_commit(store);
        }
        if(now-engine_at>=ENGINE_MS) {
            engine_at=now;
            if(jl_engine(&l,now,&e)){car_pack_engine(packet,&e,serial++);publish(packet);}
        }
        if(now-air_at>=AIR_MS) {
            air_at=now;
            if(jl_climate(&l,now,&air)){car_pack_climate(packet,&air,serial++);publish(packet);}
        }
        if(now-lamps_at>=LAMPS_MS) {
            lamps_at=now;
            for(int i=0;i<CAR_MODULES;i++)
                if(jl_module(&l,now,i,&m)){car_pack_module(packet,&m,serial++);publish(packet);}
        }
    }
}
#else
void app_main(void) {
    static struct car_module modules[CAR_MODULES];
    static struct car_engine engine;
    static struct jb_bridge b={.port={0,can_send,can_receive,clock_ms}};
    uint8_t packet[CAR_PACKET];
    uint16_t serial=0;
    uint32_t read_at=0,sent_at=0;
    int next=0,known=0;
    start_usb(false);
    start_can(TWAI_MODE_NORMAL);
    // Listen first: a tester that is already at work is never disturbed.
    for(uint32_t since=clock_ms(0);clock_ms(0)-since<3000;){
        uint8_t d[8];unsigned id;
        jb_receive(&b,&id,d,50);
    }
    for(;;) {
        if(b.foreign) {
            uint8_t d[8];unsigned id;
            for(uint32_t since=clock_ms(0);clock_ms(0)-since<QUIET_MS;){
                b.foreign=0;jb_receive(&b,&id,d,100);
                if(b.foreign)since=clock_ms(0);
            }
            b.foreign=0;engine=(struct car_engine){0};
        }
        jb_engine(&b,&engine);
        car_pack_engine(packet,&engine,serial++);
        publish(packet);
        const uint32_t now=clock_ms(0);
        // One module per turn. Engine answering means ignition on.
        if(engine.baro_kpa && (next || !known || now-read_at>MODULES_MS) && jb_standing(&b)) {
            jb_module(&b,next,&modules[next]);
            next=(next+1)%CAR_MODULES;
            if(!next){known=1;read_at=clock_ms(0);}
        }
        if(now-sent_at>REPEAT_MS) {
            sent_at=now;
            for(int i=0;i<CAR_MODULES;i++)if(modules[i].result){car_pack_module(packet,&modules[i],serial++);publish(packet);}
        }
        twai_status_info_t bus;
        if(twai_get_status_info(&bus)==ESP_OK && bus.state==TWAI_STATE_BUS_OFF){
            // A wiring fault. Stay off the bus until the next power cycle.
            twai_driver_uninstall();
            for(;;)vTaskDelay(pdMS_TO_TICKS(1000));
        }
        vTaskDelay(pdMS_TO_TICKS(engine.baro_kpa?20:1000));
    }
}
#endif
