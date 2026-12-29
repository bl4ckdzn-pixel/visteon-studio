/* Direct app session for a cooperating host on ARM. Keep the VMF subscription
 * alive when the session hides. A late subscriber may miss power and OPS.
 * Unlike hb_launcher --app, neither starting nor resuming opens any device. */
#include "launcher23.h"
#include <string.h>

static struct {
    struct ui23_host host;
    int calibration[9];
    int connected, drained_idle;
    unsigned delay;
    uint64_t retry_at, last_time, shown;
} app;

int ui23_launcher_start_xy(const struct ui23_host *host) {
    if(app.host.milliseconds || !host || !host->milliseconds || !host->authorized ||
       !host->present || !host->release)return 0;
    app.host=*host;
    return 1;
}

int ui23_launcher_start(const struct ui23_host *host,const int a[9]) {
    if(!a || !a[6] || a[7]!=800 || a[8]!=480 ||
       (int64_t)a[0]*a[4]==(int64_t)a[1]*a[3] || !ui23_launcher_start_xy(host))return 0;
    memcpy(app.calibration,a,sizeof app.calibration);
    return 1;
}

void ui23_launcher_stop(void) {
    app.drained_idle=0;
    if(app.connected)ui23_link_close();
    memset(&app,0,sizeof app);
}

int ui23_launcher_ready(void) {
    return app.drained_idle && ui23_vehicle_status()==UI23_CLEAR;
}

static enum ui23_link_status retry(uint64_t now) {
    if(app.connected)ui23_link_close();
    app.connected=0;
    app.shown=0;
    app.delay=app.delay>=800?1000:(app.delay?app.delay*2:100);
    app.retry_at=now+app.delay;
    return UI23_LINK_LOST;
}

enum ui23_link_status ui23_launcher_step(ui23_inspect inspect,
                                         const struct ui23_touch_report *input) {
    app.drained_idle=0;
    if(!app.host.milliseconds)return UI23_LINK_LOST;
    uint64_t now=app.host.milliseconds(app.host.ctx);
    if(now>UINT64_MAX-65000 || now<app.last_time) {
        ui23_launcher_stop();
        return UI23_LINK_LOST;
    }
    app.last_time=now;
    if(!app.connected) {
        if(now<app.retry_at)return UI23_LINK_LOST;
        if(!ui23_link_open(&app.host))return retry(now);
        app.connected=1;
        input=NULL;
    }

    enum ui23_link_status result=ui23_link_poll(inspect);
    if(result==UI23_LINK_LOST)return retry(now);
    if(result==UI23_MORE)return result;
    app.delay=0;

    // A release during the poll (even a brief popup) invalidates a whole
    // gesture. Only the host may offer a fresh serial after the interruption.
    uint64_t id=app.host.authorized(app.host.ctx);
    if(!id) {
        if(app.shown)ui23_background();
        app.shown=0;
        app.drained_idle=1;
        return UI23_DRAINED;
    }
    if(id!=app.shown) {
        if(app.shown)ui23_background();
        app.shown=0;
        if(!ui23_foreground(id)) {
            if(app.host.authorized(app.host.ctx)==id)app.host.release(app.host.ctx,id);
            return UI23_DRAINED;
        }
        if(app.calibration[6] && !ui23_calibrate(id,app.calibration))return UI23_DRAINED;
    } else if(input && app.calibration[6]) {
        ui23_input_report(input);
    }
    if(!ui23_draw()) {
        ui23_background();
        app.shown=0;
        return UI23_DRAINED;
    }
    app.shown=id;
    return UI23_PRESENTED;
}
