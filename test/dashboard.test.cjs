const {test}=require("node:test");
const assert=require("node:assert/strict");
const {readFileSync}=require("node:fs");
const script=readFileSync("web/index.html","utf8").match(/<script id="analytics">([\s\S]*?)<\/script>/)[1];
const {Analysis,C,forecast,trendFit,warning,recoveryStep,exposure,emptyTotal}=new Function(
  script+";return {Analysis,C,forecast,trendFit,warning,recoveryStep,exposure,emptyTotal};")();

function reading(t,{m=0,h=0,l=0,boot=1,cached=false,sat=false}={}) {
  const newest=Math.max(0,Math.floor(t/0.9)*0.9);
  const pair=[newest,newest-0.9].sort((a,b)=>Math.round(newest/0.9)%2?a-b:b-a);
  return {t,boot,excRev:0,tareRev:0,hz:2000,enabled:true,autoProbe:true,temp:[28+h,27],tempT:[t,t],
    fsr:{pct:3+l,mv:95,raw:140,t,sat:false},
    cond:[{mv:10+m,t:pair[0],sat},{mv:14,t:cached?Math.floor(t/6)*6:pair[1],sat:false}]};
}
function baseline(a) {
  for(let t=2;t<=125;t+=0.5) a.accept(reading(t));
  assert.equal(a.setBaseline(),"");
}

test("120 s baseline rejects sparse timestamps and drift, records stable individual channels",()=>{
  const stable=new Analysis(), drifting=new Analysis(), sparse=new Analysis();
  for(let t=2;t<=125;t+=0.5){
    stable.accept(reading(t));
    drifting.accept(reading(t,{m:t/22}));
    sparse.accept(reading(t,{cached:true}));
  }
  assert.ok(stable.capture().values.pairs>=60);
  assert.equal(stable.capture().values.checks.M.noise,1);
  assert.match(drifting.setBaseline(),/unstable/);
  assert.notEqual(sparse.setBaseline(),"");
  stable.setBaseline();
  stable.accept(reading(125.5,{sat:true}));
  assert.equal(stable.segment,null);
  assert.match(stable.issue,/saturation/);
});

function line({slope=0.1,end=15,outlier=false,step=false}={}) {
  return Array.from({length:91},(_,i)=>({
    t:i*2,M:end+slope*(i*2-180)+(outlier&&i===30?12:0)+(step&&i>=48?15:0)
  }));
}

test("Theil–Sen handles isolated outlier; fit rejects flat, step, sparse, or inconsistent origins",()=>{
  const f=(rows,current=rows.at(-1).M)=>forecast(rows,"M",20,1,1,180,current);
  const rising=f(line({outlier:true}));
  assert.ok(Math.abs(rising.eta-50)<1e-8);
  assert.equal(f(line({slope:0})).projectionSeconds,undefined);
  assert.equal(f(line({step:true})).eta,undefined);
  assert.equal(f(line().filter((_,i)=>i%2===0)).status,"Collecting trend");
  assert.equal(f(line(),0).eta,undefined);
  assert.equal(f(line({slope:-0.1})).status,"Qualified falling trend");
  assert.equal(f(line({end:25})).eta,undefined);
  assert.equal(f(line({end:25})).aboveThreshold,true);
  assert.equal(f(line({end:5})).status,"Crossing beyond horizon");
  assert.ok(Math.abs(trendFit(line({outlier:true}),"M",180).slope-6)<1e-8);
});

test("research warning activation and release use elapsed time and hysteresis",()=>{
  let w=warning({},20,20,0);
  w=warning(w,20,20,14.9);
  assert.equal(w.active,false);
  w=warning(w,20,20,15);
  assert.equal(w.active,true);
  w=warning(w,15,20,20);
  w=warning(w,16,20,30);
  assert.equal(w.below,null);
  w=warning(w,15,20,31);
  assert.equal(warning(w,15,20,46).active,undefined);
});

test("rest preserves accumulated dose; expired and invalid intervals do not add dose",()=>{
  const a=new Analysis();
  baseline(a);
  for(let t=125.5;t<=129;t+=0.5) a.accept(reading(t,{m:24,h:3,l:25}));
  assert.equal(a.startRecovery(),"");
  for(let t=129.5;t<=135;t+=0.5) a.accept(reading(t,{m:24,h:3,l:25}));
  const before=a.totals();
  assert.ok(before.activeD>0 && before.restD>0);
  assert.ok(Math.abs(before.activeD+before.restD-before.D)<1e-9);
  a.accept(reading(139,{m:24,h:3,l:25}));
  assert.equal(a.totals().D,before.D);
  assert.ok(a.totals().missing>0);
  const totals=emptyTotal();
  exposure(totals,{t:1,expires:1.2,M:20,H:0,L:20,rest:true},{t:1.5});
  assert.ok(Math.abs(totals.restD-0.2)<1e-9);
});

test("recovery holds half return for 15 s and preserves signed overshoot",()=>{
  const ch={initial:20};
  recoveryStep(ch,22,1,0);
  assert.ok(ch.recovered<0);
  recoveryStep(ch,10,10,0);
  recoveryStep(ch,-1,24.9,0);
  assert.ok(ch.recovered>100);
  assert.equal(ch.half,undefined);
  recoveryStep(ch,-1,25,0);
  assert.equal(ch.half,10);
});

test("trend and causal force context reset on boot or intervention",()=>{
  const a=new Analysis();
  baseline(a);
  for(let t=125.5;t<=142;t+=0.5) a.accept(reading(t,{m:8,h:0.5}));
  assert.ok(a.trend.M.length>1);
  assert.equal(a.startRecovery(),"");
  assert.equal(a.trend.M.length,0);
  a.accept(reading(2,{boot:2}));
  assert.equal(a.context.length,0);
  assert.equal(a.segment,null);
  assert.equal(C.version,"3.0-research");
});
