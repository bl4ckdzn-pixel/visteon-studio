"""Private dual-QEMU functional tests. No CAN device, user media or external network."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import sys
import tempfile
import time
import zlib
import tarfile

from prepare23 import (BACKUP, CLIENT, COMPACT, FONT, GUEST23, LS_SHA, UI23_SHA,
                       digest, read, validate, validate_listener)

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT / 'emulator/rcd330-fw/tools'))
from hmi_qemu import Rcd330Qemu

SERVICES = 'hmi vmf jetta23-vmf pwr_agent audio_proc camera media vgw exlap connect_mgr carplayd iap2d'.split()
CMD = 'LD_LIBRARY_PATH=/opt/lib:/usr/lib /opt/vstudio/jetta23-vmf '
def status(q):
    rc, data = q.exec_guest('cat /tmp/jetta-panel/status',timeout=10)
    if rc or '{' not in data:
        raise RuntimeError("Status unavailable: "+data[:90])
    return json.loads(data[data.index('{'):data.rindex('}')+1])

def run(q,d,report):
    def log(tag, item):
        if tag in report:
            index=2
            while f'{tag}_{index}' in report:index+=1
            tag=f'{tag}_{index}'
        report[tag] = item
        (d/'summary.json').write_text(json.dumps(report,indent=2,ensure_ascii=False))
        print(tag, str(item)[:180],flush=True)
    def observe(tag, expect, wait=6):
        deadline=time.monotonic()+wait
        while True:
            s=status(q)
            ok=all(k in s and s[k]==v for k,v in expect.items())
            if ok or time.monotonic()>=deadline: break
            time.sleep(.25)
        log(tag,dict(matched=ok,requested=expect,observed=s))
        return s
    def processes(tag):
        rc,res=q.exec_guest('for p in '+' '.join(SERVICES)+'; do pidof $p >/dev/null && echo $p; done')
        log(tag,[name for name in SERVICES if name in res.split()])
    def vip(*commands):
        for cmd in commands:
            response=q.vip(cmd)
            if not response.startswith('OK'):raise RuntimeError('Rejected by virtual VIP: '+cmd+' '+response[:100])
    def page(name):
        rc,_=q.exec_guest(CMD+'page '+name)
        if rc:raise RuntimeError(name)
        observe('page_'+name,{'page':name})
    def tap(x,y,name):
        rc,_=q.exec_guest(CMD+f'tap {x} {y}')
        if rc:raise RuntimeError(name)
        observe('tap_'+name,{'page':name})
    def frame(name):
        rc,v=q.exec_guest(CMD+'capture',timeout=48)
        if rc or 'J22_RGB_START' not in v or 'J22_RGB_END' not in v:
            raise RuntimeError('Missing auxiliary picture')
        rgb=zlib.decompress(bytes.fromhex(v.split('J22_RGB_START')[1].split('J22_RGB_END')[0]))
        if len(rgb)!=1152000 or len(set(rgb))<10:raise RuntimeError('Invalid panel surface')
        (d/(name+'.ppm')).write_bytes(b'P6\n800 480\n255\n'+rgb)
        log('frame_'+name,hashlib.sha256(rgb).hexdigest())
    def check_display(tag):
        path=d/'oem.ppm'
        q.screendump(str(path))
        raw=path.read_bytes()
        log(tag,raw.startswith(b'P6\n800 480\n255\n') and len(raw)==1152015 and max(raw[15:])>32)
    try:
        q.wait_serial(r"HMI main start",150)
        try:
            q.wait_serial(r"gl_fb_shim: eglSwapBuffers #1",25)
        except AssertionError as error:
            # Keep the independent service checks even on a video timeout.
            # A black OEM frame is still a bench failure at either checkpoint.
            if "not seen on serial" not in str(error):raise
            log('boot','OEM frame marker timed out')
        else:
            log('boot','OEM first frame')
        time.sleep(1)
        observe('initial',dict(connected=1,ignition=1,accessory=1,power=3,volumeRaw=10,mute=0))
        page('audio')
        frame('audio')
        processes('services_before')
        check_display('oem_before')
        vip('TIME 2026 12 15 13 40 00')
        observe('vip_clock',dict(seconds=49200))
        before_wheel=status(q)['wheelEvents']
        vip('SWC VOL+')
        time.sleep(.18)
        log('wheel_probe',status(q)['wheel'])
        vip('ENC VOL 2')
        time.sleep(.5)
        audio=status(q)
        log('audio_probe',audio)
        log('wheel_received',audio['wheelEvents']>before_wheel)
        page('sport')
        vip('SPEED 52','RPM 2370','TEMP 28','BATT 129')
        observe('vip_motion',dict(kmh100=5200,rpm4=9480,temp10=280,volts100=1290,exRpm4=9480,exTempRaw=156),10)
        frame('sport')
        page('home')
        frame('home')
        tap(670,390,'audio')
        page('menu')
        for args in ('tap 130 110','tap 800 300','tap 0 -1','tap 310x 300','page invalid'):
            rc,_=q.exec_guest(CMD+args)
            if rc!=2:raise RuntimeError('Invalid private target accepted')
        observe('unmapped_taps',{'page':'menu'})
        frame('menu')
        tap(410,450,'more')
        frame('more')
        tap(130,300,'audio')
        page('menu')
        # The RH850 test bridge maps DOORS 5 to CAN byte 0x06. PQ interprets
        # those bits as rear left + passenger, regardless of GUI labels.
        vip('SPEED 0','RPM 840','DOORS 5','CL58S 75','CL58D 45','TEMP 19','BATT 121','HANDBRAKE 1')
        tap(310,300,'vehicle')
        # The bridge command name is not a confirmed vehicle interpretation.
        observe('vip_stop',dict(kmh100=0,rpm4=3360,temp10=190,driver=0,rl=1,passenger=1,rr=0,lights=1,pq162_2=1,volts100=1210,exRpm4=3360,exTempRaw=138,exDim=45),8)
        frame('vehicle')
        # Check which high-level controls the PQ test fixture actually has.
        # A rejected emulator command says nothing about the physical car.
        report_inputs={}
        for command in ('CAR_CLIM 44 42 4 7 2 1','CAR_RANGE 500','CAR_TRIP 0 1250 95 780 64',
                        'CAR_FPA 2','CAR_TPMS 1','CAR_SVC 15000 365 30000 730'):
            report_inputs[command.split()[0]]=q.vip(command)[:48]
        log('fixture_support',report_inputs)
        tap(151,130,'status')
        doors=['rl','rr','passenger','driver']
        for i,door in enumerate(doors):
            vip('DOORS '+str(1<<i))
            observe('vip_door_'+door,{k:int(k==door) for k in doors},2)
        vip('DOORS 15')
        observe('vip_doors_all',dict.fromkeys(doors,1))
        vip('HANDBRAKE 0')
        vip('REV 1','OPS 40 30 30 40')
        codes={'ops'+str(i+1):v for i,v in enumerate([40,30,30,40]*2)}
        observe('vip_reverse',dict(reverse=1,exReverse=1,**codes),5)
        frame('status')
        vip('OPS 10 10 10 10')
        observe('vip_ops_changed',dict.fromkeys(codes,10))
        page('audio')
        frame('audio_reverse')
        vip('REV 0','OPS 255 255 255 255','DOORS 0','CL58S 0','CL58D 0')
        observe('vip_clear',dict(reverse=0,exReverse=0,lights=0,pq162_2=0,**dict.fromkeys(doors,0),**dict.fromkeys(codes)),7)
        vip('TEMP 23','SPEED 68','RPM 2920','BATT 135')
        page('sport')
        observe('vip_second',dict(kmh100=6800,rpm4=11680,temp10=230,volts100=1350,exRpm4=11680,exTempRaw=146,exDim=0),7)
        frame('sport2')
        vip('SPEED 0','RPM 0')
        observe('engine_stopped',dict(kmh100=0,rpm4=0,exRpm4=0))
        vip('IGN 1')
        observe('accessory',dict(ignition=0,accessory=1,power=6))
        vip('IGN 2')
        observe('ignition',dict(ignition=1,accessory=1))
        processes('services_after')
        check_display('oem_after')
        observe('final',dict(connected=1,faults=0))
    finally:
        raw=q.serial_text()
        log('serial',dict(pages=re.findall(r'VPageManager::ShowPage (\d+)',raw)[-16:],
             primary_volume=re.findall(r'AUDIO_AM_PRIMARY_VOLUME_STATUS\s+(\d+)',raw)[-8:],
             queue_warnings=raw.count('VIP IPCL buffer full'),
             failures=[s for s in ('Kernel panic','failed to open /dev/fb0','Out of memory:', 'segfault at') if s in raw]))

    errors=[k for k,v in report.items() if isinstance(v,dict) and v.get('matched') is False]
    if report['boot']!='OEM first frame':errors.append('boot')
    for key in ['oem_before','oem_after']:
        if not report[key]:errors.append(key)
    for key in ['services_before','services_after']:
        if report[key]!=SERVICES:errors.append(key)
    if report['serial']['failures']:errors.append('serial')
    if not report['wheel_received']:errors.append('wheel_events')
    volume=str(report['initial']['observed']['volumeRaw'])
    if volume not in report['serial']['primary_volume']:errors.append('initial_volume')
    if len({report['frame_'+key] for key in ('home','vehicle','menu','more','status','sport','audio')})!=7:
        errors.append('duplicate_page')
    if report['frame_sport']==report['frame_sport2']:errors.append('sport_refresh')
    log('failed_checks',errors)
    if errors:raise RuntimeError('Failed QEMU checks: '+', '.join(errors))

def boot(bench,d,can_profile='LS'):
    if can_profile not in ('LS','HS'):raise ValueError('Unsupported test profile')
    if digest(BACKUP)!=LS_SHA or digest(GUEST23)!=UI23_SHA:raise ValueError('Unknown inputs')
    if not bench.name.endswith('-QEMU-APENAS.tar'):raise ValueError('QEMU archive expected')
    with tarfile.open(bench,'r:') as t,tarfile.open(BACKUP,'r:') as stock,tarfile.open(GUEST23,'r:') as ui:
        data=read(t,CLIENT,8<<20)
        validate_listener(data)
        validate(stock,ui,bench,data,(FONT,COMPACT))
    d.mkdir(exist_ok=False,parents=True)
    report=dict(qemu_only=True,reference='5532 LS',can_profile=can_profile,bench_sha256=digest(bench),client_sha256=hashlib.sha256(data).hexdigest())
    os.environ['RCD330_TEST_FW']=str(bench.resolve())
    for key in ['RCD330_CODING_PROFILE','RCD330_VIP_IMAGE','RCD330_TEST_CODING']:
        os.environ.pop(key,None)
    with tempfile.TemporaryDirectory() as tmp:
        profile=json.loads((ROOT/'emulator/coding/coding_pq.json').read_text())
        profile['can_speed']=can_profile
        path=Path(tmp)/'profile.json'
        path.write_text(json.dumps(profile))
        with Rcd330Qemu(coding_file=str(path)) as q:
            run(q,d,report)

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('bench',type=Path)
    cli.add_argument('result',type=Path)
    cli.add_argument('--profile',choices=('LS','HS'),default='LS',help='Virtual coding only. The reference remains 5532 LS.')
    args=cli.parse_args()
    boot(args.bench,args.result,args.profile)
