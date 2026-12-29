"""Integrate with a fresh source copy of rcd330-fw b9f86a66. No binary edits."""
import argparse
from hashlib import sha256
from pathlib import Path
from shutil import copyfile, copytree

GL = 'display/igdt/igdt_gl.cpp'
SCENE = 'display/igdt/igdt_scene.cpp'
WRAPPER = 'display/igdt/extend/igdt_wrapper.cpp'
TOUCH = 'display/igdt/igdt_touch.cpp'
READER = 'display/multitouch/vmultitouch.cpp'
INPUT = 'control_logic/input/input_decoders.h'
PAGES = 'display/page/base/pagemanager.cpp'
CAR = 'display/page/car/vcar_entry_main.cpp'
TASK = 'display/vdisplaytask.cpp'
MAIN = 'main.cpp'
VMF = 'service/vmf/VmfThread.cpp'
CMAKE = 'CMakeLists.txt'
DIGESTS = {
    INPUT: '3d02132628c9868a197313e77233f645b4858bcbef088cb86462552b684fa26c',
    READER: '6d3068eb5f0e7e92d5bbdeb4de640b01e2ceede363f5596207baf0d1c65afde6',
    VMF: '881309e5474be09313eaa4d4a34756ee3f126ca9dbc6f256a21b5e73a5dfa054',
    MAIN: 'b6fd161983206c32e49762d4b0324c4f962f5ae25f8ab3bd1becd98740d56dd0',
    TOUCH: 'e51db704b7bdc321b6d237ddf2d31d4807bae84b97e380dcff092348be364ee4',
    PAGES: 'c2cafdb9a68b0bc8c1ea9da383e821c933187bab582f856566552d901a95c73d',
    CAR: 'e5af52a3228d6df8277c952fa22211b8ef4065be577c1fdb1658909ce6c5e7d2',
    TASK: '4823b25c4fa4e6025096ef70ad2bfff80c887fd704702e8646121ada9d6cc340',
    GL: '76de37bf0b167b99c7f7e7e273f10296f783d160f512e08a93f743c011d89949',
    SCENE: '9eaf849183d5f85bde25d0304a9371dc8247130bfbdc8aa15d8f264b87f65948',
    WRAPPER: '0462abb8290593c585c13c503896a7119775f573e67b1fe3cb0d6d339ef252ae',
    CMAKE: 'b84d0c25b338f43c88449ed81625cb34d70ba24c09fa5109507c27b69cdd2be0',
}


def prepare(src, dst, objects_only=False, passive_ls=False):
    src, dst = src.resolve(), dst.resolve()
    if src in dst.parents or dst.exists() or any(p.is_symlink() for p in src.rglob('*')):
        raise SystemExit("Use a clean source tree and a fresh output path outside it")
    files = {}
    for name, expected in DIGESTS.items():
        raw = (src / name).read_bytes()
        if sha256(raw).hexdigest() != expected:
            raise SystemExit('Expected upstream b9f86a66 for ' + name)
        files[name] = raw.decode('utf8')

    def edit(name, old, new, count=1):
        if files[name].count(old) != count:
            raise SystemExit('Unexpected layout in ' + name + ' at ' + old)
        files[name] = files[name].replace(old, new)

    # The existing control proxies register first. Select this transport
    # before the IGDT renderer or the VMF reader can start.
    edit(MAIN, '#include "service/vmf/VmfThread.h"',
         '#include "service/vmf/VmfThread.h"\n#include "ui23_scene.h"\n#include "ui23_vmf_listener.h"')
    edit(MAIN, '    control->Init();\n    control->Run();', '''    control->Init();
    const Ui23Owner& ui23Owner = Ui23OriginalOwner();
    Ui23VmfListener::Attach(*VmfThread::Instance(), ui23Owner.milliseconds, ui23Owner.ctx);
    control->Run();''')
    # A failed blocking receive never reaches the listeners. Veto UI23
    # immediately, leaving the original dispatch and retry path intact.
    files[VMF] = '#include "host_vmf23.h"\n' + files[VMF]
    edit(VMF, '''            Dispatch(buf);
        }
    } while (!m_stop);''', '''            Dispatch(buf);
        } else {
            ui23_host_vmf_lost();
        }
    } while (!m_stop);
    ui23_host_vmf_lost();''')
    for name in (GL, SCENE, WRAPPER):
        files[name] = '#include "ui23_scene.h"\n' + files[name]
    for name in (CAR, TASK, WRAPPER, PAGES):
        files[name] = '#include "ui23_display.h"\n' + files[name]
    for name in (TOUCH, WRAPPER, PAGES):
        files[name] = '#include "ui23_park_touch.h"\n' + files[name]
    # A miss on one of the four OPS touch paths otherwise falls through
    # to the base page. Cover raw events, widget dispatch and IGDT hit testing.
    hit = '            const uint8_t sid = rt.layers[layer];'
    edit(TOUCH, hit, hit + '''
            if (Ui23ParkCovers(layer, sid, rt.layers[UI23_OPS_LAYER])) continue;''')
    # The page manager holds its recursive lock at all these sites. A
    # requested native window takes priority even before factory lookup.
    edit(PAGES, '    if (!ScreenHasPhase2Page(scr_id)) {', '''    if (Ui23ProtectedIndex(scr_id) >= 0) {
        Ui23PageContacts().transition();
        Ui23ProtectedWindow(scr_id, FindPage(scr_id));
    }
    if (!ScreenHasPhase2Page(scr_id)) {''')
    edit(PAGES, '    page->SetScreenId(scr_id);', '''    if (scr_id == UI23_OPS_SCREEN || Ui23ProtectedIndex(scr_id) >= 0)
        Ui23PageContacts().transition();
    Ui23ProtectedWindow(scr_id, page);
    page->SetScreenId(scr_id);''')
    edit(PAGES, '    target->active = false;', '''    if (scr_id == UI23_OPS_SCREEN || Ui23ProtectedIndex(scr_id) >= 0)
        Ui23PageContacts().transition();
    target->active = false;''')
    edit(PAGES, '    target->scr_id = kNoScreen;', '''    target->scr_id = kNoScreen;
    Ui23ProtectedRemoved(scr_id, m_deferred_delete);''')
    # Screens without a factory never reach the removal above. The host's
    # own close request for them lands here, with no page to stop.
    unbuilt = '    if (scr_id == kScrUnsupportedPopup) {'
    edit(PAGES, unbuilt, '    Ui23ProtectedCancelled(scr_id);\n' + unbuilt)
    for dispatch in ('OnTouchEvent', 'OnIgdtTouchEvent'):
        start = files[PAGES].index('void VPageManager::' + dispatch + '(')
        end = files[PAGES].index('\n}', start)
        original = files[PAGES][start:end]
        loop = '    for (int i = m_top; i >= 0; --i) {'
        if original.count(loop) != 1:
            raise SystemExit('Unexpected page dispatch loop in ' + dispatch)
        if dispatch == 'OnTouchEvent':
            phases = 'raw_type == 3, raw_type == 5'
        else:
            phases = '(ev.type & 0xff) == IGDT_TOUCH_PRESS, (ev.type & 0xff) == IGDT_TOUCH_RELEASE'
        # One latch per stream in the singleton, under VPageManager's mutex.
        # A higher-priority window can finish its own capture unchanged.
        stream = 'raw' if dispatch == 'OnTouchEvent' else 'widget'
        gate = '''    Ui23ParkContact& contact = Ui23PageContacts().''' + stream + ''';
    const uint8_t parking = GetLayerScreen(UI23_OPS_LAYER);
    const bool crossed = contact.crossed(m_layers[0].scr_id, parking, ''' + phases + ''');
''' + loop + '''
        if (Ui23ParkCovers(i, m_layers[i].scr_id, parking)) continue;
        if (crossed && ((i == 0 && Ui23LaunchBase(m_layers[i].scr_id)) ||
                        (i == UI23_OPS_LAYER && parking == UI23_OPS_SCREEN))) continue;'''
        edit(PAGES, original, original.replace(loop, gate))
    files[TASK] = ('#include "control_logic/subsystem/bap/vbapproxy.h"\n'
                   '#include "display/page/base/basepage.h"\n' + files[TASK])
    timer = 'void VDisplayTask::OnDisplayTimeOut() {'
    edit(TASK, timer, timer + '''
    Ui23DisplayTick(VPageManager::Instance(), VDisplayProxy::Instance(),
                    VPowerProxy::Instance(), VBAPProxy::Instance());''')
    if passive_ls:
        # Optional visual regression in the emulator. The normal build
        # keeps forwarding all protected pages to its original host.
        for name in (PAGES, TASK):
            files[name] = '#include "ui23_passive.h"\n' + files[name]
        files[PAGES] = '#include "ls_artwork_probe.h"\n' + files[PAGES]
        # Show the native foreground before the first radio frame if a
        # lock report already arrived. Do not wait for the 20 ms timer.
        entry = '    page->SetScreenId(scr_id);'
        edit(PAGES, entry, '''    if (layer == 0 && Ui23LaunchBase(scr_id) &&
        GetBaseScreen() == IGDT_SCREEN_NONE &&
        VDisplayProxy::Instance()->GetSafeCodeLockState() == 1 &&
        !IsScreenShown(UI23_OPS_SCREEN) &&
        GetLayerScreen(15) == IGDT_SCREEN_NONE && GetLayerScreen(26) == IGDT_SCREEN_NONE)
        ShowPage(0xe8);
    page->SetScreenId(scr_id);''')
        notify = '        Ui23ProtectedWindow(scr_id, FindPage(scr_id));'
        edit(PAGES, notify, notify + '''
        Ui23PassiveShow<Ui23LsArtwork>(this, scr_id);
        return;''')
        edit(TASK, timer, timer + '''
    Ui23PassiveTick(VPageManager::Instance(), VDisplayProxy::Instance());''')
        touch = 'void VDisplayTask::OnTouchEvent(VMULTITOUCH_DATA data) {'
        edit(TASK, touch, touch + '''
    VPageManager* pages = VPageManager::Instance();
    if (Ui23PassiveVisible(pages) && !pages->IsScreenShown(UI23_OPS_SCREEN)) return;''')
        # Never dispatch a queued press to these layers or the pages
        # underneath them. Native OPS above layer 15 stays independent.
        check = '        if (Ui23ParkCovers(i, m_layers[i].scr_id, parking)) continue;'
        edit(PAGES, check, '''        if (m_layers[i].active && Ui23ProtectedIndex(m_layers[i].scr_id) >= 0) return;
''' + check, 2)
    for event in ('Pause', 'Stop'):
        method = 'void VCarEntryMain::' + event + '() {'
        edit(CAR, method, method + '\n    Ui23VehiclePage(this, false);')
    for event in ('Start', 'Resume'):
        start = files[CAR].index('void VCarEntryMain::' + event + '() {')
        end = files[CAR].index('\n}', start)
        original = files[CAR][start:end]
        edit(CAR, original, original + '\n    Ui23VehiclePage(this, IsActive());')
    files[WRAPPER] += '''
bool Ui23LockDisplay() {
    return g_igdtMutexReady && pthread_mutex_lock(&g_igdtMutex) == 0;
}
void Ui23UnlockDisplay() { pthread_mutex_unlock(&g_igdtMutex); }
bool Ui23DisplayAllowed() {
    const VDisplayProxy* display = VDisplayProxy::Instance();
    return g_igdtGlReady && g_touchPermit && Ui23InputReady() && !VDiagProxy::Instance()->GetDiagMode() &&
           !VDiagProxy::Instance()->GetEolTouchBlock() &&
           display->GetSafeCodeLockState() == 0 && !display->ScreenOffEnabled() &&
           display->GetTopPopPage() == VDisplayProxy::kPopPageCount;
}
bool Ui23SingleLayer(uint8_t id) {
    return ui23_igdt_uncovered(IgdtGetRuntime().layers, IGDT_LAYER_COUNT, id) != 0;
}
bool Ui23InputIdle() {
    // Hold the initial navigation until the previous page has processed
    // its release. Never copy touch coordinates from that page.
    return g_hardkeyPermit && !g_touchState.captured && !g_touchState.count;
}
'''
    # glEnable(GL_TEXTURE_2D) belongs to the fixed pipeline, not ES 2.0.
    # Do not discard or mask other GL errors when validating an upload.
    edit(GL, 'glEnable(GL_TEXTURE_2D);', '/* GLES2 sampler in shader */', 4)
    # Record only the local probe's artwork requests to keep the in-memory
    # ARM fixture small. No logging in the target application.
    load_ovg = '    if (!IgdtLoadOvgRaw(e, kTexRoot, pixels, &format, &type)) {'
    edit(GL, load_ovg, r'''#if defined(UI23_SCENE_PROBE) && !defined(__arm__)
    log_simple("IGDT", "\nUI23_ART %s\n", e.path);
#endif
''' + load_ovg)
    # The local test reads the staged LS artwork from the temporary working
    # directory. The ARM application always uses its normal /opt root.
    edit(GL, 'const char* const kTexRoot = "/opt";', '''#if defined(UI23_SCENE_PROBE) && !defined(__arm__)
const char* const kTexRoot = ".";
#else
const char* const kTexRoot = "/opt";
#endif
''')
    edit(GL, 'void IgdtGlTerm() {', 'void IgdtGlTerm() {\n    Ui23SceneClose();')
    edit(GL, 'void IgdtSwap() {', '''extern "C" GLenum glGetError();
static bool SwapFrame(bool checked) {''')
    edit(GL, 'if (!g_gl.drawn) return;', 'if (!g_gl.drawn) return false;')
    edit(GL, '    eglSwapBuffers(g_gl.display, g_gl.surface);',
         '''    if (checked && glGetError()) return false;
    if (!eglSwapBuffers(g_gl.display, g_gl.surface)) return false;''')
    tail = '        VPowerProxy::Instance()->SendWakeStateToPowerAgent(2);\n    }\n'
    edit(GL, tail + '}', tail + '''    return true;
}
void IgdtSwap() { (void)SwapFrame(false); }
bool Ui23SwapChecked() { return SwapFrame(true); }''')
    files[GL] += '\n#include "ui23_gl.inc"\n'
    walk = '    WalkNodes(sc, (int32_t)screen.root_first, screen.root_count);'
    edit(SCENE, walk, '''    if (screen.id == UI23_VEHICLE_SCREEN && Ui23DrawAssignedPage()) return;
''' + walk)
    edit(WRAPPER, '        if (g_igdtGlReady && IgdtConsumeDirty(rt)) {',
         '''        const Ui23Owner& owner = Ui23OriginalOwner();
        if (owner.hostLocked && VDisplayProxy::Instance()->GetSafeCodeLockState() == 1)
            owner.hostLocked();
        const bool presented = g_igdtGlReady &&
            Ui23SceneOpen(owner, g_igdtTablesVw, rt) &&
            Ui23SceneFrame(g_touchState.captured != 0);
        if (g_igdtGlReady && !presented && IgdtConsumeDirty(rt)) {''')
    # Preserve the sampling time and input generation across the queued
    # Qt connection. BuildMultiTouchData clears its output, so assign the
    # stamp only after decoding. This struct belongs to the source build.
    files[INPUT] = '#include "ui23_sample.h"\n' + files[INPUT]
    # Preserve the Qt signal spelling but change the C++ ABI name so that
    # stale moc, decoder or receiver objects fail to link rather than copy
    # the previous (shorter) payload at runtime.
    edit(INPUT, 'struct VMULTITOUCH_DATA {', 'struct Ui23QueuedTouchData {')
    edit(INPUT, '    int32_t state[kMultiTouchSlots];\n};',
         '    int32_t state[kMultiTouchSlots];\n    Ui23InputStamp ui23Stamp;\n};\n'
         'typedef Ui23QueuedTouchData VMULTITOUCH_DATA;')
    # Only gate the new page. Preserve the original device, retry policy,
    # signal connection and dispatch to the host's other screens.
    edit(READER, 'void VMultiTouch::Init() {', '''void VMultiTouch::Init() {
    Ui23InputStatus(UI23_DEVICE, false);
    Ui23InputStatus(UI23_READER, false);''')
    edit(READER, '    if (ts_config(m_ts) != 0) {', '''    const bool configured = ts_config(m_ts) == 0;
    Ui23InputStatus(UI23_DEVICE, configured);
    if (!configured) {''')
    connect = '''connect(m_multitouch, SIGNAL(SigTouchEvent(VMULTITOUCH_DATA)), this, SLOT(OnTouchEvent(VMULTITOUCH_DATA)),
            Qt::QueuedConnection);'''
    edit(TASK, connect, 'const bool connected = ' + connect +
         '\n    Ui23InputStatus(UI23_ROUTE, connected && m_multitouch->IsOpen());')
    edit(READER, '    m_clock.start();', '''    m_clock.start();
    Ui23InputStatus(UI23_READER, true);''')
    edit(READER, '            if (!logged_error) {', '''            Ui23InputStatus(UI23_READER, false);
            if (!logged_error) {''')
    edit(READER, '        logged_error = false;', '''        if (logged_error && n > 0) {
            Ui23InputStatus(UI23_READER, true);
            logged_error = false;
        }''')
    edit(READER, '        m_tracker.now_ms = m_clock.elapsed();',
         '        const Ui23InputStamp stamp = Ui23StampInput();\n'
         '        m_tracker.now_ms = m_clock.elapsed();')
    edit(READER, '            emit SigTouchEvent(data);',
         '            data.ui23Stamp = stamp;\n            emit SigTouchEvent(data);')
    for raw in (3, 4, 5):
        edit(TASK, f'hmi_wrapper_igdt_touch_event(data.x[0], data.y[0], {raw});',
             f'Ui23DispatchTouch(data.x[0], data.y[0], {raw}, data.ui23Stamp);')
    wrapper = 'void hmi_wrapper_igdt_touch_event(int32_t x, int32_t y, int raw_type) {'
    edit(WRAPPER, wrapper, wrapper + '''
    Ui23DispatchTouch(x, y, raw_type, Ui23StampInput());
}
void Ui23DispatchTouch(int32_t x, int32_t y, int raw_type, const Ui23InputStamp& stamp) {''')
    if passive_ls:
        # Report actual calls separately from ELF dependencies. These
        # markers contain no touch coordinates or vehicle information.
        # OSAL may discard INFO from the passive guest. Emit each fixed
        # marker once on the bench console, outside OSAL's log filters.
        marker = '''#include <unistd.h>
template<unsigned N> static void Ui23BenchMark(const char (&message)[N]) {
    (void)::write(STDOUT_FILENO, message, N-1);
}
'''
        for unit in (MAIN, WRAPPER):
            files[unit] = marker + files[unit]
        attach = 'Ui23VmfListener::Attach(*VmfThread::Instance(), ui23Owner.milliseconds, ui23Owner.ctx);'
        edit(MAIN, attach, 'const bool listening = ' + attach + r'''
    if (listening) Ui23BenchMark("[UI23] VMF attached\n");
    else Ui23BenchMark("[UI23] VMF unavailable\n");''')
        draw = '            Ui23SceneFrame(g_touchState.captured != 0);'
        edit(WRAPPER, draw, draw + r'''
        static bool preparedLogged = false, visibleLogged = false, readerReady = false;
        const bool ready = Ui23InputReady();
        if (ready != readerReady) {
            if (ready) Ui23BenchMark("[UI23] input ready\n");
            else Ui23BenchMark("[UI23] input lost\n");
            readerReady = ready;
        }
        if (!preparedLogged && Ui23ScenePrepared()) {
            Ui23BenchMark("[UI23] page prepared\n");
            preparedLogged = true;
        }
        if (!visibleLogged && presented && ui23_native_target()) {
            Ui23BenchMark("[UI23] first presentation with input\n");
            visibleLogged = true;
        }''')
    # Keep all upstream sleep/diagnostic/permit checks. A captured gesture
    # must not also reach the independent VPageManager raw-event handler.
    enqueue = '        IgdtTouchEnqueue(g_touchState, ev);'
    edit(WRAPPER, enqueue, '''        if (Ui23DiscardQueuedInput(ev, stamp, g_touchState) ||
            Ui23SceneInput(ev, stamp.milliseconds)) return;
        // A saturated FIFO can lose the lift of an already captured press.
        // Cancel that contact before a new OPS or base-page tap can be
        // mistaken for its continuation. Preserve the normal raw dispatch.
        if (!IgdtTouchEnqueue(g_touchState, ev) && ev.type == IGDT_TOUCH_RELEASE)
            Ui23CancelOriginalLift(g_touchState);''')
    # A press captured by our page can end during an OEM touch suspension.
    # Record only the physical lift, with no coordinates or raw dispatch.
    # Otherwise the first new ParkPilot press belongs to the stale capture.
    edit(WRAPPER, '    if (!g_touchPermit) return;', '''    if (!g_touchPermit) {
        if (ev.type == IGDT_TOUCH_RELEASE) {
            IgdtLock lock;
            if (!g_touchPermit) {
                ev.x = ev.y = -1;
                ev.type |= IGDT_TOUCH_CANCEL_PAGE;
                if (!Ui23SceneInput(ev, stamp.milliseconds)) Ui23CancelOriginalLift(g_touchState);
            }
        }
        return;
    }''')
    edit(WRAPPER, '    g_touchPermit = on;', '''    IgdtLock lock;
    if (g_touchPermit != on) Ui23InputChanged();
    g_touchPermit = on;
    if (!on) Ui23SceneInvalidate();''')
    for action in ('Show', 'Hide'):
        change = '    IgdtLayer' + action + 'Screen(IgdtGetRuntime(), g_igdtTablesVw, screen_id);'
        show = 'true' if action == 'Show' else 'false'
        edit(WRAPPER, change, f'''    if (screen_id != IGDT_SCREEN_NONE &&
        (screen_id == UI23_OPS_SCREEN || Ui23LaunchBase(screen_id) || Ui23ProtectedIndex(screen_id) >= 0) &&
        g_pageShown[screen_id] != {show}) Ui23InputChanged();
    Ui23ParkTransition(g_touchState, IgdtGetRuntime(), screen_id, {show});
''' + change + '''
    if (screen_id == UI23_VEHICLE_SCREEN ||
        !ui23_igdt_uncovered(IgdtGetRuntime().layers, IGDT_LAYER_COUNT, UI23_VEHICLE_SCREEN))
        Ui23SceneInvalidate();''')
    insert = '    IgdtLock lock;\n    IgdtTouchInvalidateForScreen(g_touchState, screen_id);'
    edit(WRAPPER, insert, insert + '\n    if (screen_id == UI23_VEHICLE_SCREEN) Ui23SceneInvalidate();')
    if objects_only:
        # Split the public compile target from local resource generation.
        # This target has no link or packaging step and needs no firmware.
        start = files[CMAKE].index('# Tables generated from stock')
        stop = files[CMAKE].index('set(HMI_MOC_SOURCES)', start)
        files[CMAKE] = files[CMAKE][:start] + files[CMAKE][stop:]
        edit(CMAKE, 'add_executable(hmi\n', 'add_library(hmi OBJECT\n')
        edit(CMAKE, '    "${RCD330_GEN_DIR}/igdt_tables_vw.cpp"\n'
                    '    "${RCD330_GEN_DIR}/strings_vw.cpp")', ')')
        files[CMAKE] += '''
target_include_directories(hmi PRIVATE "${UI23_SOURCE_DIR}" "${UI23_SOURCE_DIR}/..")
target_sources(hmi PRIVATE "${UI23_SOURCE_DIR}/ui23_scene.cpp" "${UI23_SOURCE_DIR}/ui23_owner.cpp")
'''
    else:
        files[CMAKE] += '''
# UI23 is an in-process source extension. No external display launcher.
foreach(item UI23_LIB_DIR UI23_SOURCE_DIR)
    if(NOT IS_ABSOLUTE "${${item}}" OR NOT EXISTS "${${item}}")
        message(FATAL_ERROR "UI23 requires an explicit absolute path for ${item}")
    endif()
endforeach()
target_include_directories(hmi PRIVATE "${UI23_SOURCE_DIR}" "${UI23_SOURCE_DIR}/..")
target_sources(hmi PRIVATE "${UI23_SOURCE_DIR}/ui23_scene.cpp" "${UI23_SOURCE_DIR}/ui23_owner.cpp")
target_link_libraries(hmi PRIVATE "${UI23_LIB_DIR}/libui23page.so" "${UI23_LIB_DIR}/libui23.so" rt)
'''
    copytree(src, dst)
    license_file = src.parent.parent / "LICENSE"
    if license_file.is_file() and not (dst / "LICENSE").exists():
        copyfile(license_file, dst / "LICENSE")
    for name, content in files.items():
        (dst / name).write_text(content, encoding='utf8')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("src", type=Path)
    p.add_argument("dst", type=Path)
    p.add_argument("--objects-only", action="store_true",
                   help="compile source units without device data, linking or packaging")
    p.add_argument("--passive-ls", action="store_true",
                   help="QEMU visual regression only, read-only LS layers without PIN handling")
    args = p.parse_args()
    prepare(args.src, args.dst, args.objects_only, args.passive_ls)
