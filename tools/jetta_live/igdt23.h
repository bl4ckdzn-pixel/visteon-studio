#ifndef JETTA_IGDT23_H
#define JETTA_IGDT23_H
#include "native23.h"

#ifdef __cplusplus
#include "display/igdt/igdt_touch.h"
extern "C" {
#endif

// IGDT layer indices are not screen IDs. The display owner provides a
// stable, read-only view for the whole session, with access serialized
// against layer transitions. This is an additional veto, never a grant.
enum { UI23_LAYER_COUNT=29, UI23_LAYER_EMPTY=0xff,
       UI23_VEHICLE_SCREEN=0x0a, UI23_OPS_SCREEN=0x1a, UI23_OPS_LAYER=25,
       UI23_VOLUME_SCREEN=0xde, UI23_VOLUME_LAYER=24, UI23_VOLUME_POPUP=0x88, UI23_SEATS_POPUP=0x8d,
       UI23_CLIMATE_SCREEN=0x1f };
int ui23_igdt_uncovered(const uint8_t *layers,size_t count,uint8_t page);
int ui23_igdt_start(const struct ui23_page_port *port,const uint8_t *layers,
                    size_t count,uint8_t page);

// One display producer, after the owner's hit test. Keep the original
// target stamp and monotonic time captured when the input was sampled.
// The dispatch thread must never call GL or query ui23_native_target().
int ui23_igdt_post(uint64_t target,uint64_t sampled_ms,int32_t x,int32_t y,uint32_t type);
// One render consumer. Use instead of ui23_native_tick on the GLES thread.
// The host still withdraws focus synchronously, outside this input queue.
enum ui23_page_result ui23_igdt_pump(void);

#ifdef __cplusplus
}
// Called by the host once per runtime, before its first frame, with the
// page it has explicitly assigned. Never infer a page from the current ID.
inline bool ui23_igdt_bind(const ui23_page_port& port,const IgdtSkinTables& tables,
                           const IgdtRuntime& runtime,uint8_t page) {
    if(!tables.screens || page>=tables.screen_count || tables.screen_count<=UI23_OPS_SCREEN ||
       IgdtScreenLayer(tables,page)!=0 ||
       IgdtScreenLayer(tables,UI23_OPS_SCREEN)!=UI23_OPS_LAYER)return false;
    return ui23_igdt_start(&port,runtime.layers,sizeof runtime.layers,page)!=0;
}
// Source interface for the public IGDT reconstruction, not a binary cast.
// The host binds one full 800 x 480 node to this page. It provides its own
// node tag, and transfers the sample stamp along with the event.
inline bool ui23_igdt_route(uint32_t assigned_node,uint32_t actual_node,
                            uint64_t target,uint64_t sampled_ms,const IgdtTouchEvent& ev) {
    if(assigned_node!=actual_node)return false;
    if(!target) {
        // A capture can end after our page has been covered. Report only
        // the physical lift, never its position or a click on the new page.
        if((ev.type&0x3fffffffu)==IGDT_TOUCH_RELEASE)
            ui23_igdt_post(0,sampled_ms,-1,-1,ev.type);
        return false;
    }
    // The dispatcher's return value means consumed. Even on overflow,
    // never let a touch already assigned to us fall through to another page.
    ui23_igdt_post(target,sampled_ms,ev.x,ev.y,ev.type);
    return true;
}
#endif
#endif
