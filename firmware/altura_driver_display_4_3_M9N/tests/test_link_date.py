#!/usr/bin/env python3
"""The $ADAT link-date logic, run off the device.   (added v1.1.1-43-M9N CHANGE 2)

    python3 tests/test_link_date.py          from the sketch folder; needs python3 and g++

Lifts hexNibble(), linkDateFresh(), datParseLine() and usageDayNo() out of the sketch AS THEY
STAND, compiles them against stubs and drives them with a fake clock. Covers the civil-date
arithmetic, a valid sentence, every malformed sentence shape, the staleness window that makes
"Battery age" read "--" while the co-driver unit is disconnected, reconnection, and the 49-day
millis() wrap. Exit status is the number of failed checks.
"""
import glob, os, re, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
inos = glob.glob(os.path.join(here, '..', '*.ino'))
assert len(inos) == 1, inos
L = open(inos[0], encoding='utf-8').read().split('\n')

def block(start_sub):
    a = [i for i, l in enumerate(L) if start_sub in l]
    assert len(a) == 1, (start_sub, len(a))
    a = a[0]
    d = 0
    for k in range(a, len(L)):
        d += L[k].count('{') - L[k].count('}')
        if d == 0 and k > a:
            return '\n'.join(L[a:k + 1])
    raise AssertionError(start_sub)

parts = [block('static int hexNibble(char c) {'),
         block('static bool linkDateFresh() {'),
         block('static void datParseLine(const char *line) {'),
         block('static int32_t usageDayNo(uint32_t ymd) {')]

head = '''#include <stdint.h>
#include <stdio.h>
#include <string.h>
static uint32_t simNow=0; static uint32_t millis(){return simNow;}
static uint32_t linkBad=0;
#define LINK_DATE_FRESH_MS 10000u
static uint32_t linkDateYmd = 0;
static uint32_t linkDateMs = 0;
'''

test = r'''
static int fails=0;
#define CHECK(c,m) do{bool ok=(c);printf("%s  %s\n",ok?"PASS":"FAIL",m);if(!ok)fails++;}while(0)
/* Build a sentence with a correct checksum, the way the 3.5"'s dateLinkSend() does. */
static void feed(const char*body){ char l[48]; uint8_t cs=0; snprintf(l,sizeof l,"%s",body);
  for(const char*p=l+1;*p;p++) cs^=(uint8_t)*p; char full[64]; snprintf(full,sizeof full,"%s*%02X",l,cs); datParseLine(full); }
int main(){
  CHECK(usageDayNo(19700101)==0,"day zero 1970-01-01");
  CHECK(usageDayNo(20261217)-usageDayNo(20261216)==1,"one day apart");
  CHECK(usageDayNo(20280301)-usageDayNo(20280228)==2,"leap day 2028 spans two");
  CHECK(usageDayNo(20270101)-usageDayNo(20261217)==15,"across new year");
  simNow=100000; feed("$ADAT,20261217");
  CHECK(linkDateYmd==20261217u,"valid sentence accepted");
  CHECK(linkDateFresh(),"fresh right after arrival");
  simNow=109999; CHECK(linkDateFresh(),"still fresh at 9.9 s");
  simNow=110001; CHECK(!linkDateFresh(),"stale past 10 s -> age reads --");
  uint32_t badBefore=linkBad;
  simNow=120000; feed("$ADAT,20261218");
  CHECK(linkDateYmd==20261218u && linkDateFresh(),"reconnect refreshes within one sentence");
  CHECK(linkBad==badBefore,"valid sentences never count as bad");
  uint32_t keep=linkDateYmd;
  feed("$ADAT,2026121");      CHECK(linkDateYmd==keep,"short date rejected");
  feed("$ADAT,202612177");    CHECK(linkDateYmd==keep,"long date rejected");
  feed("$ADAT,2026X217");     CHECK(linkDateYmd==keep,"non-digit rejected");
  feed("$ADAT,20261317");     CHECK(linkDateYmd==keep,"month 13 rejected");
  feed("$ADAT,20261200");     CHECK(linkDateYmd==keep,"day 0 rejected");
  feed("$ADAT,19991217");     CHECK(linkDateYmd==keep,"year 1999 rejected");
  datParseLine("$ADAT,20261219*00"); CHECK(linkDateYmd==keep,"bad checksum rejected");
  datParseLine("$ADAT,20261219");    CHECK(linkDateYmd==keep,"no checksum rejected");
  CHECK(linkBad>badBefore,"malformed sentences did count as bad");
  simNow=0xFFFFFFFFu-5000u; feed("$ADAT,20261220");
  simNow=0xFFFFFFFFu+4000u; CHECK(linkDateFresh(),"fresh across the 49-day millis wrap");
  simNow=0xFFFFFFFFu+6000u; CHECK(!linkDateFresh(),"stale across the wrap too");
  printf("%d failed\n",fails); return fails; }
'''

with tempfile.TemporaryDirectory() as d:
    src, exe = os.path.join(d, 'sim.cpp'), os.path.join(d, 'sim')
    open(src, 'w', encoding='utf-8').write(head + '\n'.join(parts) + test)
    c = subprocess.run(['g++', '-std=gnu++17', '-O1', '-w', '-o', exe, src], capture_output=True, text=True)
    if c.returncode:
        print('The link-date block did not compile against the stubs:\n' + c.stderr[:4000])
        sys.exit(99)
    sys.exit(subprocess.run([exe]).returncode)
