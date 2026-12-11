"""Plot original v2.0 CSV without altering measurements or imputing missing data."""
import argparse,json
from pathlib import Path
import pandas as pd
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

def main():
 p=argparse.ArgumentParser(); p.add_argument('--csv',type=Path,default=Path('data/bench/session-v2.0.csv')); p.add_argument('--out',type=Path,default=Path('docs/images/results')); a=p.parse_args(); a.out.mkdir(parents=True,exist_ok=True)
 d=pd.read_csv(a.csv); s=d[d.kind=='sample'].copy().sort_values('device_time_s'); base=d[d.kind=='baseline'].iloc[0]; t0=base.device_time_s; s['minutes']=(s.device_time_s-t0)/60; s=s[s.minutes>=0].copy(); gap=s.gap.astype(str).str.lower().eq('true')|s.device_time_s.diff().gt(1.6)
 for key in ['covered_mv','reference_mv','moisture_delta_mv','heat_delta_c','loading_delta_pp','exposure_index_s']: s.loc[gap,key]=np.nan
 start=d[d.kind=='recovery start'].iloc[0].device_time_s; end=d[d.kind=='recovery end'].iloc[0].device_time_s
 plt.rcParams.update({'font.family':'DejaVu Sans','font.size':10,'axes.spines.top':False,'axes.spines.right':False,'axes.labelcolor':'#334155','axes.titleweight':'bold','xtick.color':'#475569','ytick.color':'#475569','figure.facecolor':'white','axes.facecolor':'white'})
 fig,ax=plt.subplots(5,1,figsize=(12,9),sharex=True,layout='constrained'); x=s.minutes
 fig.suptitle('Recorded prototype session | USB bench trial',fontsize=18,fontweight='bold',x=.07,ha='left')
 def line(i,k,label,color,**kw): ax[i].plot(x,s[k],label=label,color=color,lw=1.35,**kw)
 line(0,'covered_mv','Covered','#087b79');line(0,'reference_mv','Reference','#7556a4',ls='--');ax[0].set_ylabel('Envelope (mV)');ax[0].legend(loc='upper right',frameon=False,ncol=2)
 line(1,'moisture_delta_mv','Localized','#087b79');ax[1].axhline(20,ls='--',color='#a15e25',lw=1,label='±20 mV candidate limits');ax[1].axhline(-20,ls='--',color='#a15e25',lw=1);ax[1].set_ylabel('Moisture proxy\nchange (mV)');ax[1].legend(loc='upper right',frameon=False)
 line(2,'heat_delta_c','Differential heat','#ad522d');ax[2].axhline(2,ls='--',color='#a15e25',lw=1,label='+2 °C candidate limit');ax[2].set_ylabel('Heat change\n(°C)');ax[2].legend(loc='upper right',frameon=False)
 line(3,'loading_delta_pp','FSR change','#235a9b');ax[3].axhline(20,ls='--',color='#a15e25',lw=1,label='+20 pp candidate limit');ax[3].set_ylabel('Loading change\n(pp)');ax[3].legend(loc='upper right',frameon=False)
 line(4,'exposure_index_s','Archived index','#7556a4');ax[4].set_ylabel('Wet-loading\nindex (index·s)');ax[4].set_xlabel('Minutes since baseline capture');ax[4].set_ylim(bottom=0)
 for a1 in ax:
  a1.axvspan((start-t0)/60,(end-t0)/60,color='#dbece9',alpha=.65,zorder=0);a1.grid(axis='y',alpha=.19);a1.set_xlim(0,x.max());
 ax[0].text((start-t0)/60+.1,ax[0].get_ylim()[1]*.87,'Marked recovery',color='#285c56',fontsize=9)
 fig.text(.99,.002,'Original v2.0 export; uncalibrated signals; not clinical validation. Exposure paused during marked recovery.',ha='right',fontsize=8,color='#475569')
 fig.savefig(a.out/'recorded-bench-session.png',dpi=200,bbox_inches='tight');fig.savefig(a.out/'recorded-bench-session.svg',bbox_inches='tight');plt.close(fig)
 raw=d[(d.kind=='sample') & d.device_time_s.between(start,end)].copy(); raw['elapsed']=raw.device_time_s-start; ev=json.loads(d[d.kind=='recovery end'].iloc[0].recovery)['channels']['H']; raw['remaining']=raw.heat_delta_c/ev['initial']*100
 raw.loc[raw.gap.astype(str).str.lower().eq('true')|raw.device_time_s.diff().gt(1.6),'remaining']=np.nan
 fig,ax=plt.subplots(figsize=(9,4.6),layout='constrained');ax.plot(raw.elapsed,raw.remaining,color='#ad522d',lw=2,label='Thermal excess remaining');ax.axhline(50,color='#64748b',ls='--',lw=1);ax.axvline(ev['half'],color='#64748b',ls=':',lw=1.2);ax.scatter([ev['half']],[50],color='#ad522d',zorder=3);ax.text(ev['half']+3,53,f'Observed half-return: {ev["half"]:.1f} s',fontsize=10);ax.set(xlabel='Seconds since operator marked recovery',ylabel='Initial thermal excess remaining (%)',title='Recorded thermal recovery | USB bench trial');ax.grid(axis='y',alpha=.2);ax.set_ylim(0,110);ax.text(.99,.96,f'{ev["recovered"]:.1f}% recovered at episode end',ha='right',va='top',transform=ax.transAxes,color='#334155');fig.savefig(a.out/'recorded-thermal-recovery.png',dpi=200,bbox_inches='tight');fig.savefig(a.out/'recorded-thermal-recovery.svg',bbox_inches='tight');plt.close(fig)
if __name__=='__main__':main()
