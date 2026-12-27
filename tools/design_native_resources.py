#!/usr/bin/env python3
"""Adapt selected, locally supplied MIB2 pictograms into distinct Visteon assets.
Preserve dimensions, labels, touch geometry and disabled states. QEMU only.
"""
from PIL import Image, ImageDraw, ImageOps, ImageChops, ImageFilter
from pathlib import Path
import json, re, hashlib, sys
root=Path(__file__).resolve().parent.parent
gallery=root/'emulator/redux-lab/gallery-5532'
ref=root/'emulator/mib-reference/skin1-images-reference-png'
out=Path(sys.argv[1]); out.mkdir(parents=True,exist_ok=False)
for tier in ('detail','compact','simple'): (out/tier).mkdir()
targets={x['name']:x for x in json.load(open(gallery/'index.json')) if x.get('width') and x.get('source')=='firmware-ovg'}
paths={p.stem:p for p in gallery.glob('*/*.png')}
records=[]
def reference(i):
 im=Image.open(ref/f'{i:05}.png').convert('RGBA')
 return im.crop(im.getchannel('A').getbbox())
def tint(i,w,h,color,quality,scale=.83):
 im=reference(i)
 m=im.getchannel('A')
 m.thumbnail((max(1,int(w*scale)),max(1,int(h*scale))),Image.Resampling.LANCZOS)
 # thumbnail never enlarges: high-res symbols can be used directly; small icons
 # are enlarged only for the original large card composition.
 if min(w,h)>100:
  s=min(w*scale/im.width,h*scale/im.height);m=im.getchannel('A').resize((int(im.width*s),int(im.height*s)),Image.Resampling.LANCZOS)
 if quality=='compact':m=m.point(lambda a:((a+16)//32)*32 if a<240 else 255)
 if quality=='simple':m=m.point(lambda a:255 if a>=112 else 0)
 icon=Image.new('RGBA',m.size,color);icon.putalpha(m.point(lambda a:a*color[3]//255))
 return icon
def centered(canvas,icon,cy=None):
 canvas.alpha_composite(icon,((canvas.width-icon.width)//2,((canvas.height-icon.height)//2 if cy is None else cy-icon.height//2)))
def quant(im,tier):
 # Use a consistent RGB for fully transparent pixels to keep OVG RLE compact.
 p=im.load()
 for y in range(im.height):
  for x in range(im.width):
   r,g,b,a=p[x,y]
   if not a:p[x,y]=(0,0,0,0)
   elif tier=='compact':p[x,y]=(r//8*8,g//8*8,b//8*8,a//16*16 if a>0 and a<240 else a)
 return im
def add(n,kind,source,fn):
 if n not in targets or n not in paths: return
 t=targets[n];old=Image.open(paths[n]).convert('RGBA')
 for tier in ('detail','compact','simple'):
  im=fn(old,tier);assert im.size==old.size
  quant(im,tier).save(out/tier/(n+'.png'))
 records.append({'target':n,'category':t['category'],'kind':kind,'mib_skin1_id':source,'size':[old.width,old.height]})
def icon(n,i,disabled=False,pressed=False,ink=None):
 def f(old,q):
  w,h=old.size
  # Keep the original icon footprint, never change the touch region.
  bbox=old.getchannel('A').getbbox()
  if not bbox:return old
  canvas=Image.new('RGBA',old.size)
  color=ink or ((113,129,143,255) if disabled else (115,203,233,255) if pressed else (232,241,246,255))
  bw,bh=bbox[2]-bbox[0],bbox[3]-bbox[1]
  m=tint(i,max(bw+3,6),max(bh+3,6),color,q,scale=1.0)
  canvas.alpha_composite(m,((w-m.width)//2,(h-m.height)//2))
  return canvas
 add(n,'adapted pictogram',i,f)
def plate(n,i,mode='hero'):
 def f(old,q):
  w,h=old.size;im=Image.new('RGBA',old.size);d=ImageDraw.Draw(im)
  if q=='simple':
   # Solid runs across whole rows are very economical on the native RLE.
   if mode=='preset':
    d.rectangle((0,0,w-1,h-14),fill=(29,43,54,255))
    d.rectangle((0,h-45,w-1,h-14),fill=(39,57,69,255))
    d.line((0,0,w-1,0),fill=(96,121,136,255))
    return im
   d.rectangle((0,0,w-1,h-16),fill=(24,37,48,255))
   d.rectangle((0,0,w-1,2),fill=(95,123,142,255))
   d.rectangle((0,h-20,w-1,h-16),fill=(60,88,106,255))
   glyph=tint(i,int(w*.48),int(h*.42),(196,214,225,255),q,scale=.95)
   centered(im,glyph,int(h*.46))
   return im
  if mode=='preset':
   # Station text and bottom labels are drawn by native HMI, not baked into art.
   rect=(3,3,w-4,h-14)
   d.rounded_rectangle(rect,radius=7,fill=(29,43,54,255),outline=(74,94,107,255),width=1)
   d.rectangle((8,h-51,w-9,h-17),fill=(36,52,63,255))
   d.line((12,h-52,w-13,h-52),fill=(91,112,124,255),width=1)
   d.line((7,5,7,26),fill=(109,165,192,255),width=2)
   return im
  # A custom two-layer plate with an inset, metallic pictogram and lower rule.
  # No borrowed card layout; the reference supplies only the semantic symbol.
  m=10;bot=h-18
  d.rounded_rectangle((m,m,w-m-1,bot),radius=15,fill=(18,28,38,255),outline=(71,91,105,255),width=2)
  d.rounded_rectangle((m+7,m+7,w-m-8,bot-7),radius=12,outline=(38,56,69,255),width=1)
  d.line((m+13,m+10,w-m-14,m+10),fill=(100,126,140,255),width=1)
  d.rounded_rectangle((w//2-42,bot-17,w//2+42,bot-14),radius=2,fill=(80,125,149,255))
  glyph=tint(i,int(w*.62),int(h*.58),(176,197,211,255),q,scale=.95)
  centered(im,glyph,int(h*.47))
  return im
 add(n,'new plate geometry + reference symbol' if i else 'new preset geometry',i,f)
# source plates: semantic correspondence checked against both contact sheets
for n,i in {
'im_media_main_overview_source_bt':294,'im_media_main_overview_source_cd':611,
'im_media_main_overview_source_dvd':625,'im_media_main_overview_source_not_plug':594,
'im_media_main_overview_sourceoff_aux':609,'im_media_main_overview_sourceoff_bt':613,
'im_media_main_overview_sourceoff_ipod':598,'im_media_main_overview_sourceoff_sd':608,
'img_media_main_overview_aux_icon':609,'img_phone_main_icon_plate':1556,
}.items():plate(n,i)
# All source variants found on the Visteon: no invented capabilities.
for n in targets:
 if n in {r['target'] for r in records}:continue
 if n.startswith(('im_media_main_overview_source','img_media_main_overview_')) and targets[n]['width']==242 and targets[n]['height']==282:
  if 'usb' in n:plate(n,604)
  elif '_sd' in n:plate(n,608)
  elif 'ipod' in n:plate(n,598)
  elif 'aux' in n:plate(n,609)
  else:plate(n,294)
for n in ('img_btn_tuner_main_preset_01_n_bg','img_btn_tuner_delete_preset_01_n_bg','img_btn_tuner_store_preset_01_n_bg'):
 plate(n,None,'preset')
# direct semantic mappings. No warnings, battery, wireless status or identity logos.
mapping={
'img_btn_tuner_main_cb_manu_n_icon':867,'img_btn_tuner_main_cb_manu_icon_glow':867,
'img_btn_tuner_main_cb_send_n_icon':871,'img_btn_tuner_main_cb_send_icon_glow':871,
'img_btn_car_entry_main_tuner_prev_st_n':683,'img_btn_car_entry_maintuner_next_st_n':682,
'img_car_entry_main_source_tuner_n':841,'img_car_entry_main_source_tuner_p':841,
'img_media_main_overview_brwnormal':663,'img_media_main_overview_brwpress_glow':663,'img_media_main_overview_brwdisable':663,
'img_media_main_overview_nextnormal':682,'img_media_main_overview_nextdisable':682,'img_media_main_overview_prenormal':683,'img_media_main_overview_predisable':683,
'img_media_main_overview_play_icon_n':648,'img_media_main_overview_play_icon_d':648,'img_media_main_overview_pause_icon_n':650,'img_media_main_overview_pause_icon_d':650,
'img_media_main_overveiw_icon_mix_n':797,'img_media_main_overveiw_icon_mix_n_d':797,
'img_media_main_overveiw_icon_repeat_folder':795,'img_media_main_overveiw_icon_repeat_folder_d':795,'img_media_main_overveiw_icon_repeat_folder_glow':795,
'img_media_main_overveiw_icon_repeat_track':791,'img_media_main_overveiw_icon_repeat_track_glow':791,
'img_car_entry_main_source_media_n':843,'img_car_entry_main_source_media_p':843,
'img_btn_phone_controlbar_dial_visibility_icon':821,'img_btn_phone_controlbar_dial_glow':821,
'img_btn_phone_controlbar_pb_visibility_icon':811,'img_btn_phone_controlbar_pb_visibility_icon_glow':811,
'img_btn_phone_controlbar_list_visibility_icon':809,'img_btn_phone_controlbar_list_glow':809,
'img_btn_phone_controlbar_sms':817,'img_btn_phone_controlbar_sms_glow':817,'img_btn_phone_controlbar_new_sms':817,'img_btn_phone_controlbar_new_sms_glow':817,
'img_btn_search_new_phone_widget_visibility_icon':845,'img_btn_search_new_phone_widget_visibility_icon_glow':845,
'img_btn_appconnect_view_connect_info_visibility_icon_0':829,'img_btn_mirrorlink_main_controlbar_apps_states_n':310,'img_btn_mirrorlink_main_controlbar_apps_states_d':310,
'img_btn_mirrorlink_main_controlbar_connect_states_n':827,'img_btn_mirrorlink_main_controlbar_connect_states_d':827,
'img_btn_mirrorlink_main_controlbar_phone_states_n':290,
'image_btn_bass_mid_treble_rest_icon':635,'img_system_setup_screensetup_main_dropdown_brightness_in_dd_icon_disable':684,
'image_system_date_adjust_year_down_btn_normal_icon':684,'image_system_date_adjust_year_up_btn_normal_icon':681,
'image_system_date_adjust_year_down_btn_disabled_icon':684,'image_system_date_adjust_year_up_btn_disabled_icon':681,
'image_btn_search_result_search_icon':652,
}
for n in targets:
 for key,i in {'aux':609,'bt':613,'btaudio':613,'sd':608,'usb':604,'music':294,'folder':660,'play':648,'pause':650,'track':294}.items():
  if re.match(r'^img_(media_main_overview_controlbar_source|media_main_overveiw_pushup|media_brw_item01|car_miniplayer_source_icon)_'+key+r'(_|$)',n) and (targets[n]['width']<100 or key!='folder'):
   mapping.setdefault(n,i)
for n,i in mapping.items():
 disabled=bool(re.search(r'(_d$|_d_|disable)',n)); pressed=bool(re.search(r'(glow|_p$)',n))
 # Dark symbols on light configuration rows must remain dark.
 ink=(69,85,95,255) if 'dropdown_brightness' in n or 'date_adjust' in n else None
 icon(n,i,disabled,pressed,ink)
# App-Connect: real logos remain unchanged inside distinct inactive capsules.
for n,i in [('img_app_noconnect_view_androidauto_0',1568),('img_app_noconnect_view_carplay_0_0',1568),('img_app_noconnect_view_mirrorlink_0',1568),('img_app_noconnect_view_carlife_0_0',1568)]:
 def f(old,q,i=i):
  im=Image.new('RGBA',old.size);w,h=old.size;d=ImageDraw.Draw(im)
  d.rounded_rectangle((8,37,w-9,121),radius=11,fill=(24,37,48,224),outline=(65,84,99,255),width=1)
  d.line((20,39,w-21,39),fill=(83,109,124,255),width=1)
  # Keep genuine manufacturer logo and its disabled alpha.
  im.alpha_composite(old)
  if q=='simple':
   im=old.copy();d=ImageDraw.Draw(im)
   # Underline instead of a whole tile: logos and inactive alpha stay intact.
   d.line((36,106,w-37,106),fill=(71,99,117,190),width=2)
  return im
 add(n,'inactive App-Connect capsule, logo unchanged',None,f)
# Real backdrop/header textures, changed geometry not just hue.
def strip(old,q):
 im=Image.new('RGBA',old.size,(18,29,40,245));d=ImageDraw.Draw(im)
 d.rectangle((0,im.height-2,im.width-1,im.height-1),fill=(64,88,104,255))
 return im
add('img_main_page_status_line_bg','new header band',None,strip)
# Car-connect spot: removing old horizon glare and placing a restrained edge rail.
def spot(old,q):
 im=Image.new('RGBA',old.size);d=ImageDraw.Draw(im)
 # Lower rule only, no overlap with projected text.
 y=old.height-32;d.rectangle((24,y,old.width-25,y+1),fill=(58,81,96,200))
 return im
add('img_app_connect_view_spot','new platform rail',None,spot)
(out/'adaptation.json').write_text(json.dumps(records,indent=2,ensure_ascii=False))
print(len(records),'distinct targeted assets')
