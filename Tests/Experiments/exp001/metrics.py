import sys, numpy as np, pandas as pd
df = pd.read_csv(sys.argv[1])
dur = 1.6
m = (df.t >= 0.05) & (df.t <= dur - 0.05)
m &= ~((df.scenario == 'register_change') & ((df.t - 0.8).abs() < 0.03))
df = df[m].copy()
df['true_midi'] = 69 + 12*np.log2(df.true_hz/440)
df['err_c'] = (df.det_midi - df.true_midi) * 100
def cls(e):
    if np.isnan(e): return 'unvoiced'
    a = abs(e)
    if a <= 50: return 'ok'
    if 1100 <= e <= 1300: return 'oct_up'
    if -1300 <= e <= -1100: return 'oct_down'
    if 1800 <= e <= 2000: return 'twelfth_up'
    if 2300 <= e <= 2500: return 'two_oct_up'
    return 'other'
df['cls'] = df.err_c.map(cls)
df.to_pickle(sys.argv[2])
def agg(g):
    n = len(g); ok = g[g.cls=='ok']
    return pd.Series({
        'frames': n,
        'voiced_%': 100*(g.voiced==1).mean(),
        'gross_%': 100*((g.cls!='ok')&(g.cls!='unvoiced')).mean(),
        'oct_up_%': 100*(g.cls=='oct_up').mean(),
        'oct_down_%': 100*(g.cls=='oct_down').mean(),
        'other_gross_%': 100*g.cls.isin(['twelfth_up','two_oct_up','other']).mean(),
        'med_abs_c': ok.err_c.abs().median() if len(ok) else np.nan,
        'p95_abs_c': ok.err_c.abs().quantile(.95) if len(ok) else np.nan,
        'true_kept_%': 100*(g.true_idx>=0).mean(),
        'chose_wrong_while_kept_%': 100*((g.true_idx>=0)&(g.chosen!=g.true_idx)).mean(),
        'dropped_any_%': 100*(g.dropped>0).mean(),
    })
summ = df.groupby(['bias','maxc','group','scenario','base_hz']).apply(agg).reset_index()
summ.to_csv(sys.argv[3], index=False)
print(df.groupby(['bias','maxc']).apply(agg).round(2).to_string())
