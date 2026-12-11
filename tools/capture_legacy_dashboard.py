"""Reproduce illustrative screenshots with the archived v2.5 HTML.
Usage: python tools/capture_legacy_dashboard.py --html web/index.html --out docs/images/dashboard
Requires playwright and Chromium (playwright install chromium or --browser /usr/bin/chromium).
No production code is changed. Actual Analysis and render functions are used with synthetic inputs.
This fixture is not a physical model or evidence of clinical performance.
"""
import argparse
from pathlib import Path
from playwright.sync_api import sync_playwright

DRIVER = r'''() => {
  info={name:"Synthetic archive fixture",transport:"mock",simulated:"all sensors · deterministic archive fixture · v2.5"};
  a.source=info; online=true;
  const clip=(x,lo,hi)=>Math.max(lo,Math.min(hi,x));
  const signal=t=>{
    let ramp=clip((t-65)/85,0,1), m=23*ramp, h=3.2*ramp;
    if(t>=200){m=23*Math.exp(-(t-200)/34); h=3.2*Math.exp(-(t-200)/48);}
    const cyclic=(t>=35&&t<55)||(t>=160&&t<185);
    const force=cyclic?48*Math.max(0,Math.sin(2*Math.PI*(t-35)))**2: t>=185&&t<200?37:0;
    return {m,h,force};
  };
  let seq=0, cached=[{mv:2,t:1,sat:false},{mv:3,t:1,sat:false}];
  window.advanceFixture = end=>{
    for(;seq<Math.round(end*50);){
      seq++; const t=seq/50; if(t<1)continue;
      const {m,h,force}=signal(t), pct=2+force+0.16*Math.sin(t*2.9), mv=pct/100*3100;
      a.acceptForce([seq,t,pct,mv,Math.round(mv/3300*4095)]);
      if(seq%50===0){const i=Math.floor(t)%2; cached[i]={mv:(i?3:2+m)+0.10*Math.sin(t*0.7+i),t,sat:false};}
      if(seq%25!==0)continue;
      a.accept({t,boot:1,connection:1,excRev:1,tareRev:0,hz:2000,enabled:true,autoProbe:true,
        temp:[28+h+0.009*Math.sin(t),27+0.009*Math.sin(t+1)],tempT:[t,t],
        fsr:{pct,mv,raw:Math.round(mv/3300*4095),t,sat:false},cond:cached.map(x=>({...x}))});
      if(t===20){const r=a.setBaseline();if(r)throw Error(r);}
      if(t===200){const r=a.startRecovery();if(r)throw Error(r);}
      if(t===295)a.endRecovery();
    }
    render(); return {t:a.last.t,severity:$("severity").textContent,outlook:$("outlook").textContent,cycles:a.cycles,total:a.totals(),recovery:a.segment?.recovery};
  };
}'''

def main():
    p=argparse.ArgumentParser(); p.add_argument('--html',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--browser'); args=p.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    html=args.html.read_text(encoding='utf-8')
    marker='render();\npoll();'; assert marker in html,'Expected archived v2.5 HTML'
    html=html.replace(marker,'render();\n/* polling disabled in isolated capture harness */',1)
    with sync_playwright() as pw:
        browser=pw.chromium.launch(executable_path=args.browser,headless=True,args=['--no-sandbox'])
        page=browser.new_page(viewport={'width':1320,'height':1000},device_scale_factor=2)
        page.set_content(html); page.evaluate(DRIVER)
        for t,name,selector in [(120,'01-forecast-simulated.png',None),(195,'02-combined-exposure-simulated.png',None),(275,'03-recovery-simulated.png',None)]:
            print(page.evaluate('(t)=>advanceFixture(t)',t)); page.screenshot(path=str(args.out/name),full_page=True,animations='disabled')
        browser.close()
if __name__=='__main__': main()
