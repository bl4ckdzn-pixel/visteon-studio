// Real LS tables and raster files. The test sets the screen stack itself,
// without Qt, hardware, vehicle data or a running OEM application.
static uint64_t currentOffer() {
    const Ui23Owner& owner=Ui23OriginalOwner();
    assert(Ui23LockDisplay());
    const uint64_t id=owner.jointGrant(owner.ctx);
    Ui23UnlockDisplay();
    return id;
}

static void transientOps(bool sameBatch, bool liftQueued=false) {
    // VMF may revoke focus before VPageManager inserts an OPS layer. No
    // Pause, Resume or replacement of the active vehicle page takes place.
    const uint8_t opened[] = {0x4b,1,1,0}, closed[] = {0x4b,2,0,0};
    const uint64_t before = ui23_native_target();
    const unsigned previous = callbacks[2];
    assert(before && pages.screen==UI23_VEHICLE_SCREEN && !pages.ops);
    hmi_wrapper_igdt_touch_event(100,125,3); // hold the Radio tile
    tick();
    assert(ui23_native_target()==before);
    // An UP sampled before VMF revokes the frame keeps the old stamp.
    if (liftQueued) hmi_wrapper_igdt_touch_event(100,125,5);
    report(112,1,opened,sizeof opened);
    if (!sameBatch) {
        tick();
        assert(!ui23_native_target() && ui23_vehicle_status()==UI23_PARKING);
    }
    report(112,1,closed,sizeof closed);
    tick();
    assert(ui23_vehicle_status()==UI23_CLEAR && ui23_native_target()!=before);
    for (int i=0; i<5 && !ui23_native_target(); ++i) tick();
    const uint64_t resumed = ui23_native_target();
    assert(resumed && resumed!=before);
    if (!liftQueued) hmi_wrapper_igdt_touch_event(100,125,5);
    tick(); tick();
    assert(ui23_native_target()==resumed && callbacks[2]==previous);
    assert(pages.requests==1 && pages.screen==UI23_VEHICLE_SCREEN);
}

static int OwnerCases() {
    setvbuf(stdout, 0, _IONBF, 0);
    static uint32_t stock[800*480], base[800*480];
    gl_fb_shim_test_reset();
    hmi_wrapper_igdt_init();
    startTestInput();
    hmi_wrapper_igdt_set_touch_callback(Receive,0);
    service.car.opsSensorCount[0]=service.car.opsSensorCount[1]=4;
    memset(service.car.opsDist,0xff,sizeof service.car.opsDist);
    pages.base.active=service.run=true;
    service.powerState=3;
    service.startup=2;
    pages.screen=UI23_VEHICLE_SCREEN;
    hmi_wrapper_igdt_show_screen(UI23_VEHICLE_SCREEN);
    hmi_wrapper_igdt_show();
    assert(!ui23_native_target());
    memcpy(base,gl_fb_shim_test_backbuf(),sizeof base);
    // Capture an independent reference while no UI23 page is assigned.
    hmi_wrapper_igdt_show_screen(UI23_OPS_SCREEN);
    hmi_wrapper_igdt_show();
    assert(!ui23_native_target());
    memcpy(stock,gl_fb_shim_test_backbuf(),sizeof stock);
    unsigned changed=0, lit=0;
    for (unsigned i=0; i<800*480;++i) {
        if (stock[i]!=base[i]) ++changed;
        if ((stock[i]&0xffffffu)!=0 && stock[i]!=0xff404040u) ++lit;
    }
    printf("5532 LS: OPS layer changed %u pixels, %u colored pixels\n",changed,lit);
    assert(changed>1000 && lit>1000);
    hmi_wrapper_igdt_remove_page(UI23_OPS_SCREEN,0);
    pages.screen=0xf9;
    hmi_wrapper_igdt_show_screen(0xf9);
    vehicle();
    standby();
    VDisplayProxy::Instance()->lock=0;
    tick(); tick();
    assert(pages.requests==1 && !ui23_native_target());
    Ui23VehiclePage(&pages.base,true);
    // Separate the owner's first offer from its first GL frame. Even an
    // OPS indication entirely inside that frame must retire the offer.
    Ui23DisplayTick(&pages,VDisplayProxy::Instance(),&service,&service);
    const uint64_t pending=currentOffer();
    assert(pending && !ui23_native_target());
    const uint8_t opened[]={0x4b,1,1,0}, closed[]={0x4b,2,0,0};
    report(112,1,opened,sizeof opened);
    report(112,1,closed,sizeof closed);
    hmi_wrapper_igdt_show();
    assert(!currentOffer() && !ui23_native_target() && ui23_vehicle_status()==UI23_CLEAR);
    tick(); tick();
    const uint64_t old=ui23_native_target();
    assert(currentOffer()>pending && pages.requests==1);
    assert(old && memcmp(stock,gl_fb_shim_test_backbuf(),sizeof stock));
    assert(memcmp(base,gl_fb_shim_test_backbuf(),sizeof base));
    ops(true);
    tick();
    assert(!ui23_native_target());
    assert(!memcmp(stock,gl_fb_shim_test_backbuf(),sizeof stock));
    touch(3); touch(5); tick();
    assert(!callbacks[2]);
    hmi_wrapper_igdt_touch_event(748,32,3);
    hmi_wrapper_igdt_touch_event(748,32,5);
    tick();
    assert(callbacks[2]==2);
    ops(false);
    tick(); tick();
    assert(ui23_native_target() && ui23_native_target()!=old && pages.requests==1);
    assert(memcmp(stock,gl_fb_shim_test_backbuf(),sizeof stock));
    transientOps(false);
    transientOps(true);
    transientOps(true,true);
    // The very first fresh tap must still reach Radio exactly once.
    hmi_wrapper_igdt_touch_event(100,125,3); tick();
    hmi_wrapper_igdt_touch_event(100,125,5); tick();
    tick(); tick(); tick();
    assert(pages.requests==2 && pages.screen==0xf9 && !ui23_native_target());
    assert(callbacks[2]==2);
    puts("OK: VMF OPS on pending offer and active page, queued lift, no stale click");
    IgdtGlTerm();
    assert(!test.online);
    puts("\nOK: LS static OPS artwork identical before and after UI23, touch dispatch and resume");
    return 0;
}
