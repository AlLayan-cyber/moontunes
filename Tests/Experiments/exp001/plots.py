import sys, numpy as np, pandas as pd, matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
B,O,A,Y,R = '#257de0','#f47230','#00b894','#f2a600','#ec4647'
TXT,SEC,GRID='#191919','#666666','#e6e6e6'
plt.rcParams.update({'font.size':10,'axes.edgecolor':'#bbbbbb','axes.labelcolor':TXT,'xtick.color':SEC,'ytick.color':SEC,
  'axes.grid':True,'grid.color':GRID,'grid.linewidth':0.6,'axes.spines.top':False,'axes.spines.right':False,'figure.dpi':130,
  'legend.frameon':False})
out=sys.argv[1]
d=pd.read_pickle('frames.pkl'); sw=pd.read_pickle('sweep.pkl')

# 1 bias sweep
sw['gross']=(sw.cls!='ok')&(sw.cls!='unvoiced')
clean=~sw.scenario.isin(['reverb_vibrato_a','reverb_notes_a'])&~((sw.base_hz==880)&sw.scenario.str.startswith('portamento'))
g=sw[clean].groupby('bias').agg(down=('cls',lambda s:(s=='oct_down').mean()*100),up=('cls',lambda s:s.isin(['oct_up','twelfth_up','two_oct_up','other']).mean()*100))
rv=sw[sw.scenario.isin(['reverb_vibrato_a','reverb_notes_a'])].groupby('bias').gross.mean()*100
fig,ax=plt.subplots(figsize=(7.5,3.6))
ax.axvspan(0.025,0.2,color='#e8f1fc',zorder=0)
ax.text(0.1125,max(g.down.max(),rv.max())*0.97,'безошибочное окно\n(чистые сигналы)',ha='center',va='top',color=SEC,fontsize=9)
ax.plot(g.index,g.down,color=B,lw=2,marker='o',ms=4,label='октава вниз (выбран 2T)')
ax.plot(g.index,g.up,color=O,lw=2,marker='o',ms=4,label='вверх: октава/дуодецима (T/2, T/3)')
ax.plot(rv.index,rv.values,color=A,lw=2,marker='o',ms=4,label='все грубые ошибки, сигналы с реверберацией')
ax.axvline(0.15,color=SEC,lw=1,ls='--'); ax.text(0.152,1,'сейчас 0.15',color=SEC,fontsize=9)
ax.set_xlabel('longerLagBias'); ax.set_ylabel('кадров с грубой ошибкой, %'); ax.legend(loc='upper right',fontsize=8.5)
ax.set_title('Грубые ошибки F0 в зависимости от longerLagBias',loc='left',color=TXT,fontsize=11)
fig.tight_layout(); fig.savefig(f'{out}/01_bias_sweep.png'); plt.close(fig)

# 2 traces
cases=[('weak_h1',146.8,0.0,'Слабая 1-я гармоника, 147 Гц — bias 0: октава вниз'),
       ('weak_h1',146.8,0.15,'Слабая 1-я гармоника, 147 Гц — bias 0.15 (сейчас): верно'),
       ('dominant_h3',196.0,0.3,'Доминирует 3-я гармоника, 196 Гц — bias 0.3: дуодецима вверх'),
       ('reverb_notes_a',880.0,0.15,'Реверберация, квинта вверх, 880 Гц: «общий бас» −19 пт'),
       ('portamento_octave',880.0,0.15,'Глиссандо 880→1760 Гц: выше maxF0 = 1400 Гц'),
       ('vibrato_normal',261.6,0.15,'Вибрато ±60 центов, 262 Гц: верно')]
fig,axs=plt.subplots(3,2,figsize=(10,8.2),sharex=True)
for ax,(sc,b,bias,title) in zip(axs.flat,cases):
    x=d[(d.scenario==sc)&(d.base_hz==b)&(d.bias==bias)&(d.maxc==5)]
    ax.plot(x.t,x.true_midi,color='#9a9a9a',lw=3,label='истинная F0')
    ax.plot(x.t,x.det_midi,color=B,lw=1.6,label='определённая')
    ax.set_title(title,loc='left',fontsize=9,color=TXT); ax.set_ylabel('MIDI')
    ax.ticklabel_format(axis='y',useOffset=False,style='plain')
    lo=min(x.true_midi.min(),x.det_midi.min()); hi=max(x.true_midi.max(),x.det_midi.max())
    if hi-lo<2: ax.set_ylim(lo-1,hi+1)
for ax in axs[-1]: ax.set_xlabel('время, с')
axs[0,0].legend(fontsize=8,loc='lower left')
fig.tight_layout(); fig.savefig(f'{out}/02_traces.png'); plt.close(fig)

# 3 heatmap gross% at 0.15
c=d[(d.bias==0.15)&(d.maxc==5)].copy(); c['gross']=(c.cls!='ok')&(c.cls!='unvoiced')
h=c.pivot_table(index='scenario',columns='base_hz',values='gross',aggfunc='mean')*100
order=['normal','weak_h1','dominant_h2','dominant_h3','missing_h1','balance_change','vowel_a','vowel_i','vowel_u',
       'vibrato_normal','vibrato_weak_h1','portamento_octave','portamento_vowel_a','register_change',
       'jitter_shimmer','breathy_weak_h1','reverb_vibrato_a','reverb_notes_a']
h=h.loc[order]
fig,ax=plt.subplots(figsize=(8,6.2))
im=ax.imshow(h.values,cmap=matplotlib.colors.LinearSegmentedColormap.from_list('b',['#ffffff','#9cc4f0','#257de0','#0b3d78']),vmin=0,vmax=60,aspect='auto')
ax.set_xticks(range(len(h.columns))); ax.set_xticklabels([f'{v:.0f}' for v in h.columns]); ax.set_yticks(range(len(h.index))); ax.set_yticklabels(h.index,fontsize=8.5)
for i in range(h.shape[0]):
    for j in range(h.shape[1]):
        v=h.values[i,j]; ax.text(j,i,('0' if v==0 else f'{v:.0f}'),ha='center',va='center',fontsize=7.5,color=('white' if v>30 else TXT))
ax.set_xlabel('базовая F0, Гц'); ax.grid(False)
ax.set_title('Грубые ошибки (> 50 центов), % кадров — текущие настройки',loc='left',fontsize=11,color=TXT)
fig.colorbar(im,ax=ax,fraction=0.03,label='%')
fig.tight_layout(); fig.savefig(f'{out}/03_gross_heatmap.png'); plt.close(fig)

# 4 error distribution
ok=c[c.cls=='ok']
fig,axs=plt.subplots(1,2,figsize=(10,3.4))
for ax,grp,col,ttl in [(axs[0],~ok.scenario.isin(['reverb_vibrato_a','reverb_notes_a','jitter_shimmer','breathy_weak_h1']),B,'Чистые и движущиеся сигналы'),
                      (axs[1],ok.scenario.isin(['reverb_vibrato_a','reverb_notes_a','jitter_shimmer','breathy_weak_h1']),O,'Дрожание, придых, реверберация')]:
    e=ok[grp].err_c
    ax.hist(e,bins=np.linspace(-50,50,101),color=col,edgecolor='white',linewidth=0.3)
    ax.set_title(f'{ttl}\nмедиана |ошибки| {e.abs().median():.1f} ц, 95% < {e.abs().quantile(.95):.1f} ц',loc='left',fontsize=9,color=TXT)
    ax.set_xlabel('ошибка F0, центы (кадры без грубых ошибок)'); ax.set_ylabel('кадров')
fig.tight_layout(); fig.savefig(f'{out}/04_error_hist.png'); plt.close(fig)

# 5 confidence
cf=pd.read_pickle('conf.pkl')
fig,ax=plt.subplots(figsize=(7.5,3.2))
bins=np.linspace(0.5,1,51)
ax.hist(cf[~cf.gross].conf,bins=bins,color=B,alpha=0.85,density=True,label='верная F0')
ax.hist(cf[cf.gross].conf,bins=bins,color=O,alpha=0.75,density=True,label='грубая ошибка')
ax.set_xlabel('текущий confidence = 1 − CMNDF'); ax.set_ylabel('плотность'); ax.legend(fontsize=8.5,loc='upper left')
ax.set_title('Confidence почти не отличает ошибки: 70 % ошибок имеют confidence > 0.9',loc='left',fontsize=10,color=TXT)
fig.tight_layout(); fig.savefig(f'{out}/05_confidence.png'); plt.close(fig)
print('ok')
