const {test}=require("node:test");
const assert=require("node:assert/strict");
const {makeModels,summarize}=require("../tools/validate_session.cjs");

test("the fixed damping candidate has a finite asymptote and shares the origin fit",()=>{
  const points=Array.from({length:90},(_,i)=>({t:i*2,M:i*2/10}));
  const fits=makeModels(points,"M",178,17.8,{coverage:1});
  assert.equal(fits.persistence(30),17.8);
  assert.ok(Math.abs(fits.OLS(30)-20.8)<1e-9);
  assert.ok(Math.abs(fits.TheilSen(30)-20.8)<1e-9);
  assert.ok(fits.dampedOLS(30)>17.8 && fits.dampedOLS(30)<20.8);
  assert.ok(Math.abs(fits.dampedOLS(100000)-23.8)<1e-9);
  assert.equal(makeModels(points.slice(-10),"M",178,18,{coverage:1}).OLS,undefined);
});

test("same timestamp sets and continuity rules apply to all forecasts",()=>{
  const fits={persistence:()=>0,OLS:()=>23,TheilSen:()=>3,dampedOLS:()=>5};
  const origin={t:0,origin:true,value:0,epoch:1,segment:1,fits};
  const future=Array.from({length:8},(_,i)=>({
    t:2*i+2,epoch:1,segment:1,value:i>=6?21:0
  }));
  const metrics=summarize([origin,...future],"M")[15];
  assert.equal(metrics.targets,1);
  assert.equal(metrics.sharedCandidateTargets,1);
  assert.equal(metrics.sharedAllTargets,0);
  for(const model of Object.values(metrics.sharedCandidates)) assert.equal(model.matched,1);
  assert.equal(metrics.crossings.persistence.missed,1);
  assert.equal(metrics.crossings.dashboard.withheld,1);
  const gap=summarize([origin,...future.map(q=>({...q,epoch:2}))],"M")[15];
  assert.equal(gap.targets,0);
  assert.equal(gap.crossings.persistence.censored,1);
});
