#!/usr/bin/env python3
"""Battery warning logic, run off the device.   (added v1.5.3-35-M9N CHANGE 2)

    python3 tests/test_battery.py            from the sketch folder; needs python3 and g++

Lifts the battery block out of the sketch AS IT STANDS (from the "battery estimate (no sense line)"
comment to buildMainUI()), compiles it against stub headers, and drives it with a fake clock, a fake
GPS and fake touches. It tests the logic only: nothing here draws.

The stubs keep just enough of LVGL to be meaningful: objects remember their HIDDEN flag and labels
remember their text; everything else is a no-op. makeBtn() records each callback, and the test
presses pop-up buttons by the order batBuildUI() creates them:
    BTN[0] pop-up CANCEL   BTN[1] pop-up WIRED/BATTERY   BTN[2] pop-up CHARGED
    BTN[3] panel DISMISS   BTN[4] panel WIRED
If that order changes, change the indices below. Exit status is the number of failed checks.
"""
import glob, os, re, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
inos = glob.glob(os.path.join(here, '..', '*.ino'))
assert len(inos) == 1, inos
L = open(inos[0], encoding='utf-8').read().split('\n')

def idx(sub):
    h = [i for i, l in enumerate(L) if sub in l]
    assert len(h) == 1, (sub, len(h))
    return h[0]

a = idx('/* v1.0.4-M9N-35 CHANGE 1 \u2014 battery estimate (no sense line): software power model. */')
b = idx('void buildMainUI() {')
body = '\n'.join(L[a:b])

fn = sorted(set(re.findall(r'\b(lv_[a-z0-9_]+)\s*\(', body)))
fonts = sorted(set(re.findall(r'&(lv_font_[a-z0-9_]+)', body)))
syms = sorted(set(re.findall(r'\b(LV_SYMBOL_[A-Z0-9_]+)\b', body)))
consts = sorted(set(re.findall(r'\b(LV_[A-Z0-9_]+)\b', body)) - set(syms) - {'LV_OBJ_FLAG_HIDDEN'})
real = {'lv_color_hex', 'lv_screen_active', 'lv_obj_has_flag', 'lv_layer_top', 'lv_obj_create',
        'lv_label_create', 'lv_obj_add_flag', 'lv_obj_clear_flag', 'lv_label_set_text'}

h = ['#include <stdint.h>', '#include <stdio.h>', '#include <string.h>', '#include <vector>', '#include <string>',
     'struct Any{ template<class T> operator T() const {return T();} };',
     'struct lv_obj_t{int flags=0; std::string txt;}; struct lv_event_t{int x;}; struct lv_timer_t{int x;}; struct lv_font_t{int x;};',
     'typedef int lv_event_code_t; typedef void(*lv_event_cb_t)(lv_event_t*);',
     'struct lv_color_t{int v;}; inline lv_color_t lv_color_hex(uint32_t){return lv_color_t();}',
     '#define LV_OBJ_FLAG_HIDDEN 1',
     'static lv_obj_t SCR_MAIN, TOP; static lv_obj_t *scr_main=&SCR_MAIN,*scr_menu,*scr_power,*scr_freset,*scr_usage;',
     'inline lv_obj_t* lv_screen_active(){return scr_main;} inline lv_obj_t* lv_layer_top(){return &TOP;}',
     'inline lv_obj_t* lv_obj_create(lv_obj_t*){return new lv_obj_t;} inline lv_obj_t* lv_label_create(lv_obj_t*){return new lv_obj_t;}',
     'inline void lv_obj_add_flag(lv_obj_t*o,int f){o->flags|=f;} inline void lv_obj_clear_flag(lv_obj_t*o,int f){o->flags&=~f;} inline bool lv_obj_has_flag(lv_obj_t*o,int f){return o->flags&f;}',
     'inline void lv_label_set_text(lv_obj_t*o,const char*t){o->txt=t;}']
h += ['template<class...A> Any %s(A...){return Any();}' % f for f in fn if f not in real]
h += ['static lv_font_t %s;' % f for f in fonts]
h += ['#define %s "s"' % s for s in syms]
h += ['enum { LV__PAD=1000, %s };' % ', '.join(consts)]
h += [r'''
static uint32_t simNow=0; inline uint32_t millis(){return simNow;}
static int saves=0;
struct Preferences{ bool begin(const char*,bool){return true;} bool clear(){return true;}
 float getFloat(const char*,float d){return d;} uint32_t getULong(const char*,uint32_t d){return d;} bool getBool(const char*,bool d){return d;}
 void putFloat(const char*k,float){ if(!strcmp(k,"bat_used")) saves++; } void putULong(const char*,uint32_t){} void putBool(const char*,bool){} };
Preferences prefs;
struct Theme{uint32_t bg,fg,btn;}; static const Theme THEMES[2]={}; static uint8_t themeIdx=0;
struct Rally{ bool locValid=false,dateValid=false; double currentSpeed=0; uint8_t gpsDay=1,gpsMonth=1,gpsYear=27; } rally;
static void* dataMutex; enum{portMAX_DELAY};
inline void xSemaphoreTake(void*,int){} inline void xSemaphoreGive(void*){}
static uint8_t blPct=100; static bool bleScanning=false;
#define USAGE_ROWS 6
static lv_obj_t *lblUsageVal[USAGE_ROWS];
static lv_obj_t *capPwrSrc,*iconPwrSrc,*frPopBackdrop;
static uint32_t batLastTouchMs=0; static bool touchDown=false;
static std::vector<lv_event_cb_t> BTN;
static lv_obj_t *makeBtn(lv_obj_t*,int32_t,int32_t,int32_t,int32_t,lv_event_cb_t cb,lv_event_code_t ev=0){BTN.push_back(cb);return new lv_obj_t;}
static lv_obj_t *makeBtnLabel(lv_obj_t*){return new lv_obj_t;}
static void powerRefresh(){} static void usageRefresh(){}
''']

test = r'''
static float pct(){ return (BAT_CAPACITY_MAH-batUsedMah)*100.0f/BAT_CAPACITY_MAH; }
static void tick(int secs){ for(int i=0;i<secs;i++){ simNow+=1000; batTick_cb(nullptr); batTouchPoll(); } }
static void tap(){ touchDown=true; batLastTouchMs=simNow; simNow+=100; batLastTouchMs=simNow; batTouchPoll(); touchDown=false; batTouchPoll(); }
static int fails=0;
#define CHECK(c,msg) do{ bool ok=(c); printf("%s  %s\n", ok?"PASS":"FAIL", msg); if(!ok) fails++; }while(0)
static void setPct(float p){ batUsedMah=BAT_CAPACITY_MAH*(1.0f-p/100.0f); }
int main(){
  batBuildUI(); batTickMs=simNow;
  batUsb=true; batKnown=true; setPct(1); rally.locValid=true; rally.currentSpeed=0;
  tick(400); tap(); CHECK(!batWarnActive && batBadgeCache==0,"WIRED at 1%: no panel, no badge");
  batUsb=false; setPct(4.5f); batStillSince=simNow; tick(1);
  CHECK(batBadgeCache==1 && batBadgeLbl->txt=="LOW\nPLUG IN","BATTERY 4%: badge LOW / PLUG IN");
  tick(200); tap(); CHECK(!batWarnActive,"parked 200 s, tap: no panel yet");
  tick(60); CHECK(!batWarnActive,"parked 260 s untouched: no panel");
  tick(60); CHECK(!batWarnActive,"parked 5 min+ untouched: still no panel by itself");
  tap(); CHECK(batWarnActive,"parked 5 min+, tap released: panel opens");
  rally.currentSpeed=5; tick(1); CHECK(!batWarnActive,"car moves: panel hides");
  tick(600); tap(); CHECK(!batWarnActive,"driving 10 min with taps: never opens");
  rally.locValid=false; rally.currentSpeed=0; tick(900); tap(); tick(1); tap();
  CHECK(!batWarnActive,"GPS blackout 15 min, speed zeroed, taps: never opens");
  CHECK(batBadgeCache>=1 && !(batBadge->flags&1) && (batIcon->flags&1) && (batTxt->flags&1),"badge shown, glyph and time hidden, through the blackout");
  rally.locValid=true; tick(100); tap(); CHECK(!batWarnActive,"fix back 100 s: not yet");
  tick(210); tap(); CHECK(batWarnActive,"fix back 5 min+ and tap: opens");
  BTN[3](nullptr); CHECK(!batWarnActive && batHold,"DISMISS closes and holds");
  tick(880); tap(); CHECK(!batWarnActive,"14.7 min after DISMISS, tap: stays closed");
  tick(30); tap(); CHECK(batWarnActive,"15 min after DISMISS, next tap: reopens");
  BTN[4](nullptr); tick(2); tap(); CHECK(!batWarnActive && batUsb && batBadgeCache==0,"WIRED on panel: closed, badge gone, stays closed");
  batUsb=false; batStillSince=simNow-400000u; tick(1); CHECK(batPanelArmed,"armed again on BATTERY");
  touchDown=true; batLastTouchMs=simNow+1; batUsb=true; touchDown=false; batTouchPoll();
  CHECK(!batWarnActive,"tap that switches to WIRED does not open the panel");
  batUsb=false; tick(1); batShowPopup(); tap(); CHECK(!batWarnActive,"POWER pop-up showing: panel waits");
  batHidePopup(); batTouchPoll(); CHECK(batWarnActive,"pop-up closed: panel opens");
  BTN[3](nullptr);
  batUsb=false; BTN[2](nullptr); tick(1); CHECK(pct()>99 && !batUsb && batBadgeCache==0 && useChg==1,"CHARGED: full, still BATTERY, badge gone, charge counted");
  batUsb=true; BTN[2](nullptr); CHECK(batUsb,"CHARGED on WIRED keeps WIRED");
  batUsb=false; batKnown=true; setPct(0); tick(1); CHECK(batBadgeCache==2 && batBadgeLbl->txt=="EMPTY\nPLUG IN","0%: EMPTY / PLUG IN");
  setPct(6); tick(1); CHECK(batBadgeCache==0,"6%: no badge");
  batKnown=false; setPct(1); batHold=false; batStillSince=simNow-400000u; tick(2); tap(); CHECK(!batWarnActive && batBadgeCache==0,"no CHARGED baseline: no badge, no panel");
  batKnown=true; setPct(4); saves=0; tick(60); CHECK(saves==4,"<=5%: saved every 15 s");
  setPct(10); batLastSaveMs=simNow; saves=0; tick(120); CHECK(saves==2,"<=15%: saved every 60 s");
  setPct(50); batLastSaveMs=simNow; saves=0; tick(600); CHECK(saves==2,"above 15%: saved every 5 min");
  simNow=0xFFFFFFFFu-200000u; batTickMs=simNow; batStillSince=simNow; batLastSaveMs=simNow; batHold=false; setPct(4); rally.locValid=true; rally.currentSpeed=0;
  tick(320); tap(); CHECK(batWarnActive,"across the 49-day millis wrap: still arms and opens");
  printf("%d failed\n",fails); return fails;
}
'''

with tempfile.TemporaryDirectory() as d:
    src, exe = os.path.join(d, 'sim.cpp'), os.path.join(d, 'sim')
    open(src, 'w', encoding='utf-8').write('\n'.join(h) + '\n' + body + test)
    c = subprocess.run(['g++', '-std=gnu++17', '-O1', '-w', '-o', exe, src], capture_output=True, text=True)
    if c.returncode:
        print('The battery block did not compile against the stubs:\n' + c.stderr[:4000])
        sys.exit(99)
    sys.exit(subprocess.run([exe]).returncode)
