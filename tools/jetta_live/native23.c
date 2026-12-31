/* Native page, driven only by the display owner's event loop. Never open
 * a second window, subscribe as the HMI or read the shared touch device. */
#include "native23.h"
#include "igdt23.h"
#include "launcher23.h"
#include "texture23.h"
#include "touch_owner23.h"

static struct ui23_page_port port;
static struct ui23_touch_owner touch;
static uint64_t epoch, retired, expires, cancelled_contact;
static int held, parking_seen;
static const uint8_t *layers;
static uint8_t page;

static uint64_t now(void) { return port.milliseconds(port.ctx); }

static uint64_t joint_focus(void *ctx) {
    if(!port.foreground)return 0;
    uint64_t grant=port.foreground(ctx);
    if(layers && !ui23_igdt_uncovered(layers,UI23_LAYER_COUNT,page)) {
        // Even a grant first seen while covered must not outlive the cover.
        if(grant>retired)retired=grant;
        return 0;
    }
    return grant;
}

static uint64_t owner(void *ctx) {
    if(!epoch || (expires && now()>=expires))return 0;
    return joint_focus(ctx)==epoch ? epoch : 0;
}

static void drop(void *ctx,uint64_t id) {
    if(!id || id!=epoch)return;
    if(id>retired)retired=id;
    epoch=expires=0;
    // The display task may already have queued a target-zero lift after
    // OPS appeared. The render thread observes the loss later. Set the
    // cancellation floor to our last sample, not this delayed render tick.
    // A zero-target lift can only rearm, never deliver coordinates or tap.
    if(touch.serial)
        cancelled_contact=touch.state!=UI23_IDLE ? touch.serial : 0;
    ui23_touch_target(&touch,0,touch.last_ms,held);
    port.retire(ctx,id);
}

static int show(void *ctx,uint64_t id,const uint8_t *rgb,uint64_t until) {
    if(!id || owner(ctx)!=id || now()>=until)return 0;
    unsigned tex=port.back_texture(ctx,id);
    if(!tex || owner(ctx)!=id || !ui23_upload_rgb(tex,rgb))return 0;
    // ParkPilot may have preempted during the upload. Only the owner can
    // atomically revalidate and publish the private texture.
    int pressed=-1;
    if(owner(ctx)!=id || now()>=until || !port.publish(ctx,id,tex,until,&pressed))return 0;
    expires=until;
    held=pressed!=0;
    return owner(ctx)==id;
}

int ui23_native_prepare(void *ctx,uint64_t (*milliseconds)(void *)) {
    if(port.milliseconds || !milliseconds)return 0;
    struct ui23_host host={ctx,milliseconds,owner,show,drop};
    if(!ui23_launcher_start_xy(&host))return 0;
    port.ctx=ctx;
    port.milliseconds=milliseconds;
    return 1;
}

int ui23_native_start(const struct ui23_page_port *p) {
    if(port.foreground || !p || !p->milliseconds || !p->foreground ||
       !p->back_texture || !p->publish || !p->retire)return 0;
    if(!port.milliseconds && !ui23_native_prepare(p->ctx,p->milliseconds))return 0;
    // Preserve the startup subscription and its timestamp domain. Attaching
    // another page owner requires a full stop and fresh vehicle reports.
    if(port.ctx!=p->ctx || port.milliseconds!=p->milliseconds)return 0;
    port=*p;
    return 1;
}

int ui23_igdt_start(const struct ui23_page_port *p,const uint8_t *stack,
                    size_t count,uint8_t assigned) {
    if(!stack || count!=UI23_LAYER_COUNT || assigned==UI23_LAYER_EMPTY ||
       assigned==UI23_OPS_SCREEN || !ui23_native_start(p))return 0;
    layers=stack;
    page=assigned;
    return 1;
}

void ui23_native_pause(void) {
    if(!port.foreground)return;
    ui23_background();
    // The launcher may still be draining, with no committed frame.
    if(epoch)drop(port.ctx,epoch);
}

void ui23_native_stop(void) {
    if(!port.milliseconds)return;
    ui23_native_pause();
    ui23_launcher_stop();
    layers=NULL;
    port=(struct ui23_page_port){0};
    touch=(struct ui23_touch_owner){0};
    cancelled_contact=0;
    held=0;
    // Keep the high-water mark across reinitialization in this process.
}

// Notice a veto even before the first frame or in the middle of a batch.
// Only the fully drained path may accept a new offer.
static void observe_loss(void) {
    if(epoch && !owner(port.ctx))ui23_native_pause();
    else if(!epoch && layers && !ui23_igdt_uncovered(layers,UI23_LAYER_COUNT,page))
        (void)joint_focus(port.ctx);
}

uint64_t ui23_native_target(void) {
    observe_loss();
    return epoch && touch.serial &&
           ui23_touch_generation(epoch)==touch.serial ? touch.serial : 0;
}

static void deliver(const struct ui23_page_contact *e) {
    struct ui23_touch_event out;
    if(e && ui23_touch_filter(&touch,e->target,e->sampled_ms,now(),e->phase,e->x,e->y,&out)
       && out.serial && out.serial==ui23_native_target())
        ui23_touch(epoch,out.phase,out.x,out.y);
}

// Another sample of the page already on screen, without painting again.
int ui23_native_contact(const struct ui23_page_contact *event) {
    uint64_t target=ui23_native_target();
    if(!event || !target || event->target!=target)return 0;
    deliver(event);
    return 1;
}

// A lift can already be queued with the outgoing page's stamp when VMF
// revokes the page. It may end that specific hold while nobody owns touch,
// never start a gesture or release a later page's contact.
static void finish_hold(const struct ui23_page_contact *event) {
    if(!event || touch.serial || event->phase!=UI23_UP)return;
    if(event->target && (event->target!=cancelled_contact || touch.state!=UI23_WAIT_UP))return;
    const struct ui23_page_contact lift={0,event->sampled_ms,UI23_UP,-1,-1};
    deliver(&lift);
    if(touch.state==UI23_IDLE)cancelled_contact=0;
}

// Before the first frame, owner() must return zero. Record even a brief
// veto while polling, then discard the pending offer outside the inspector.
static void observe_parking(const uint8_t *packet,size_t length) {
    (void)packet;
    (void)length;
    if(!parking_seen && ui23_vehicle_status()==UI23_PARKING)parking_seen=1;
}

int ui23_native_prime(void) {
    // With no epoch, owner() always returns zero, so launcher_step can
    // only drain the existing connection. Only native_tick may take an offer.
    if(!port.milliseconds || epoch)return 0;
    parking_seen=0;
    enum ui23_link_status result=ui23_launcher_step(observe_parking,NULL);
    return result==UI23_DRAINED && !parking_seen && ui23_launcher_ready();
}

enum ui23_page_result ui23_native_tick(const struct ui23_page_contact *event) {
    if(!port.milliseconds)return UI23_OFFLINE;
    observe_loss();
    uint64_t prior=epoch;
    parking_seen=0;
    enum ui23_link_status result=ui23_launcher_step(port.foreground && !prior ? observe_parking : NULL,NULL);
    if(!port.foreground) {
        // Ignore input completely, even on an empty vehicle queue. No
        // display callbacks exist during this phase.
        if(result==UI23_MORE)return UI23_PENDING;
        return result==UI23_DRAINED ? UI23_HIDDEN : UI23_OFFLINE;
    }
    // Before the first frame the launcher cannot see a pending host grant.
    // A lost link invalidates it just like parking. With an active epoch,
    // teardown already releases that serial and the host may offer another.
    if(!prior && (parking_seen || result==UI23_LINK_LOST)) {
        uint64_t offer=joint_focus(port.ctx);
        if(offer>retired) {
            retired=offer;
            port.retire(port.ctx,offer);
        }
    }
    // Ask only after draining, never cache an early offer or infer access
    // from power, gear, page ID or absence of obstacles.
    if(!prior && !epoch && !parking_seen && result==UI23_DRAINED && ui23_launcher_ready()) {
        uint64_t fresh=joint_focus(port.ctx);
        if(fresh>retired) {
            epoch=fresh;
            ui23_set_request_handler(port.navigate);
            result=ui23_launcher_step(NULL,NULL);
        }
    }
    if(result==UI23_MORE) {
        // Even an uncommitted offer can lose input during this batch.
        observe_loss();
        return UI23_PENDING;
    }
    if(result!=UI23_PRESENTED || !owner(port.ctx)) {
        if(epoch)ui23_native_pause();
        if(event && !event->target && event->phase!=UI23_UP)deliver(event);
        else finish_hold(event);
        return result==UI23_LINK_LOST ? UI23_OFFLINE : UI23_HIDDEN;
    }
    uint64_t target=ui23_touch_generation(epoch);
    if(!epoch)return UI23_HIDDEN;
    // If VW's last lift arrived with the grant, validate it against the
    // outgoing target before switching. Never relabel it as our input.
    if(target && !touch.serial && event && event->phase==UI23_UP) {
        finish_hold(event);
        event=NULL;
    }
    if(target!=touch.serial) {
        ui23_touch_target(&touch,target,now(),held);
        cancelled_contact=0;
    }
    deliver(event);
    return epoch ? UI23_VISIBLE : UI23_HIDDEN;
}
