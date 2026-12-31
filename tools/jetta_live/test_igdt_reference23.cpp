/* Standalone C++98 check against the public IGDT touch queue. All tags and
 * screen definitions below are synthetic. No stock skin IDs are assumed. */
#include "display/igdt/igdt_touch.h"
#include "igdt23.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef NDEBUG
#error "Run these tests with assertions enabled"
#endif

static const uint32_t page=17, priority=18;
static const uint64_t stamp=(uint64_t(1)<<32)+23;
static uint64_t target=stamp, sampled=stamp+100;
static IgdtRuntime runtime;
static IgdtSkinTables tables;
static IgdtTouchState queue;
static unsigned callbacks,posts;
static uint32_t hit;
static ui23_page_contact posted;
static unsigned retired;
static const uint8_t* bound_layers;

extern "C" int ui23_igdt_start(const ui23_page_port*,const uint8_t* layers,
                               size_t count,uint8_t screen) {
    assert(count==UI23_LAYER_COUNT && screen==UI23_VEHICLE_SCREEN);
    bound_layers=layers;
    return 1;
}

static void check_layers() {
    IgdtScreen slots[UI23_OPS_SCREEN+1]={};
    slots[UI23_OPS_SCREEN].layer_group=UI23_OPS_LAYER;
    const ui23_page_port port={};
    tables.screens=slots;
    tables.screen_count=sizeof slots/sizeof *slots;
    memset(runtime.layers,IGDT_SCREEN_NONE,sizeof runtime.layers);
    assert(!ui23_igdt_bind(port,tables,runtime,UI23_OPS_SCREEN));
    assert(ui23_igdt_bind(port,tables,runtime,UI23_VEHICLE_SCREEN));
    assert(bound_layers==runtime.layers);
    assert(!ui23_igdt_uncovered(bound_layers,UI23_LAYER_COUNT,UI23_VEHICLE_SCREEN));
    assert(IgdtLayerShowScreen(runtime,tables,UI23_VEHICLE_SCREEN)==IGDT_OK);
    assert(ui23_igdt_uncovered(bound_layers,UI23_LAYER_COUNT,UI23_VEHICLE_SCREEN));
    assert(IgdtLayerShowScreen(runtime,tables,UI23_OPS_SCREEN)==IGDT_OK);
    assert(!ui23_igdt_uncovered(bound_layers,UI23_LAYER_COUNT,UI23_VEHICLE_SCREEN));
    assert(IgdtLayerHideScreen(runtime,tables,UI23_OPS_SCREEN)==IGDT_OK);
    assert(ui23_igdt_uncovered(bound_layers,UI23_LAYER_COUNT,UI23_VEHICLE_SCREEN));
    slots[1].layer_group=28;
    assert(IgdtLayerShowScreen(runtime,tables,1)==IGDT_OK);
    assert(!ui23_igdt_uncovered(bound_layers,UI23_LAYER_COUNT,UI23_VEHICLE_SCREEN));
    slots[UI23_OPS_SCREEN].layer_group=24;
    assert(!ui23_igdt_bind(port,tables,runtime,UI23_VEHICLE_SCREEN));
    bound_layers=NULL;
    tables.screens=NULL;
}

extern "C" uint64_t ui23_native_target() {return target;}
extern "C" void ui23_native_pause() {++retired;target=0;}
extern "C" ui23_page_result ui23_native_tick(const ui23_page_contact* event) {
    if(event) {
        assert(event->target==target && event->sampled_ms==sampled);
        posted=*event;
        ++posts;
    }
    return target?UI23_VISIBLE:UI23_HIDDEN;
}

// Every sample here is drained alone, so nothing is left to finish.
extern "C" int ui23_native_contact(const ui23_page_contact*) {
    assert(!"unexpected second sample");
    return 0;
}

static void route(uint32_t node,const IgdtTouchEvent& ev,void*) {
    hit=node;
    ++callbacks;
    bool accepted=ui23_igdt_route(page,node,target,sampled,ev);
    assert(accepted==(node==page && target!=0));
}

// One sample per drain keeps the original target and timestamp with it.
static void sample(uint32_t action,int x,int y,uint32_t expected,uint32_t flags=0) {
    const IgdtTouchEvent ev={x,y,action};
    ++sampled;
    hit=callbacks=posts=0;
    assert(IgdtTouchEnqueue(queue,ev));
    IgdtTouchProcessQueue(queue,tables,runtime,route,0);
    assert(!queue.count && callbacks==(expected?1u:0u) && hit==expected);
    assert(ui23_igdt_pump()==(target?UI23_VISIBLE:UI23_HIDDEN));
    assert(posts==(expected==page && (target || action==IGDT_TOUCH_RELEASE)?1u:0u));
    if(!posts)return;
    if((flags || !target) && action==IGDT_TOUCH_RELEASE) {
        assert(posted.phase==UI23_UP && posted.x<0 && posted.y<0);
    } else {
        assert(posted.x==x && posted.y==y);
        assert(posted.phase==(flags?UI23_CANCEL:action==IGDT_TOUCH_RELEASE?UI23_UP:
                              action==IGDT_TOUCH_PRESS?UI23_DOWN:UI23_MOVE));
    }
}

int main() {
    check_layers();
    // The reference hit test includes the right and bottom edges.
    const IgdtClipRect clip={0,0,799,479};
    const IgdtGrpFlags group={0,0,0};
    const IgdtNode nodes[]={{0,0,page,-1},{0,0,priority,-1}};
    const IgdtScreen screens[]={{0,"page",0,0,1,0,1,0},{1,"priority",1,1,1,0,1,0}};
    const IgdtTouchPath path={0,2};
    const uint8_t steps[]={0,255};
    tables.screens=screens; tables.screen_count=2;
    tables.nodes=nodes; tables.node_count=2;
    tables.clips=&clip; tables.clip_count=1;
    tables.grp_flags=&group; tables.grp_flag_count=1;
    tables.touch_paths=&path; tables.touch_path_count=1;
    tables.touch_steps=steps; tables.touch_step_count=2;
    memset(runtime.layers,IGDT_SCREEN_NONE,sizeof runtime.layers);
    runtime.layers[0]=0;
    IgdtTouchInit(queue);

    sample(IGDT_TOUCH_PRESS,800,100,0);
    sample(IGDT_TOUCH_RELEASE,400,200,0);
    sample(IGDT_TOUCH_PRESS,0,0,page);
    sample(IGDT_TOUCH_MOVE,2,1,page);
    sample(IGDT_TOUCH_RELEASE,2,1,page);
    assert(!queue.captured);

    // An excursion cancels even a release back inside the captured rect.
    sample(IGDT_TOUCH_PRESS,799,479,page);
    sample(IGDT_TOUCH_MOVE,800,479,page,IGDT_TOUCH_CANCEL_OUTSIDE);
    sample(IGDT_TOUCH_RELEASE,799,479,page,IGDT_TOUCH_CANCEL_OUTSIDE);
    sample(IGDT_TOUCH_PRESS,300,220,page);
    IgdtTouchInvalidateForScreen(queue,0);
    sample(IGDT_TOUCH_RELEASE,300,220,page,IGDT_TOUCH_CANCEL_PAGE);

    // Revoking the target blocks an in-flight release to a captured node.
    sample(IGDT_TOUCH_PRESS,300,220,page);
    target=0;
    runtime.layers[1]=1;
    IgdtTouchInvalidateForScreen(queue,IGDT_SCREEN_NONE);
    sample(IGDT_TOUCH_RELEASE,300,220,page);

    // Higher layer captures the whole contact, even if hidden before UP.
    target=stamp+1;
    sample(IGDT_TOUCH_PRESS,300,220,priority);
    runtime.layers[1]=IGDT_SCREEN_NONE;
    sample(IGDT_TOUCH_RELEASE,300,220,priority);
    target=0;
    sample(IGDT_TOUCH_PRESS,300,220,page);
    sample(IGDT_TOUCH_RELEASE,300,220,page);
    target=stamp+2;
    sample(IGDT_TOUCH_PRESS,300,220,page);
    sample(IGDT_TOUCH_RELEASE,300,220,page);
    assert(!queue.captured);
    // Movement is thinned out. Only real presses can fill the queue.
    const IgdtTouchEvent ev={300,220,IGDT_TOUCH_PRESS};
    for(unsigned i=0;i<=IGDT_TOUCH_QUEUE_LEN;i++)
        assert(ui23_igdt_route(page,page,target,sampled,ev));
    assert(!retired && ui23_igdt_pump()==UI23_HIDDEN && retired==1);
    puts("PASS IGDT C++98 reference queue: capture, cancellation, priority layer and target");
    return 0;
}
