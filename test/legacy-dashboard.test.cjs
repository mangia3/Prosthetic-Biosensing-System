const { test } = require("node:test");
const assert = require("node:assert/strict");
const { readFileSync } = require("node:fs");
const html = readFileSync("docs/legacy/v2.5.html", "utf8");
const source = html.match(/<script id="analytics">([\s\S]*?)<\/script>/)[1];
const { Analysis, C, exposure, warning, forecast, recoveryStep, emptyTotal, csvCell, chartBounds, quickProjection } =
  new Function(source + "; return {Analysis,C,exposure,warning,forecast,recoveryStep,emptyTotal,csvCell,chartBounds,quickProjection};")();

function reading(t, {m=0,h=0,l=0,boot=1,excRev=0,tareRev=0,old=false,sat=false,enabled=true}={}) {
  return {t,boot,excRev,tareRev,hz:2000,enabled,autoProbe:true,temp:[28+h,27],tempT:[t,t],
    fsr:{pct:25+l,mv:750,raw:1024,t,sat:false},
    cond:[{mv:sat?null:42+m,t:old?1:t-0.2,sat},{mv:39,t:t-0.3,sat:false}]};
}

function baseline(a) {
  for (let t=1;t<=16;t+=0.5) a.accept(reading(t));
  assert.equal(a.setBaseline(),"");
}

test("baseline window, timestamps, configuration and segment isolation", () => {
  const a=new Analysis();
  for (let t=1;t<=15;t+=0.5) a.accept(reading(t));
  assert.match(a.setBaseline(),/capture/);
  assert.equal(a.accept(reading(14)),false);
  assert.equal(a.accept(reading(15)),false);
  a.accept(reading(16));
  assert.equal(a.setBaseline(),"");
  a.accept(reading(16.5,{m:30,l:25}));
  a.accept(reading(17,{m:30,l:25}));
  assert.ok(a.segment.total.D>0);
  const original=a.segment.baseline;
  a.accept(reading(17.5,{tareRev:1}));
  assert.equal(a.segment,null);
  assert.ok(a.sessionTotal.D>0);
  assert.ok(a.records.some(r=>r.baseline===original));
  for (let t=18;t<=33;t+=0.5) a.accept(reading(t,{tareRev:1}));
  assert.equal(a.setBaseline(),"");
  assert.equal(a.segment.total.D,0);
  assert.notEqual(a.segment.baseline.id,original.id);
  a.accept(reading(34,{tareRev:1,excRev:1}));
  assert.equal(a.segment,null);
  a.accept(reading(1,{boot:2}));
  assert.equal(a.last.boot,2);
});

test("reject noisy, stale, saturated and cached baseline samples",()=>{
  const noisy=new Analysis();
  const cached=new Analysis();
  for(let t=1;t<=16;t+=0.5){
    noisy.accept(reading(t,{m:t%1?25:0}));
    const p=reading(t);
    p.cond[1].t=1+Math.floor((t-1)/3)*3;
    cached.accept(p);
  }
  assert.match(noisy.setBaseline(),/unstable/);
  assert.ok(cached.candidates.length<10);
  const a=new Analysis();
  baseline(a);
  a.accept(reading(16.5,{old:true}));
  assert.match(a.issue,/stale/);
  assert.equal(a.segment,null);
  a.accept(reading(17,{sat:true}));
  assert.match(a.issue,/saturation/);
});

test("warning timers use elapsed time and hysteresis",()=>{
  let w=warning({},20,20,0);
  w=warning(w,20,20,4.9);
  assert.equal(w.active,false);
  w=warning(w,20,20,5);
  assert.equal(w.active,true);
  w=warning(w,15,20,6);
  w=warning(w,16,20,10);
  assert.equal(w.below,null);
  w=warning(w,15,20,10.1);
  assert.equal(warning(w,15,20,15.2).active,undefined);
});

test("heat and loading persist without wetness; negative response is separate; gaps reset",()=>{
  const a=new Analysis();
  baseline(a);
  for(let t=16.5;t<=22;t+=0.5) a.accept(reading(t,{m:-24,h:2.5,l:23}));
  assert.ok(a.flags.Heat.active && a.flags.Loading.active);
  assert.ok(a.flags["Lower electrode response"].active);
  assert.ok(!a.flags.Wet.active);
  a.accept(reading(26,{m:30,h:3,l:30}));
  assert.equal(a.segment,null);
  assert.equal(a.flags.Heat,undefined);
});

test("weighted exposure uses valid elapsed time and excludes recovery and replay",()=>{
  const d=emptyTotal();
  exposure(d,{t:10,M:40,L:30,H:2},{t:10.5});
  assert.equal(d.D,1.5);
  assert.equal(d.wetLoad,0.5);
  assert.equal(d.wetHeat,0.5);
  exposure(d,{t:10.5,M:40,L:30,H:2},{t:20});
  assert.equal(d.D,1.5);
  const a=new Analysis();
  baseline(a);
  a.accept(reading(16.5,{m:30,l:22,h:3}));
  assert.equal(a.startRecovery(),"");
  a.accept(reading(17,{m:30,l:22,h:3}));
  a.accept(reading(17,{m:30,l:22,h:3}));
  assert.equal(a.segment.total.D,0);
  assert.equal(a.predictions.M.status,"Collecting trend");
  a.endRecovery();
  assert.deepEqual(a.trend,[]);
});

const trend=fn=>Array.from({length:41},(_,i)=>({t:i*2,M:fn(i*2)}));

test("forecast quality gates and crossing against held-out synthetic points",()=>{
  const heldOut = t=>t*0.15+Math.sin(t/5)*0.04;
  const rising=trend(heldOut);
  const f=forecast(rising,"M",20,0.1,1,80,heldOut(80));
  assert.equal(f.status,"Conditional crossing");
  assert.ok(Math.abs(f.eta-(20/0.15-80))<3);
  const truth=[90,100,110,120].map(heldOut);
  const mae=values=>values.reduce((total,v,i)=>total+Math.abs(v-truth[i]),0)/truth.length;
  const modeled=truth.map((_,i)=>f.fitted+f.slope*(i+1)*10/60);
  const persistence=truth.map(()=>heldOut(80));
  assert.ok(mae(modeled)<0.35);
  assert.ok(mae(modeled)<mae(persistence));
  assert.equal(forecast(rising.slice(-4),"M",20,0,1,80,12).status,"Collecting trend");
  assert.equal(forecast(trend(()=>11),"M",20,0,1,80,11).status,"Flat or falling");
  assert.equal(forecast(trend(t=>15-t/10),"M",20,0,1,80,7).status,"Flat or falling");
  assert.equal(forecast(trend(t=>t*0.06),"M",20,0,1,80,4.8).status,"Beyond 2-minute horizon");
  assert.equal(forecast(trend(t=>t*0.2+Math.sin(t)*10),"M",20,0,1,80,16).status,"Uncertain trend");
  assert.equal(forecast(rising,"M",20,0,1,80,21).status,"Uncertain trend");
  console.log(`Synthetic holdout MAE: OLS ${mae(modeled).toFixed(3)} mV; persistence ${mae(persistence).toFixed(3)} mV`);
});

test("cycle detector handles jitter, double peaks, sustained force, gaps and moisture classification",()=>{
  const a=new Analysis();
  baseline(a);
  a.accept(reading(16.5,{m:30}));
  let seq=0,t=16.5;
  function play(count,pct){
    for(let i=0;i<count;i++){
      t+=i%2?0.021:0.019;
      a.acceptForce([++seq,t,pct,750,1024]);
    }
  }
  play(52,25);
  play(6,41);
  play(6,34);
  play(6,48);
  play(10,25);
  assert.equal(a.cycles.wet,1);
  play(145,25);
  play(200,45);
  assert.equal(a.cycles.count,1);
  play(3,25);
  assert.equal(a.cycles.count,2);
  assert.equal(a.cycles.unknown,1);
  play(6,45);
  t+=0.25;
  play(10,25);
  assert.equal(a.cycles.count,2);
  assert.ok(a.force.some(p=>p.gap));
  const n=a.force.length;
  a.acceptForce([seq,t,25,750,1024]);
  assert.equal(a.force.length,n);
});

test("cyclic loading remains detectable after a sustained shift in the force floor",()=>{
  const a=new Analysis();
  let seq=0;
  const play=(count,pct)=>{
    for(let i=0;i<count;i++) {
      seq++;
      a.acceptForce([seq,seq/50,pct,750,1024]);
    }
  };
  play(260,5);
  play(320,30);
  assert.equal(a.cycles.count,0);
  for(let j=0;j<5;j++){play(16,50);play(28,30);}
  assert.equal(a.cycles.count,5);
  assert.equal(a.cycles.unknown,5);
});

test("recovery requires sustained half-return and preserves overshoot and worsening",()=>{
  const ch={initial:20};
  recoveryStep(ch,25,1,1);
  assert.equal(ch.recovered,-25);
  recoveryStep(ch,10,3,1);
  recoveryStep(ch,11,7,1);
  assert.equal(ch.half,undefined);
  recoveryStep(ch,10,8,1);
  recoveryStep(ch,-5,13,1);
  assert.equal(ch.half,7);
  assert.equal(ch.recovered,125);
  assert.equal(csvCell('a,"b"'),'"a,""b"""');
});


test("display bounds avoid magnifying idle FSR variation and retain large readings",()=>{
  const [floor, idleTop] = chartBounds([0,0.03,0.06],12,0);
  assert.equal(floor,0);
  assert.ok(idleTop>=12);
  assert.ok(chartBounds([0,0.05,40],12,0)[1]>=40);
  const [low,high] = chartBounds([-1,0,2],16,-Infinity);
  assert.ok(high-low>=16);
});

test("qualified forecasts continue above threshold without a crossing ETA",()=>{
  const points=Array.from({length:9},(_,i)=>({t:44+i*2,M:25+i/2}));
  assert.equal(forecast(points.slice(-4),"M",20,0,1,60,29).status,"Collecting trend");
  const above=forecast(points,"M",20,0,1,60,29);
  assert.equal(above.projectionSeconds,30);
  assert.equal(above.aboveThreshold,true);
  assert.equal(above.eta,undefined);
  const falling=points.map((p,i)=>({...p,M:29-i/2}));
  assert.ok(forecast(falling,"M",20,0,1,60,25).slope<0);
  assert.equal(forecast(falling,"M",20,0,1,60,25).projectionSeconds,30);
  assert.equal(forecast(points.map(p=>({...p,M:25})),"M",20,0,1,60,25).projectionSeconds,undefined);
  const below=points.map(p=>({...p,M:p.M-12}));
  assert.ok(forecast(below,"M",20,0,1,60,17).eta>0);
});

test("preview starts flat on one reading and uses a recent slope in either direction",()=>{
  const p={t:4,M:19.5};
  assert.equal(quickProjection(p,[p],"M",1,20).slope,0);
  assert.equal(quickProjection(p,[{t:2,M:19},p],"M",1,20).status,"Flat preview");
  assert.equal(quickProjection(p,[{t:2,M:17.5},p],"M",1,20).slope,60);
  assert.equal(quickProjection(p,[{t:2,M:21.5},p],"M",1,20).slope,-60);
  assert.equal(quickProjection(p,[{t:-18,M:15},p],"M",1,20).slope,0);
  const points=[{t:3,M:100},{t:5,M:1},{t:10,M:2},{t:15,M:3},{t:20,M:4},{t:24,M:3.5}];
  assert.ok(quickProjection(points.at(-1),points,"M",1,20).slope>0);
  const a=new Analysis();
  baseline(a);
  for(let t=16.5;t<76.5;t+=0.5) a.accept(reading(t,{m:2}));
  assert.equal(a.predictions.M.status,"Collecting trend");
  assert.equal(a.predictions.M.preview,undefined);
  a.accept(reading(76.5,{m:2}));
  assert.equal(a.predictions.M.preview.projectionSeconds,10);
  assert.equal(a.predictions.M.preview.fitted,2);
  assert.equal(a.predictions.M.eta,undefined);
  a.accept(reading(77,{m:25}));
  a.accept(reading(77.5,{m:26}));
  assert.equal(a.predictions.M.preview.aboveThreshold,true);
  assert.ok(a.predictions.M.preview.slope>0);
});

test("forecast stays visible through recovery transitions and loading advisories",()=>{
  const a=new Analysis();
  baseline(a);
  for(let t=16.5;t<=76.5;t+=0.5) a.accept(reading(t,{m:24,h:2.4}));
  assert.equal(a.forecastReady,true);
  assert.ok(a.predictions.M.preview);
  assert.equal(a.startRecovery(),"");
  assert.ok(a.predictions.M.preview);
  a.accept(reading(77,{m:23,h:2.3,l:-25}));
  a.accept(reading(77.5,{m:22,h:2.2,l:-25}));
  assert.ok(a.predictions.M.preview.slope<0);
  a.endRecovery();
  assert.ok(a.predictions.M.preview);
  a.accept(reading(78,{m:21,h:2.1}));
  assert.equal(a.forecastReady,true);
  assert.equal(a.predictions.M.preview.projectionSeconds,10);
  a.accept(reading(83));
  assert.equal(a.forecastReady,false);
  assert.equal(a.predictions.M,undefined);
});
