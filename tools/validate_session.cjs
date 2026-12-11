const {readFileSync}=require("node:fs");
const script=readFileSync("web/index.html","utf8").match(/<script id="analytics">([\s\S]*?)<\/script>/)[1];
const {Analysis,C,fitTrend,trendFit}=new Function(script+
  ";return {Analysis,C,fitTrend,trendFit};")();

const horizons=[15,30,60,120], interval=15, tolerance=2, dampingSeconds=60;
const candidates=["persistence","OLS","TheilSen","dampedOLS"];
const models=[...candidates,"dashboard"];
const limits={M:C.wet,H:C.heat};

function makeModels(points,key,available,value,prediction) {
  const output={persistence:()=>value};
  const span=points.length ? points.at(-1).t-points[0].t : 0;
  if (points.length>=C.minPoints && span>=C.minSpan && prediction?.coverage>=C.coverage) {
    const rows=key==="H"?points.filter((_,i)=>i%4===0):points;
    const fit=fitTrend(rows,key,available), robust=trendFit(rows,key,available);
    output.OLS=h=>fit.fitted+fit.slope*h/60;
    output.TheilSen=h=>robust.fitted+robust.slope*h/60;
    output.dampedOLS=h=>fit.fitted+fit.slope*dampingSeconds*(-Math.expm1(-h/dampingSeconds))/60;
  }
  if (prediction?.projectionSeconds!=null) {
    const lag=available-prediction.at;
    output.dashboard=h=>h+lag<=prediction.projectionSeconds ?
      prediction.fitted+prediction.slope*(h+lag)/60 : null;
  }
  return output;
}

function collect(source) {
  const a=new Analysis(), series={M:[],H:[]}, audit=[];
  const previous={M:[],H:[]}, lastOrigin={M:-Infinity,H:-Infinity};
  const events=(source.events??[]).filter(event=>event.kind.startsWith("recovery"));
  const fastRows=source.fast??[];
  const baselineTimes=[];
  let fast=0, marker=0, epoch=0, rejectedBaselines=0;
  for (const row of source.rows) {
    while (fast<fastRows.length && fastRows[fast][1]<=row.t) a.acceptForce(fastRows[fast++]);
    while (marker<events.length && events[marker].t<=row.t) {
      a.clearTrend();
      epoch++;
      marker++;
    }
    a.accept(row);
    const latest=a.rows.at(-1);
    if (latest.gap || !latest.baseline || latest.reason) epoch++;
    const hasBaseline=latest.baseline && !latest.reason;
    const record={t:row.t,covered:row.cond[0].mv,reference:row.cond[1].mv,
      M:hasBaseline?latest.M:null,H:hasBaseline?latest.H:null,reason:latest.reason};
    for (const key of Object.keys(series)) {
      const times=key==="M"?row.cond.map(q=>q.t):row.tempT;
      if (!hasBaseline || !times.every((t,i)=>t>(previous[key][i]??0))) continue;
      if (key==="M" && Math.max(...times)!==a.pair?.newest) continue;
      previous[key]=times;
      const prediction=a.predictions[key];
      const value=latest[key], acquired=Math.max(...times);
      const currentPrediction=prediction?.at==null || prediction.at===acquired ? prediction : null;
      const origin=row.t-lastOrigin[key]>=interval;
      if (origin) lastOrigin[key]=row.t;
      const fits=origin?makeModels(a.trend[key],key,row.t,value,currentPrediction):null;
      const point={t:row.t,acquired,value,epoch,segment:latest.baseline.id,origin,fits,
        eta:currentPrediction?.eta==null?null:currentPrediction.eta-(row.t-currentPrediction.at)};
      if (source.recorded) record[key+"Gate"]={
        status:currentPrediction?.status??"no current fit",
        reasons:currentPrediction?.reasons??[],
        span:currentPrediction?.span??(a.trend[key].length>=2?a.trend[key].at(-1).t-a.trend[key][0].t:0),
        points:currentPrediction?.points??a.trend[key].length,
        projected:!!fits?.dashboard||currentPrediction?.projectionSeconds!=null,origin,
        diagnostics:currentPrediction?.diagnostics
      };
      series[key].push(point);
    }
    if (source.recorded) audit.push(record);
    if (row.annotation==="baseline" || source.recorded&&!a.segment&&a.capture().values) {
      if(a.setBaseline()) rejectedBaselines++;
      else baselineTimes.push(row.t);
      epoch++;
    }
    if (row.annotation==="recovery start") {
      a.startRecovery();
      epoch++;
    }
    if (row.annotation==="recovery end") {
      a.endRecovery();
      epoch++;
    }
  }

  const pulses=[...Array.from({length:20},(_,i)=>165.25+i),...Array.from({length:55},(_,i)=>400.25+i)];
  const observed=a.events.map(e=>e.t), errors=[];
  for (const t of pulses) {
    const i=observed.findIndex(p=>Math.abs(p-t)<=0.15);
    if(i>=0) errors.push(Math.abs(observed.splice(i,1)[0]-t));
  }
  const cycleCheck=source.assessCycles?{groundTruth:pulses.length,count:a.cycles.count,wet:a.cycles.wet,
    unknown:a.cycles.unknown,missed:pulses.length-errors.length,unmatched:observed.length,
    matched:errors.length,timingTolerance:0.15,
    meanAbsolutePeakTimeError:errors.length?errors.reduce((sum,x)=>sum+x,0)/errors.length:null}:null;
  return {series,baselineTimes,rejectedBaselines,cycleCheck,audit};
}

const scores=()=>({issued:0,matched:0,absolute:0,squared:0});
const crossingScores=()=>({confirmed:0,missed:0,false:0,noEvent:0,censored:0,withheld:0,absolute:0});
const mapModels=(names,fn)=>Object.fromEntries(names.map(name=>[name,fn()]));
const ratio=(a,b)=>b?a/b:null;

function score(stats, forecast, target) {
  if (forecast==null) return;
  stats.issued++;
  if (!target) return;
  stats.matched++;
  stats.absolute+=Math.abs(forecast-target.value);
  stats.squared+=(forecast-target.value)**2;
}

function etaAt(model,p,h,limit) {
  if (model==="dashboard") return p.eta>0 && p.eta<=h?p.eta:null;
  const f=p.fits[model];
  if (!f || f(0)>=limit || f(h)<limit) return null;
  let lo=0, hi=h;
  for (let i=0;i<24;i++) {
    const m=(lo+hi)/2;
    if (f(m)>=limit) hi=m;
    else lo=m;
  }
  return hi;
}

function scoreCrossing(s,eta,actual,observedThroughHorizon,available) {
  if (!available) s.withheld++;
  if (actual!=null) {
    if (eta==null) s.missed++;
    else { s.confirmed++; s.absolute+=Math.abs(eta-actual); }
  } else if (!observedThroughHorizon) s.censored++;
  else if (eta!=null) s.false++;
  else s.noEvent++;
}

function summarize(rows,key) {
  const byHorizon=Object.fromEntries(horizons.map(h=>[h,{
    origins:0, targets:0, sharedCandidateTargets:0, sharedAllTargets:0,
    models:mapModels(models,scores),sharedCandidates:mapModels(candidates,scores),sharedAll:mapModels(models,scores),
    crossings:mapModels(models,crossingScores),
    sharedCandidateCrossings:mapModels(candidates,crossingScores),
    sharedAllCrossings:mapModels(models,crossingScores)
  }]));
  for (let i=0;i<rows.length;i++) {
    const p=rows[i];
    if (!p.origin) continue;
    const future=[], maxGap=key==="M"?4:1.6;
    let previous=p;
    for (let j=i+1;j<rows.length;j++) {
      const q=rows[j];
      if (q.epoch!==p.epoch || q.segment!==p.segment || q.t-previous.t>maxGap ||
          q.t>p.t+horizons.at(-1)+tolerance) break;
      future.push(q);
      previous=q;
    }
    for (const h of horizons) {
      const m=byHorizon[h], target=future.find(q=>q.t>=p.t+h && q.t<=p.t+h+tolerance);
      const values=models.map(model=>p.fits[model]?.(h)??null);
      const common=candidates.every((_,index)=>values[index]!=null);
      const all=values.every(value=>value!=null);
      m.origins++;
      if (target) {
        m.targets++;
        if (common) m.sharedCandidateTargets++;
        if (all) m.sharedAllTargets++;
      }
      for (const [index,model] of models.entries()) {
        score(m.models[model],values[index],target);
        if (common && model!=="dashboard") score(m.sharedCandidates[model],values[index],target);
        if (all) score(m.sharedAll[model],values[index],target);
      }
      if (p.value>=limits[key]) continue;
      const event=future.find(q=>q.t<=p.t+h && q.value>=limits[key]);
      // A first above-limit sample just after the horizon leaves the crossing
      // interval straddling its boundary, so its label remains censored.
      const observable=!!target && (target.t===p.t+h || target.value<limits[key]);
      for (const [index,model] of models.entries()) {
        const eta=etaAt(model,p,h,limits[key]), actual=event?event.t-p.t:null;
        scoreCrossing(m.crossings[model],eta,actual,observable,values[index]!=null);
        if (common && model!=="dashboard") scoreCrossing(m.sharedCandidateCrossings[model],eta,actual,observable,true);
        if (all) scoreCrossing(m.sharedAllCrossings[model],eta,actual,observable,true);
      }
    }
  }
  for (const m of Object.values(byHorizon)) {
    for (const group of [m.models,m.sharedCandidates,m.sharedAll]) {
      for (const s of Object.values(group)) {
        s.MAE=ratio(s.absolute,s.matched);
        s.RMSE=s.matched?Math.sqrt(s.squared/s.matched):null;
        s.originCoverage=ratio(s.issued,m.origins);
        s.targetCoverage=ratio(s.matched,m.targets);
        delete s.absolute;
        delete s.squared;
      }
    }
    for (const group of [m.crossings,m.sharedCandidateCrossings,m.sharedAllCrossings]) {
      for (const s of Object.values(group)) {
        s.ETA_MAE=ratio(s.absolute,s.confirmed);
        delete s.absolute;
      }
    }
  }
  return byHorizon;
}

function rejectionBreakdown(audit,key) {
  const byStatus={}, byGate={};
  const rows=audit.map(r=>r[key+"Gate"]).filter(Boolean);
  for (const row of rows) {
    byStatus[row.status]=(byStatus[row.status]??0)+1;
    for (const reason of row.reasons) byGate[reason]=(byGate[reason]??0)+1;
  }
  return {independentObservations:rows.length,projected:rows.filter(r=>r.projected).length,
    primaryStatus:byStatus,overlappingGates:byGate};
}

if (require.main===module) {
  const sources=JSON.parse(readFileSync(0,"utf8"));
  const sessions=sources.map(source=>{
    const {series,baselineTimes,rejectedBaselines,cycleCheck,audit}=collect(source);
    return {source:source.name,inputRows:source.rows.length,flaggedRecordedRows:source.rows.filter(p=>p.recordedGap).length,
      fittedBaselines:baselineTimes.length,rejectedBaselines,baselineTimes,cycleCheck,
      channels:Object.fromEntries(Object.entries(series).map(([key,rows])=>[key,summarize(rows,key)])),
      ...(source.recorded?{rejections:{M:rejectionBreakdown(audit,"M"),H:rejectionBreakdown(audit,"H")},audit}:{})};
  });
  console.log(JSON.stringify({analytics:C.version,protocol:2,interval,tolerance,horizons,dampingSeconds,sessions}));
}

module.exports={makeModels,collect,summarize,scoreCrossing};
