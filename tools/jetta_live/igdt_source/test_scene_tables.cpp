// A synthetic skin for the in-memory scene test. No generated OEM assets.
#ifndef UI23_SCENE_PROBE
#error "Only link this fixture into the host IGDT scene probe"
#endif
#include "display/igdt/igdt_runtime.h"

namespace {
// IgdtRuntimeInit walks every dynamic slot even for a two-screen skin.
const IgdtGrpRecord dynGroups[IGDT_DYN_GRP_COUNT] = {};
const IgdtImgRecord dynImages[IGDT_DYN_IMG_COUNT] = {};
const IgdtTxtRecord dynTexts[IGDT_DYN_TXT_COUNT] = {};
const IgdtTextLayout textLayout = {};
const uint16_t branches[IGDT_BRANCH_COUNT] = {};
const uint16_t states[IGDT_STATE_COUNT] = {};

// The hit test includes both edges. Do not use this clip for drawing.
const IgdtClipRect hitBox = {0, 0, 799, 479};
const IgdtGrpFlags flags = {0x0c, 0, 0};
const IgdtTouchPath path = {0, 2};
const uint8_t steps[] = {0, 255};
const IgdtGrpRecord group = {255, 0, 0, 0, {1,0,0, 0,1,0, 0,0,1}, 0, 0};
const IgdtGrpRecord groups[] = {group, group, group, group};
const IgdtRectRecord rects[] = {
    {255, 0, 0, 800, 480, 0xff404040u},
    {255, 0, 0, 800, 480, 0xff00ff00u},
    {255, 0, 0, 800, 480, 0xffff00ffu}
};
const IgdtNode nodes[] = {
    {0, 1, 1, 2}, // Vehicle touch tag 1
    {0, 1, 2, 3}, // OPS touch tag 2
    {0, 0, (IGDT_KIND_RECT << 24) | 0u, -1},
    {1, 0, (IGDT_KIND_RECT << 24) | 1u, -1},
    {0, 1, 3, 5}, // volume
    {2, 0, (IGDT_KIND_RECT << 24) | 2u, -1}
};

IgdtSkinTables makeTables() {
    static IgdtScreen screens[250];
    for (unsigned i = 0; i < 250; ++i) screens[i].layer_group = IGDT_LAYER_COUNT;
    const IgdtScreen vehicle = {10, "Vehicle", 0, 0, 1, 0, 1, 0};
    const IgdtScreen ops = {26, "OPS", 25, 1, 1, 0, 1, 0};
    screens[10] = vehicle;
    screens[26] = ops;
    const IgdtScreen radio = {0xf9, "Radio", 0, 0, 1, 0, 1, 0};
    screens[0xf9] = radio;
    const IgdtScreen volume = {0xde, "Volume", 24, 4, 1, 0, 1, 0};
    screens[0xde] = volume;
    IgdtSkinTables t = {};
    t.screens = screens;
    t.screen_count = 250;
    t.clips = &hitBox;
    t.clip_count = 1;
    t.text_layouts = &textLayout;
    t.text_layout_count = 1;
    t.nodes = nodes;
    t.node_count = 6;
    t.static_grps = groups;
    t.static_grp_count = 4;
    t.dyn_grps = dynGroups;
    t.dyn_imgs = dynImages;
    t.dyn_txts = dynTexts;
    t.rects = rects;
    t.rect_count = 3;
    t.grp_flags = &flags;
    t.grp_flag_count = 1;
    t.branch_init = branches;
    t.state_init = states;
    t.touch_paths = &path;
    t.touch_path_count = 1;
    t.touch_steps = steps;
    t.touch_step_count = 2;
    return t;
}
} // namespace

extern const IgdtSkinTables g_igdtTablesVw = makeTables();
