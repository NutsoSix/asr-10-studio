"""Where everything in the pictures sits (1344 x 824 units). Used by frame.py and written out as Source/Layout.h."""
W,H=1344,824
KNOBS=[ # id, cx, cy, radius
 ('cut1',88,194,16),('env1',140,194,16),('mod1',192,194,16),('cut2',88,262,16),('env2',140,262,16),('mod2',192,262,16),
 ('tindex',254,194,16),('range',306,194,16),('wmod',358,194,16),('thresh',136,392,15),('monitor',136,456,15),
 ('fx1',990,204,16),('fx2',1040,204,16),('fx3',1090,204,16),('fx4',1140,204,16),('fx5',990,265,16),('fx6',1040,265,16),('fx7',1090,265,16),('fx8',1140,265,16),
 ('volume',1258,204,16),('slow',1258,265,16)]
SLIDERS=[ # id, x, y top, y bottom
 ('fA',180,392,470),('fD',202,392,470),('fR',224,392,470),('aA',254,392,470),('aD',276,392,470),('aS',298,392,470),('aR',320,392,470)]
PANELS=[(56,130,392,334),(56,346,392,508),(952,130,1288,306),(952,318,1288,508)]
TABS=[('Voice & Dual-Mode Filters / Transwave',60,124,300),('Sampling & Envelopes',60,340,190),('Effects Routing',956,124,160),('File Manager',956,312,140)]
SCREEN=(418,136,926,496)
DISKETTE=(962,396,1132,510); LIST=(1144,334,1278,500); METERS=[(1192,152,1206,276),(1210,152,1224,276),(72,372,84,488),(88,372,100,488)]
def header():
    o=['// Made by Tools/frame.py - do not edit.','#pragma once','namespace lay','{','struct Knob { const char* id; float x, y, r; };','struct Sld { const char* id; float x, y0, y1; };','struct Box { float x0, y0, x1, y1; };']
    o.append('inline const Knob knobs[] = {'+', '.join('{ "%s", %d, %d, %d }'%k for k in KNOBS)+' };'); o.append('inline const Sld sliders[] = {'+', '.join('{ "%s", %d, %d, %d }'%k for k in SLIDERS)+' };')
    for n,b in(('screen',SCREEN),('diskette',DISKETTE),('list',LIST)): o.append('inline const Box %s { %d, %d, %d, %d };'%((n,)+b))
    o.append('inline const Box meters[] = {'+', '.join('{ %d, %d, %d, %d }'%m for m in METERS)+' };'); o.append('constexpr float width = %d, height = %d;'%(W,H)); return o
