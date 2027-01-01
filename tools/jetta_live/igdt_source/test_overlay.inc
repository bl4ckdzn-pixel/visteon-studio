// Factory ParkPilot and volume pages drawn by UI23 in the real IGDT scene.
// The pages stay assigned to their layers and keep their touch areas.
#include "ui23_display.h"
static bool allowed = true;
static ui23_parking sample;
static bool TestOverlay(void*, ui23_parking* p) {
    if (p) *p = sample;
    return allowed;
}
// The shim keeps blue in the high byte.
static unsigned at(int x, int y) {
    const unsigned v = gl_fb_shim_test_backbuf()[y*800+x];
    return (v & 255) << 16 | (v & 0xff00) | (v >> 16 & 255);
}
static bool near(const uint8_t* rgb, int x, int y) {
    const unsigned got = at(x,y);
    for (int i=0; i<3; ++i) {
        const int d = int(got >> (16-8*i) & 255) - rgb[(y*800+x)*3+i];
        if (d < -1 || d > 1) return false;
    }
    return true;
}
static void expect(const uint8_t* rgb, int rows) {
    assert(rgb);
    for (int y=0; y<rows; ++y) for (int x=0; x<800; ++x) if (!near(rgb,x,y)) {
        fprintf(stderr,"%d,%d: %06x\n",x,y,at(x,y));
        assert(false);
    }
}
// Theme color of the rail, in any row of the header.
static bool rail() {
    for (int y=0; y<62; ++y) if (at(50,y)==0x489bff) return true;
    return false;
}
static void level(uint8_t value) {
    const uint8_t data[] = {0, value, 0, 0};
    report(63,1,data,sizeof data);
}

int main() {
    const unsigned green=0x00ff00, magenta=0xff00ff;
    gl_fb_shim_test_reset();
    test.now=100;
    hmi_wrapper_igdt_init();
    hmi_wrapper_igdt_show_screen(UI23_VEHICLE_SCREEN);
    vehicle(); draw();
    memset(sample.dist,255,sizeof sample.dist);
    sample.mute=UI23_PARK_ON;

    // Without UI23 as the menu the factory picture is not touched.
    hmi_wrapper_igdt_show_screen(UI23_OPS_SCREEN); draw();
    assert(at(400,240)==green);
    hmi_wrapper_igdt_remove_page(UI23_OPS_SCREEN,0);
    Ui23CoverVehiclePage();
    assert(!Ui23TakesVolume());
    test.grant=1; vehicle(); draw(); draw();
    assert(ui23_native_target());
    assert(!Ui23TakesVolume());          // unknown level: factory strip
    level(12); draw();
    assert(ui23_native_target() && Ui23TakesVolume());
    assert(!rail());                     // the first level is quiet
    test.now+=16; draw(); test.now+=16; draw();
    test.now+=200; level(12); draw();
    assert(rail());           // strip without any change of level
    puts("OK: knob showed the UI23 strip at the same level and no factory page");

    // The factory seat heater popup gives way only while both seats are read.
    assert(!Ui23TakesSeats());
    static ui23_state seats;
    seats.sampled_ms=test.now;
    for (int i=0; i<UI23_AUDIO_VALUES; ++i) seats.audio[i]=-1;
    seats.hour=seats.station_count=-1;
    seats.seat_ready[0]=1;
    assert(ui23_update_state(&seats) && !Ui23TakesSeats());
    seats.seat_ready[1]=1;
    assert(ui23_update_state(&seats) && Ui23TakesSeats());

    hmi_wrapper_igdt_show_screen(UI23_OPS_SCREEN); draw(); draw();
    assert(!ui23_native_target() && !Ui23TakesVolume() && !Ui23TakesSeats());
    expect(ui23_parking_frame(&sample),480);
    const unsigned far = at(615,230);
    sample.dist[5]=5; draw();
    expect(ui23_parking_frame(&sample),480);
    const unsigned near = at(619,230);   // the factory red, whatever the theme
    assert(near!=far && (near>>16)>0x80 && (near>>8&255)<0x30 && (near&255)<0x30);
    opsEvents=0;
    hmi_wrapper_igdt_set_touch_callback(opsContact,0);
    event(3); event(5); draw();
    assert(opsEvents==2);
    hmi_wrapper_igdt_set_touch_callback(0,0);
    puts("OK: ParkPilot drawn by UI23, new distance on the next frame, factory touch kept");

    assert(Ui23DrawsParking());          // camera and braking buttons off
    allowed=false; draw();
    assert(at(400,240)==green && !Ui23DrawsParking());
    allowed=true; draw();
    assert(at(400,240)!=green);
    puts("OK: factory ParkPilot returned whenever UI23 could not draw");

    // Volume over ParkPilot, then over another covered page.
    hmi_wrapper_igdt_remove_page(UI23_OPS_SCREEN,0);
    hmi_wrapper_igdt_show_screen(UI23_VOLUME_SCREEN); draw();
    assert(!Ui23DrawsParking());
    assert(!ui23_native_target() && at(400,240)!=magenta);
    int rows=0;
    const uint8_t* strip=ui23_volume_strip(&rows);
    assert(rows==62); expect(strip,rows);
    allowed=false; draw();
    assert(at(400,240)==magenta);
    allowed=true; draw();
    hmi_wrapper_igdt_remove_page(UI23_VOLUME_SCREEN,0);
    test.grant=2; vehicle(); draw(); draw(); draw();
    assert(ui23_native_target());
    IgdtGlTerm();
    assert(!Ui23TakesVolume() && !test.online);
    puts("OK: volume strip drawn by UI23 over a covered page, then UI23 resumed");
    return 0;
}
