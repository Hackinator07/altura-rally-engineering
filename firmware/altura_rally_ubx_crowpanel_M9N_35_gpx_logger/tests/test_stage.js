/* tests/test_stage.js — PC test of the page's stage finder. (v1.5.5-35-M9N CHANGE 2, BUG FIX 2)
   Lifts the real functions out of web/index.html (no copy to drift) and runs them on the rides
   tests/stage_gpx.c writes, which come out of the unit's own decider, mark logic and formatter.
   Run from the sketch folder, after stage_gpx (its header has the whole line):
     node tests/test_stage.js /tmp/stage_out [a real .gpx to smoke-test]
   STAGE_VERBOSE=1 in front prints each scenario's start and finish error.
   The DOMParser here is a small stand-in good for the unit's own GPX text and nothing else. */
"use strict";
const fs = require("fs"), path = require("path");
const dir = process.argv[2];
if (!dir) { console.log("usage: node tests/test_stage.js <folder written by stage_gpx> [real.gpx]"); process.exit(2); }
const html = fs.readFileSync(path.join(__dirname, "..", "web", "index.html"), "utf8");
const src = html.slice(html.lastIndexOf("<script>") + 8, html.lastIndexOf("</script>"));

/* the text of one top-level `function name(...) {...}`, skipping strings and comments while counting braces */
function lift(name) {
  const at = src.indexOf("\nfunction " + name + "(");
  if (at < 0) throw new Error("function " + name + " not found in web/index.html");
  let i = src.indexOf("{", at), depth = 0;
  for (; i < src.length; i++) {
    const c = src[i], d = src[i + 1];
    if (c == "/" && d == "*") { i = src.indexOf("*/", i + 2) + 1; continue; }
    if (c == '"' || c == "'") { for (i++; src[i] != c; i++) if (src[i] == "\\") i++; continue; }
    if (c == "{") depth++;
    else if (c == "}" && --depth == 0) return src.slice(at + 1, i + 1);
  }
  throw new Error("unbalanced " + name);
}
function liftLine(start) {
  const at = src.indexOf("\n" + start);
  if (at < 0) throw new Error("line not found: " + start);
  return src.slice(at + 1, src.indexOf("\n", at + 1));
}

class El {
  constructor(attrs, inner) { this.attrs = attrs; this.inner = inner; }
  getAttribute(n) { const m = new RegExp("\\b" + n + '="([^"]*)"').exec(this.attrs); return m ? m[1] : null; }
  get textContent() { return this.inner.replace(/<[^>]*>/g, ""); }
  getElementsByTagName(n) {
    if (n == "parsererror") return [];
    const re = new RegExp("<" + n + "(\\s[^>]*)?>([\\s\\S]*?)</" + n + ">", "g"), out = [];
    let m; while ((m = re.exec(this.inner))) out.push(new El(m[1] || "", m[2]));
    return out;
  }
}
class DOMParser { parseFromString(t) { return new El("", t); } }

const code = [
  'let ST={unit:"mph"},gpxRepaired=false;',
  liftLine("const KMH_MPH="), liftLine("const spdU="), liftLine("const spd=k=>"),
  liftLine("const STG_REST_S="), liftLine("const stgPack="),
  ...["hav", "parseGpx", "parseMk", "legTrip0", "legStage", "fmtStg", "stageOf", "stagesOf", "stgTag", "stgLine"].map(lift),
  "return {parseGpx,parseMk,legTrip0,legStage,fmtStg,stageOf,stagesOf,stgTag,stgLine,stgPack,STG_REST_S,STG_NEAR_M};",
].join("\n");
const W = new Function("DOMParser", code)(DOMParser);

let checks = 0, fails = 0;
function CHECK(c, what) { checks++; if (!c) { fails++; console.log("FAIL " + what); } }

/* ---- small pieces ---- */
CHECK(W.fmtStg(506600) == "8:26.6", "fmtStg 8:26.6");
CHECK(W.fmtStg(506699) == "8:26.6", "fmtStg cuts to tenths as the unit's pill does, it does not round");
CHECK(W.fmtStg(59999) == "0:59.9" && W.fmtStg(600000) == "10:00.0" && W.fmtStg(0) == "0:00.0", "fmtStg edges");
let m = W.parseMk("go 2026-12-19T15:01:03.240Z");
CHECK(m && m.k == "go" && m.v == Date.parse("2026-12-19T15:01:03.240Z"), "parseMk go");
m = W.parseMk("sw1 208760");
CHECK(m && m.k == "sw1" && m.v === 208760, "parseMk sw1");
CHECK(W.parseMk("go") === null && W.parseMk("xx 1") === null && W.parseMk("go not-a-time") === null && W.parseMk("") === null, "parseMk rejects what it does not know");
const pt = k => ({ k });
CHECK(!W.legTrip0([pt(""), pt(""), pt("")]), "legTrip0 none");
CHECK(W.legTrip0([pt(""), pt(""), pt("trip0"), pt("")]), "legTrip0: the mark is the THIRD point on a standing start (BUG FIX 2)");
CHECK(W.legTrip0([pt("trip0")]), "legTrip0 first");
CHECK(!W.legTrip0([pt(""), pt(""), pt(""), pt(""), pt("trip0")]), "legTrip0 does not look past the launch");
{ /* legStage: the mark, or the unit's TRIP figure back at zero */
  const tk = (v, k) => ({ k: k || "", tk: v });
  CHECK(W.legStage([[tk(3.2), tk(3.21), tk(3.22, "trip0")]], 0), "legStage: the mark alone is enough");
  CHECK(W.legStage([[tk(0.004), tk(0.01)]], 0), "legStage: a ride whose TRIP starts from zero is a stage, mark or no mark");
  CHECK(!W.legStage([[tk(3.2), tk(3.3)]], 0), "legStage: a ride that starts with TRIP well up is not");
  CHECK(W.legStage([[tk(3.2), tk(3.3)], [tk(0.01), tk(0.02)]], 1), "legStage: a later leg where TRIP fell back to zero");
  CHECK(!W.legStage([[tk(0.01), tk(0.03)], [tk(0.03), tk(0.04)]], 1), "legStage: a later leg that simply carries on from a small TRIP is not a new stage");
  CHECK(!W.legStage([[tk(NaN), tk(NaN)]], 0), "legStage: no TRIP figure and no mark, no stage");
}
CHECK(W.stgTag(1, "sw", 0) == "from stopwatch" && W.stgTag(1, "swf", 0) == "finish from stopwatch" && W.stgTag(1, "est", 0) == "finish estimated", "stgTag exact start");
CHECK(W.stgTag(0, "est", 0) == "start and finish estimated" && W.stgTag(0, "", 0) == "no finish found" && W.stgTag(0, "est", 1) == "TRIP reset while moving, finish estimated", "stgTag others");
CHECK(W.stgLine([]) === "" && W.stgLine(null) === "", "stgLine: a ride with no stage shows no line");

/* ---- the scripted rides ---- */
const BASE = Date.parse("2026-12-19T15:00:00.000Z");
const truth = JSON.parse(fs.readFileSync(path.join(dir, "truth.json"), "utf8"));
for (const t of truth) {
  const segs = W.parseGpx(fs.readFileSync(path.join(dir, t.name + ".gpx"), "utf8"));
  const st = W.stagesOf(segs), [how0, how1] = t.expect.split(","), n = t.name + ": ";
  CHECK(segs.length >= 1 && segs[0].length > 3, n + "the ride parses");
  CHECK(st.length == 1, n + "one stage in the ride (found " + st.length + ")");
  if (st.length != 1) continue;
  const s = st[0], T0 = BASE + t.t0, T1 = BASE + t.t1;
  /* the mark fields reached the points */
  CHECK(segs.flat().every(p => !isNaN(p.tk)), n + "every point carries the TRIP figure");
  if (how0 == "exact") {
    CHECK(s.exact0 && !s.rolling, n + "the start is a launch mark");
    CHECK(s.t0 === T0, n + "the stage starts on the very fix the gate first passed (off by " + (s.t0 - T0) + " ms)");
  } else if (how0 == "estimated") {
    CHECK(!s.exact0 && !s.rolling, n + "no marks: the start is estimated");
    CHECK(s.t0 - T0 >= 0 && s.t0 - T0 <= 2500, n + "the first point is at most 2.5 s after the true start (" + (s.t0 - T0) + " ms)");
  } else {
    CHECK(s.rolling && !s.exact0, n + "TRIP reset while moving is recognised");
    CHECK(s.t0 - T0 >= 0 && s.t0 - T0 <= 800, n + "it starts at the first point after the reset (" + (s.t0 - T0) + " ms on)");
  }
  if (how1 == "none") {
    CHECK(s.fin == null && s.ms == null && s.d == null, n + "no finish, so no time and no distance");
    CHECK(W.stgLine([W.stgPack(s)]) == "Stage: no finish found", n + "the list line says so");
    continue;
  }
  CHECK(s.fin == how1, n + "finish is '" + how1 + "' (got '" + s.fin + "')");
  if (how1 == "sw") {
    CHECK(s.ms === t.sw, n + "the stage time IS the stopwatch's figure (" + s.ms + " vs " + t.sw + ")");
    CHECK(Math.abs(s.t1 - T1) <= 1, n + "and it ends at the tap");
    CHECK(!W.stgLine([W.stgPack(s)]).includes("\u2248"), n + "a stopwatch time is not marked approximate");
  } else if (how1 == "swf") {
    CHECK(Math.abs(s.t1 - T1) <= 1, n + "the finish is the tap (" + (s.t1 - T1) + " ms)");
    CHECK(Math.abs(s.ms - (t.t1 - t.t0)) <= 1, n + "the time runs from the real launch, not from when the stopwatch started");
    CHECK(s.ms < t.sw, n + "so it is shorter than the stopwatch's own figure, which included the wait");
  } else {
    CHECK(Math.abs(s.t1 - T1) <= 700, n + "the estimated finish is within 0.7 s of where the braking began (" + (s.t1 - T1) + " ms)");
    CHECK(W.stgLine([W.stgPack(s)]).startsWith("Stage \u2248"), n + "an estimated time is marked approximate");
    CHECK(s.stood >= W.STG_REST_S, n + "it was found from a real stop");
  }
  if (process.env.STAGE_VERBOSE) console.log(n + "start " + (s.t0 - T0) + " ms, finish " + (s.t1 - T1) + " ms, time " + W.fmtStg(s.ms) + ", " + s.d.toFixed(1) + " m (truth " + t.d.toFixed(1) + "), " + W.stgTag(s.exact0, s.fin, s.rolling));
  const tol = how1 == "est" ? 25 + 0.015 * t.d : 15;
  CHECK(Math.abs(s.d - t.d) <= tol, n + "distance " + s.d.toFixed(1) + " m against the odometer's " + t.d.toFixed(1) + " m");
  CHECK(s.vmax > 100 && s.vmax < 125, n + "max speed is the stage's, " + s.vmax.toFixed(1) + " km/h");
}

/* ---- a launch mark that never reached the file ---- */
{ /* The pull-forward ride with its SECOND launch mark removed, as if that point had been lost. The
     start falls back to the first launch, and the 25 s wait on the line, 14 m in, must not be taken
     for the finish control: the stage still ends where the braking began. */
  const t = truth.find(x => x.name == "pull_forward"), segs = W.parseGpx(fs.readFileSync(path.join(dir, "pull_forward.gpx"), "utf8"));
  const go = segs.flat().filter(p => p.mk && p.mk.k == "go");
  CHECK(go.length >= 2, "pull_forward carries a mark for the creep and one for the launch");
  go[1].mk = null;
  const s = W.stagesOf(segs)[0];
  CHECK(s.exact0 && s.t0 === go[0].mk.v && s.t0 < BASE + t.t0 - 20000, "without the second mark the start is the creep");
  CHECK(s.fin == "est" && Math.abs(s.t1 - (BASE + t.t1)) <= 700, "and the wait on the line is not the finish (finish off by " + (s.t1 - (BASE + t.t1)) + " ms)");
}

/* ---- a reset on the move leaves the marked point at the end of the ride being closed ---- */
{
  const pre = W.parseGpx(fs.readFileSync(path.join(dir, "rolling_lag_pre.gpx"), "utf8")), ride = W.parseGpx(fs.readFileSync(path.join(dir, "rolling_lag.gpx"), "utf8"));
  CHECK(pre.flat().some(p => p.k == "trip0") && !ride.flat().some(p => p.k == "trip0"), "rolling_lag: the trip0 point is in the OLD ride and the new one has none");
  CHECK(W.stagesOf(pre).length == 0, "rolling_lag: those last points are not reported as a stage of the old ride");
  CHECK(ride[0][0].tk <= 0.05, "rolling_lag: the new ride's TRIP figure starts from zero, which is what marks it as a stage");
  const os = W.parseGpx(fs.readFileSync(path.join(dir, "reset_on_stop.gpx"), "utf8"));
  CHECK(!os.flat().some(p => p.k == "trip0") && os[0][0].k == "stop", "reset_on_stop: no point is typed trip0; the ride opens on the stop point");
}

/* ---- the ride before the reset holds no stage ---- */
{
  const segs = W.parseGpx(fs.readFileSync(path.join(dir, "clean_est_pre.gpx"), "utf8"));
  CHECK(W.stagesOf(segs).length == 0, "a ride that does not begin with a TRIP reset has no stage");
}

/* ---- a real ride, if one was given: it must not throw, whatever is in it ---- */
if (process.argv[3]) {
  const segs = W.parseGpx(fs.readFileSync(process.argv[3], "utf8"));
  const st = W.stagesOf(segs);
  console.log("real ride: " + segs.length + " legs, " + segs.flat().length + " points, " + st.length + " stage(s)");
  for (const s of st) console.log("  leg " + s.leg + ": " + W.stgTag(s.exact0, s.fin, s.rolling) + (s.fin ? ", " + W.fmtStg(s.ms) + ", " + (s.d / 1609.344).toFixed(2) + " mi, max " + (s.vmax / 1.609344).toFixed(0) + " mph" : ""));
  CHECK(true, "real ride ran");
}

console.log(checks + " checks, " + fails + " failures");
process.exit(fails ? 1 : 0);
