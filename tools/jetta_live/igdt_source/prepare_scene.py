"""Integrate with a pinned source copy of rcd330-fw. No binary edits."""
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
PAGES_H = 'display/page/base/pagemanager.h'
PROXY = 'control_logic/subsystem/display/vdisplayproxy.cpp'
PROXY_H = 'control_logic/subsystem/display/vdisplayproxy.h'
POWER = 'control_logic/subsystem/power/vpowerproxy.cpp'
CAR = 'display/page/car/vcar_entry_main.cpp'
OPS = 'display/page/car/vcar_ops.cpp'
TASK = 'display/vdisplaytask.cpp'
MAIN = 'main.cpp'
AMFM = 'control_logic/subsystem/amfm/vamfmproxy.cpp'
AMFM_CMD = 'control_logic/subsystem/amfm/amfm_cmd.cpp'
BT = 'control_logic/subsystem/bt/vbtproxy.cpp'
APPCONNECT = 'control_logic/subsystem/appconnect/vappconnectproxy.cpp'
STUBS = 'control_logic/subsystem/phase3_stubs.cpp'
STUBS_H = 'control_logic/subsystem/phase3_stubs.h'
AUDIO = 'control_logic/subsystem/audio/vaudioproxy.cpp'
VMF = 'service/vmf/VmfThread.cpp'
CMAKE = 'CMakeLists.txt'
DIGESTS = {
    OPS: '1526dd5c382eaf282f2cceaaa992f74ed1594bbcc7dc55cb4a82c9d278d31457',
    POWER: '690af4555e5fb98f0827c9d3cc61f7042a62edecdaf52656e9e62c29367d393b',
    INPUT: '3d02132628c9868a197313e77233f645b4858bcbef088cb86462552b684fa26c',
    READER: '6d3068eb5f0e7e92d5bbdeb4de640b01e2ceede363f5596207baf0d1c65afde6',
    VMF: '881309e5474be09313eaa4d4a34756ee3f126ca9dbc6f256a21b5e73a5dfa054',
    MAIN: 'b6fd161983206c32e49762d4b0324c4f962f5ae25f8ab3bd1becd98740d56dd0',
    TOUCH: 'e51db704b7bdc321b6d237ddf2d31d4807bae84b97e380dcff092348be364ee4',
    PAGES: 'c2cafdb9a68b0bc8c1ea9da383e821c933187bab582f856566552d901a95c73d',
    PAGES_H: '26d3f2ab357aee4d6801d696063297dfdcceaf24ba34dc39af8958fc555e8586',
    CAR: 'e5af52a3228d6df8277c952fa22211b8ef4065be577c1fdb1658909ce6c5e7d2',
    TASK: '4823b25c4fa4e6025096ef70ad2bfff80c887fd704702e8646121ada9d6cc340',
    GL: '76de37bf0b167b99c7f7e7e273f10296f783d160f512e08a93f743c011d89949',
    SCENE: '9eaf849183d5f85bde25d0304a9371dc8247130bfbdc8aa15d8f264b87f65948',
    WRAPPER: '0462abb8290593c585c13c503896a7119775f573e67b1fe3cb0d6d339ef252ae',
    CMAKE: 'b84d0c25b338f43c88449ed81625cb34d70ba24c09fa5109507c27b69cdd2be0',
}


# Phase 3g supplies its own protected pages and popup arbitration. Keep its
# factory, input handling and removal paths. Never mix files across revisions.
POPUPS = {
    **DIGESTS,
    POWER: 'd9d24c8a08de7da9f5108a31e3a11f261d2c490a3763ffac9bcd536f8b4a7f5f',
    PROXY: 'c8be1e9c9189b9170d28c7f61d07a76795d55c6f898e06dc2a7bc4c22461c585',
    PROXY_H: '9cc40e8b9e2500460640cb3577cdcdd45aaddc6ba56b57bc465461fa4dbf51ed',
    PAGES: '1f3dd1c5be4d0b9d356ba0d3bcb4c515c2b69ce31adbb00e0626a7858345a298',
    PAGES_H: '67228a8ff3e26415ffcacd73f0f8ef0d5cf3e0fc92075777abe06998328ba823',
    TASK: '383ca2c9207e75b5b367ee3f79d535b3823047395b6bf2ea2254932b64c0db35',
    AMFM: '5783465d832ba9f0eb26194d844c45b8c2146f766c00bc25acff525c05df6b43',
    AMFM_CMD: 'f28f2650ae01fbadcefb3edbfb644b6d619ba4095bfefe9152535f50dab1e831',
    BT: 'efb620751e21f566bd2073fd90901e644280bd8cf32648fefb59fda9c11b24f1',
    APPCONNECT: 'd434f84737ec3625b05b00e622289d3d8c9e1a5206e41efcd1daea365c9cf256',
    STUBS: 'b19e0dbe7b75cfa7cbc3c1e9b1bac5dccefe90d8f220b766026bf517cf935ff2',
    STUBS_H: '5c057016058dc7162a3a4fad0859434f2b6223f8b5d557af61d192e217ba2f5d',
    AUDIO: '553364786c573572007572d2689a1b39d73edaa0c436da5a9aae9b3adfb39a2c',
    CMAKE: '10f2bdc3624a0901c48f901ec3dab646d4a3e895354f0050afe44a65d5884985',
}

# Pin the public 3g reconstruction's protected pages and persistence paths
# independently of the display integration. No PIN or unit files are read.
PROTECTED_SOURCES = {
    'control_logic/subsystem/pss/vpssproxy.cpp': '7286ea929d1871411486e601e7586e92581a803ff43f07b69e028e0ba44fe1fb',
    'control_logic/subsystem/bap/vbapproxy.cpp': '6a9effa6fa7e0064633ee263824d2ebabcd24453b3a1f84d68e8471fecf1247a',
    'control_logic/subsystem/proxy_decoders.cpp': '4af4231b6e0d8fa4d7ebd61588562e15b67c94e090918d18031ec5aa961aa693',
    'control_logic/vcontroltask.cpp': 'a5c1c70f8adb08ee0c2e4b474413c221cb19f1a3cd3ae2bf46489e94115221b5',
    'display/page/system_setup/vsystemsafecodeinputpage.cpp': 'c7f6d21b1835254db90497e85d909b701092e31dae1bed184ed4cae4b79f7744',
    'display/page/popup/vsafecodelockedpopuppage.cpp': '0e2837f117f48054ba948f24561931de92027d13aa925b8bfdfc6740a12df055',
    'display/page/popup/vsafecodeincorrectpopuppage.cpp': '1ab48d05cabdcf3e910244cfd646ff3945b461b6c3005eec3cfae7f1e44a994d',
    'display/page/popup/vsafecodeunlockassemblylinepopuppage.cpp': 'eb7f3303745d71f9a49e7fdb6df74231c5a85963552072aee624985e9fe571ce',
}


def check_protected_sources(root):
    for name, expected in PROTECTED_SOURCES.items():
        path = root / name
        if path.is_symlink() or sha256(path.read_bytes()).hexdigest() != expected:
            raise ValueError('Protected source changed: ' + name)
    # Navigation and OPS share this unit with the authorization controller.
    # Compare the complete group of security methods after code generation.
    proxy = (root / PROXY).read_bytes()
    start = proxy.index(b'QString VDisplayProxy::GetSystemSafecode()')
    end = proxy.index(b'void VDisplayProxy::SetMainPageValue(', start)
    if sha256(proxy[start:end]).hexdigest() != '785aa22c9caa4de28484c7b890ff77e5f8b1b45bac800c3dae2ced2ca892b477':
        raise ValueError('Protected display controller changed')


def prepare(src, dst, objects_only=False, passive_ls=False):
    src, dst = src.resolve(), dst.resolve()
    if src in dst.parents or dst.exists() or any(p.is_symlink() for p in src.rglob('*')):
        raise SystemExit("Use a clean source tree and a fresh output path outside it")
    files = {}
    with_popups = sha256((src / CMAKE).read_bytes()).hexdigest() == POPUPS[CMAKE]
    if with_popups and passive_ls:
        raise SystemExit('3b3e3d43 uses its own protected windows. Omit --passive-ls.')
    hashes = POPUPS if with_popups else DIGESTS
    for name, expected in hashes.items():
        raw = (src / name).read_bytes()
        if sha256(raw).hexdigest() != expected:
            raise SystemExit('Expected a consistent upstream b9f86a66 or 3b3e3d43 for ' + name)
        files[name] = raw.decode('utf8')

    def edit(name, old, new, count=1):
        if files[name].count(old) != count:
            raise SystemExit('Unexpected layout in ' + name + ' at ' + old)
        files[name] = files[name].replace(old, new)

    # The existing control proxies register first. Select this transport
    # before the IGDT renderer or the VMF reader can start.
    edit(MAIN, '#include "service/vmf/VmfThread.h"',
         '#include "service/vmf/VmfThread.h"\n#include "ui23_scene.h"\n#include "ui23_vmf_listener.h"')
    edit(MAIN, '    control->Init();\n    control->Run();', '''    Ui23SelectPrimary();
    control->Init();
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
    # UI23 draws only the sound and close buttons. A touch on the places of
    # the other two must not switch the camera or the manoeuvre braking.
    for button in ('OniRvcBtnButton', 'OnBrakeButton'):
        start = 'void VCarOpsPage::' + button + '() {'
        edit(OPS, start, start + '\n    if (Ui23DrawsParking()) return;')
    for name in (CAR, TASK, WRAPPER, PAGES, POWER, OPS):
        files[name] = '#include "ui23_display.h"\n' + files[name]
    # Observe the existing proxy after it has dropped its run flag. No
    # power request, synthetic input, page change or unlock occurs here.
    wake = '            m_hmi_run = flags.hmi_run;'
    edit(POWER, wake, wake + '\n            Ui23LauncherWake(data[0], was_running);')
    for name in (TOUCH, WRAPPER, PAGES):
        files[name] = '#include "ui23_park_touch.h"\n' + files[name]
    # A page can be replaced by the display thread between FindPage and
    # IsUpdating. Read the flag while the page is still pinned, and drop
    # the page mutex before the renderer takes the IGDT lock.
    lookup = '    VBasePage* FindPage(uint8_t scr_id) const;'
    edit(PAGES_H, lookup, lookup + '\n    bool Ui23TunerUpdating() const;')
    find_page = 'VBasePage* VPageManager::FindPage(uint8_t scr_id) const {'
    edit(PAGES, find_page, '''bool VPageManager::Ui23TunerUpdating() const {
    QMutexLocker lock(&m_mutex);
    const int i = FindEntry(0xf9);
    VTunerMainPage* tuner = i < 0 ? 0 : dynamic_cast<VTunerMainPage*>(m_layers[i].page);
    return tuner && tuner->IsUpdating();
}

''' + find_page)
    edit(WRAPPER, '''    // Render thread: only FindPage takes the page mutex (released before the
    // show takes the IGDT mutex).
    VTunerMainPage* tuner = dynamic_cast<VTunerMainPage*>(VPageManager::Instance()->FindPage(0xf9));
    if (!tuner || !tuner->IsUpdating()) hmi_wrapper_igdt_show();''',
         '    if (!VPageManager::Instance()->Ui23TunerUpdating()) hmi_wrapper_igdt_show();')
    # UI23 moves with the finger. Same thread and timer, a shorter interval
    # only while its frame is on screen.
    edit(WRAPPER, '    if (m_timer && !m_timer->isActive()) m_timer->start();',
         '''    const int interval = Ui23FrameInterval(kReflashMs);
    if (m_timer && m_timer->interval() != interval) m_timer->setInterval(interval);
    if (m_timer && !m_timer->isActive()) m_timer->start();''')
    if with_popups:
        # Keep the logical main page in sync with the visible IGDT screen.
        # Reusing InsertPage here would queue ForceShow a second time and
        # can remove a popup. Never force a page or change the audio source.
        getter = '    int GetCurDisplayPage() const;'
        edit(PROXY_H, getter, getter + '\n    void Ui23ConfirmNavigation(uint8_t from, uint8_t to);\n    void Ui23KeepVehicle();')
        files[PROXY] += '''
// InsertPage records its page after it queues the request, on another
// thread. A late record would make the next press of the same key a no-op.
void VDisplayProxy::Ui23KeepVehicle() {
    QMutexLocker lock(&m_lock);
    if (m_safecode_lock_state != 0 || m_screen_off || PopStackTop(m_pop_stack) != kPopPageCount) return;
    if (m_cur_display_page < 1 || m_cur_display_page > 11 || m_cur_display_page == 3 ||
        Ui23LocalDestination(ScreenForPage(m_cur_display_page)) == UI23_RETURN) return;
    m_cur_display_page = 3;
    if (m_main_page != 3) {
        m_prev_main_page = m_main_page;
        m_main_page = g_lastMainPage = 3;
    }
}

void VDisplayProxy::Ui23ConfirmNavigation(uint8_t from, uint8_t to) {
    QMutexLocker lock(&m_lock);
    // InsertPage(11) records System Settings without replacing the base.
    const bool localSetup = from == 0xee && to == 0x0a &&
                            m_main_page == 3 && m_cur_display_page == 11;
    if (m_safecode_lock_state != 0 || m_screen_off || PopStackTop(m_pop_stack) != kPopPageCount ||
        (!localSetup && m_main_page != m_cur_display_page) ||
        ScreenForPage(m_cur_display_page) != from) return;
    // Only the four main screens reached by UI23 plus System Settings.
    // Sound and popups have no independent main-page mapping here.
    const int logical[] = {1, 2, 3, 4, 11};
    for (unsigned i=0; i<sizeof(logical)/sizeof(logical[0]); ++i) {
        const int page = logical[i];
        if (ScreenForPage(page) != to) continue;
        m_cur_display_page = page;
        if (page <= 4 && page != m_main_page) {
            m_prev_main_page = m_main_page;
            m_main_page = g_lastMainPage = page;
        }
        return;
    }
}
'''
        # 3g saves a popup received before the first main page but doesn't
        # consume it. Let the proxy itself recheck the active request on
        # its own thread. Never take another proxy's lock under m_lock.
        files[PROXY] = '#include "ui23_pending_ops.h"\n#include "power23.h"\n#include "ui23_display.h"\n' + files[PROXY]
        # A later startup notice may overwrite the normal pending slot.
        # Keep only the OPS intent separately, protected by the same lock.
        singleton = 'VDisplayProxy* g_displayProxy = 0;'
        edit(PROXY, singleton, singleton + '\nUi23PendingOps g_ui23Ops;')
        reset = '        m_pending_popup = kPopPageCount;'
        edit(PROXY, reset, reset + '\n        g_ui23Ops.clear(Ui23OpsSlot);')
        cancel = '        g_ui23Ops.clear(pop_id);'
        helper = '    void ClosePopSlot(uint8_t pop_id);'
        edit(PROXY_H, helper, helper + '\n    void Ui23ShowPopup(uint8_t pop_id, unsigned replay);')
        show = 'void VDisplayProxy::ShowPopPage(uint8_t pop_id) {'
        edit(PROXY, show, show + '''
    Ui23ShowPopup(pop_id, 0);
}

void VDisplayProxy::Ui23ShowPopup(uint8_t pop_id, unsigned replay) {
    // A factory layer would cover UI23 and freeze its page. While UI23 is on
    // screen it shows the volume itself, in the color of the theme.
    if (pop_id == UI23_VOLUME_POPUP && Ui23TakesVolume()) return;
    if (pop_id == UI23_SEATS_POPUP && Ui23TakesSeats()) return;''')
        startup = '''        if (m_main_page == 0) {
            m_pending_popup = pop_id;
            return;
        }'''
        check = '''        if (replay && !g_ui23Ops.eligible(replay,
                m_sink && m_main_page != 0 && !m_screen_off, m_safecode_lock_state,
                PopStackTop(m_pop_stack) == kPopPageCount && m_pop_state[Ui23OpsSlot] != kPopShown)) return;'''
        edit(PROXY, startup, check + '''
        if (m_main_page == 0) {
            g_ui23Ops.defer(pop_id, m_pending_popup);
            return;
        }''')
        # CheckPopupToShow releases the mutex. A close, a competing popup
        # or a new request during its checks invalidates this replay.
        insert = '        const PopArbitrateResult arb = PopStackArbitrateShow(&m_pop_stack, pop_id);'
        edit(PROXY, insert, check + '\n' + insert)
        accepted = '        m_pop_state[pop_id] = kPopShown;'
        edit(PROXY, accepted, accepted + '\n        if (m_sink) g_ui23Ops.clear(pop_id);')
        for method in ('ClosePage', 'ClosePopImmediate'):
            begin = ('void VDisplayProxy::' + method + '(uint8_t pop_id) {\n'
                     '    {\n        QMutexLocker lock(&m_lock);')
            edit(PROXY, begin, begin + '\n' + cancel)
        timer = 'void VDisplayProxy::PopupTimeOutTick() {'
        edit(PROXY, timer, timer + '''
    unsigned pendingOps = 0;
    {
        QMutexLocker lock(&m_lock);
        if (m_main_page != 0) pendingOps = g_ui23Ops.ticket();
    }
    if (pendingOps) {
        VPowerProxy* power = VPowerProxy::Instance();
        const bool running = power->GetStartupState() == 2 && power->GetHmiRunFlag() &&
                             running_mode(power->GetPowerState());
        const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
        bool replay = false;
        {
            QMutexLocker lock(&m_lock);
            replay = g_ui23Ops.active(pendingOps, car.opsPopupActive, car.opsPopupMode);
        }
        if (running && replay) Ui23ShowPopup(Ui23OpsSlot, pendingOps);
    }''')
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
        if with_popups:
            # Keep the existing top page's raw handler and widget callback.
            # An event that closes a protected dialog must not also reach
            # the newly uncovered page in this same dispatch.
            gate = ('    const int protectedTop = Ui23ProtectedIndex(m_layers[m_top].scr_id) >= 0'
                    ' ? m_top : 0;\n' + gate.replace(loop, loop.replace('i >= 0', 'i >= protectedTop')))
        edit(PAGES, original, original.replace(loop, gate))
    commands = ' "${UI23_SOURCE_DIR}/ui23_commands.cpp"' if with_popups else ''
    if with_popups:
        # Orders from the UI23 pages use the proxies of this revision only.
        files[TASK] = '#include "ui23_commands.h"\n' + files[TASK]
        files[AMFM] = '#include "ui23_commands.h"\n' + files[AMFM]
        listed = '        // 0x40: DecodeAmfmMsg trimmed the FM list\'s PS fields.\n'
        edit(AMFM, listed, listed + '        if (item == kItemStationList) Ui23StationList(out, out_len);\n')
        # The lists of the phone. The original leaves them to its browse page.
        files[BT] = '#include "ui23_commands.h"\n' + files[BT]
        applied = '        if (!m_state.Apply(grp, sub, data, len) && !IsBrowseNotification(grp, sub) &&\n'
        edit(BT, applied, '        if (grp == 0x1f || grp == 0x20) Ui23BtBrowse(grp, sub, data, len);\n' + applied)
        # connect_mgr reports the phone on the USB port. The original asks
        # for its name with the same four bytes (0x00347af0).
        files[APPCONNECT] = '#include "ui23_commands.h"\n' + files[APPCONNECT]
        unhandled = '    if (!m_logged_phase3) {\n'
        edit(APPCONNECT, unhandled, '''    if (Ui23PhoneLink(grp, sub, data, len)) {
        const uint8_t name[4] = {0x82, 0x02, 0, 0};
        SendVmfMsg(name, sizeof(name));
    }
''' + unhandled)
        # The CarPlay session that the reconstruction left as a stub. Every
        # packet leaves through this proxy, as in the original.
        files[STUBS_H] = files[STUBS_H].replace(
            '#include "service/utility/vbaseproxy.h"\n',
            '#include "service/utility/vbaseproxy.h"\n#include "ui23_carplay.h"\n', 1)
        edit(STUBS_H, '    VCarPlayProxy() : m_version(), m_logged(false) {}\n', '''    VCarPlayProxy() : m_version(), m_logged(false), m_ui23(Ui23Send, this) {}
    static bool Ui23Send(void* self, const uint8_t* packet, unsigned size) {
        return static_cast<VCarPlayProxy*>(self)->SendVmfMsg(packet, size);
    }
    Ui23CarPlay m_ui23;
public:
    Ui23CarPlay& Ui23Session() { return m_ui23; }
private:
''')
        receive = 'void VCarPlayProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {\n'
        edit(STUBS, receive, receive + '    if (grp == 0xc3) m_ui23.Receive(sub, data, len);\n')
        edit(AUDIO, '    case 12: ch = 0x0e; break;', '    case 12: ch = VCarPlayProxy::Instance()->Ui23Session().Output(); break;')
        # hmi 0x0005f978: per-pixel alpha of fb0, or the plane below never shows.
        edit(MAIN, '    logo_black_avoid_handle();\n', '''    logo_black_avoid_handle();
    const int ui23Plane = open("/dev/fb0", O_RDWR, 0);
    if (ui23Plane >= 0) {
        uint32_t alpha[4] = {1, 1, 0, 0};             // enable, alpha_in_pixel
        ioctl(ui23Plane, 0xc0104626u, alpha);         // MXCFB_SET_LOC_ALPHA
        close(ui23Plane);
    }
''')
        # The matrix has three banks of five. The reconstruction refused
        # every index after 5, where the original sends index + 1.
        edit(AMFM_CMD, 'return index >= 0 && index <= 5;', 'return index >= 0 && index < 15;')
    files[TASK] = ('#include "control_logic/subsystem/bap/vbapproxy.h"\n'
                   '#include "display/page/base/basepage.h"\n' + files[TASK])
    timer = 'void VDisplayTask::OnDisplayTimeOut() {'
    confirm = ', &VDisplayProxy::Ui23ConfirmNavigation' if with_popups else ''
    if with_popups:
        show_page = 'void VDisplayTask::OnShowPage(unsigned char scr_id) {'
        edit(TASK, show_page, show_page + '''
    if (Ui23LocalDestination(scr_id) != UI23_RETURN &&
        Ui23Route(VPageManager::Instance(), VDisplayProxy::Instance(),
                        VPowerProxy::Instance(), VBAPProxy::Instance(), scr_id,
                        &VDisplayProxy::Ui23ConfirmNavigation)) return;''')
        # Every hardware key goes through InsertPage and this second slot.
        force_page = 'void VDisplayTask::OnForceShowPage(unsigned char scr_id) {'
        edit(TASK, force_page, force_page + '''
    if (Ui23LocalDestination(scr_id) != UI23_RETURN &&
        Ui23Route(VPageManager::Instance(), VDisplayProxy::Instance(),
                        VPowerProxy::Instance(), VBAPProxy::Instance(), scr_id,
                        &VDisplayProxy::Ui23ConfirmNavigation, true)) return;''')
    edit(TASK, timer, timer + '''
    Ui23DisplayTick(VPageManager::Instance(), VDisplayProxy::Instance(),
                    VPowerProxy::Instance(), VBAPProxy::Instance()''' + confirm + ');' +
         ('''
    if (Ui23PrimaryDestination(VPageManager::Instance()->GetBaseScreen()))
        VDisplayProxy::Instance()->Ui23KeepVehicle();
    Ui23CommandTick();''' if with_popups else ''))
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
    for event, callback in (('Pause', 'Ui23VehiclePause(this)'),
                            ('Stop', 'Ui23VehiclePage(this, false)')):
        method = 'void VCarEntryMain::' + event + '() {'
        edit(CAR, method, method + '\n    ' + callback + ';')
    for event in ('Start', 'Resume'):
        start = files[CAR].index('void VCarEntryMain::' + event + '() {')
        end = files[CAR].index('\n}', start)
        original = files[CAR][start:end]
        edit(CAR, original, original + f'\n    Ui23Vehicle{event}(this, IsActive());')
    files[WRAPPER] = '''#include <string.h>
#ifndef HMI_HOST_TEST
#include "control_logic/subsystem/bap/vbapproxy.h"
#endif
''' + files[WRAPPER]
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
// The readings come from the proxies the factory page uses itself, with the
// same rules for its sound button (VCarOpsPage).
static bool Ui23ReadParking(ui23_parking& p) {
#ifdef HMI_HOST_TEST
    return Ui23TestParking(p);
#else
    VBAPProxy* bap = VBAPProxy::Instance();
    const CarStatus st = bap->GetCarStatus();
    // Side sensors do not exist in this car. If the car ever reports them,
    // the factory picture shows them.
    if (bap->GetOpsSensorLayout() > 1) return false;
    memcpy(p.dist, st.opsDist, sizeof p.dist);
    memcpy(p.stat, st.opsStat, sizeof p.stat);
    p.trailer = st.opsTrailer;
    p.muted = st.opsMute;
    p.mute = st.fsg[0x22].status == 2 ? UI23_PARK_ON : st.fsg[0x22].status == 1 ? UI23_PARK_OFF : UI23_PARK_HIDDEN;
    return true;
#endif
}
bool Ui23ReadOverlay(void*, ui23_parking* p) {
    const VDisplayProxy* display = VDisplayProxy::Instance();
    if (!g_igdtGlReady || display->GetSafeCodeLockState() != 0 || display->ScreenOffEnabled() ||
        VDiagProxy::Instance()->GetDiagMode() || VDiagProxy::Instance()->GetEolTouchBlock()) return false;
    return !p || Ui23ReadParking(*p);
}
bool Ui23SingleLayer(uint8_t id) {
    return ui23_igdt_uncovered(IgdtGetRuntime().layers, IGDT_LAYER_COUNT, id) != 0;
}
bool Ui23InputIdle() {
    // Hold the initial navigation until the previous page has processed
    // its release. Never copy touch coordinates from that page.
    return g_hardkeyPermit && !g_touchState.captured && !g_touchState.count && Ui23WidgetsIdle();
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
    if ((screen.id == UI23_OPS_SCREEN || screen.id == UI23_VOLUME_SCREEN) &&
        Ui23DrawOverlay(screen.id)) return;
''' + walk)
    edit(WRAPPER, '        if (g_igdtGlReady && IgdtConsumeDirty(rt)) {',
         '''        const Ui23Owner& owner = Ui23OriginalOwner();
        if (owner.hostLocked && VDisplayProxy::Instance()->GetSafeCodeLockState() == 1)
            owner.hostLocked();
        const bool bound = g_igdtGlReady && Ui23SceneOpen(owner, g_igdtTablesVw, rt);
        const bool presented = bound &&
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
    edit(TASK, connect, 'const bool connected = ' + connect)
    widget = '''connect(this, SIGNAL(SigIgdtTouchEvent(uint, GFX_MGR02_TOUCH_QDATA)), this,
            SLOT(OnIgdtTouchEvent(uint, GFX_MGR02_TOUCH_QDATA)));'''
    edit(TASK, widget, 'const bool widgetsConnected = ' + widget +
         '\n    Ui23InputStatus(UI23_ROUTE, connected && widgetsConnected && m_multitouch->IsOpen());')
    send = '    emit task->SigIgdtTouchEvent(tag, data);'
    edit(TASK, send, '    Ui23WidgetQueued();\n' + send)
    receive = 'void VDisplayTask::OnIgdtTouchEvent(uint tag, GFX_MGR02_TOUCH_QDATA data) {'
    edit(TASK, receive, receive + '\n    Ui23WidgetDelivery pending;')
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
    if passive_ls or (objects_only and with_popups):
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
        files[WRAPPER] = '''#include "ui23_presence.h"
#ifndef HMI_HOST_TEST
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#endif
''' + files[WRAPPER]
        files[MAIN] = '#define UI23_BENCH_PRESENCE\n#include "ui23_presence.h"\n' + files[MAIN]
        edit(MAIN, '    Ui23SelectPrimary();', r'''    Ui23SelectPrimary();
    Ui23BenchMark("[UI23] primary menu selected\n");''')
        # A slow first decode can expire the initial VMF batch. Request
        # fresh status once, outside the IGDT mutex, after a real swap.
        # No replay, power-state substitution, input or page request.
        after = '    // TODO(phase3): when DAT_00973ea4 is set: 0x00320d48, 0x0032177c and the'
        edit(WRAPPER, after, r'''#ifndef HMI_HOST_TEST
    static bool refreshed = false;
    if (!refreshed && IgdtFirstFrameSwapped() && Ui23ScenePrepared()) {
        const unsigned gaps = ui23_vehicle_gaps();
        if (!(gaps & (UI23_NO_CLOCK | UI23_SUSPENDED | UI23_STANDBY))) {
            refreshed = true;
            const unsigned services = ui23_service_mask();
            if (gaps & UI23_NO_POWER) VPowerProxy::Instance()->GetPwrCurStateToPowerAgent();
            if ((services & 15) != 15) VAudioProxy::Instance()->OnGetAllAudioSetting();
            if (!(services & (1u << 7))) VAMFMProxy::Instance()->OnGetCurrentInfoOpera();
            if (!(services & (1u << 8))) VMediaProxy::Instance()->OnGetMsg(0);
            if (gaps & (UI23_NO_FRONT | UI23_NO_REAR)) VBAPProxy::Instance()->RequestSensorInfo();
            Ui23BenchMark("[UI23] status refresh after first swap\n");
        }
    }
#endif
''' + after)
        attach = 'Ui23VmfListener::Attach(*VmfThread::Instance(), ui23Owner.milliseconds, ui23Owner.ctx);'
        edit(MAIN, attach, 'const bool listening = ' + attach + r'''
    if (listening) Ui23BenchMark("[UI23] VMF attached\n");
    else Ui23BenchMark("[UI23] VMF unavailable\n");''')
        draw = '            Ui23SceneFrame(g_touchState.captured != 0);'
        edit(WRAPPER, draw, draw + r'''
        static bool preparedLogged = false, readerReady = false, probeLogged = false, boundLogged = false;
        static bool frameLogged = false, targetLogged = false, combinedLogged = false;
        const bool routed = Ui23RoutedTarget() != 0;
        if (Ui23ScenePrepared()) Ui23ObserveServices();
        if (!probeLogged) {
            Ui23BenchMark("[UI23] display and touch probes active\n");
            probeLogged = true;
        }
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
        if (!boundLogged && bound) {
            Ui23BenchMark("[UI23] page bound\n");
            boundLogged = true;
        }
        if (!frameLogged && presented) {
            Ui23BenchMark("[UI23] first frame presented\n");
            frameLogged = true;
        }
        if (!targetLogged && routed) {
            Ui23BenchMark("[UI23] first touch target routed\n");
            targetLogged = true;
        }
        if (!combinedLogged && presented && routed) {
            Ui23BenchMark("[UI23] first presentation with input\n");
            combinedLogged = true;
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
target_sources(hmi PRIVATE "${UI23_SOURCE_DIR}/ui23_scene.cpp" "${UI23_SOURCE_DIR}/ui23_owner.cpp"''' + commands + ''')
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
if(EXISTS "${UI23_LIB_DIR}/libui23host.a")
    target_link_libraries(hmi PRIVATE "${UI23_LIB_DIR}/libui23host.a")
else()
    target_sources(hmi PRIVATE "${UI23_SOURCE_DIR}/ui23_scene.cpp" "${UI23_SOURCE_DIR}/ui23_owner.cpp"''' + commands + ''')
endif()
target_link_libraries(hmi PRIVATE "${UI23_LIB_DIR}/libui23page.so" "${UI23_LIB_DIR}/libui23.so" rt)
'''
    copytree(src, dst)
    license_file = src.parent.parent / "LICENSE"
    if license_file.is_file() and not (dst / "LICENSE").exists():
        copyfile(license_file, dst / "LICENSE")
    for name, content in files.items():
        (dst / name).write_text(content, encoding='utf8')
    if with_popups:
        check_protected_sources(dst)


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
