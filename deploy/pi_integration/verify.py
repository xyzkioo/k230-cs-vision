from pathlib import Path
import sys,statistics,re,collections
sys.path.insert(0,'../../k230_chess_vision_v2_handoff/k230_chess_vision/integration')
from monitor import Parser
def parse(b):
 p=Parser()
 f=p.feed(b)
 assert not p.buf and not p.stats['crc_errors'] and not p.stats['invalid_header']
 assert all(a['protocol']=='AA56' and a['unit']=='PX' and len(a['targets'])==min(32,a['detected']) for a in f)
 return f
frames=parse(Path('board-test.bin').read_bytes())
assert [(x['detected'],len(x['targets'])) for x in frames]==[(0,0),(1,1),(32,32),(33,32)]
print('board test 0,1,32,33->32 ok')
frames=parse(Path('box32.bin').read_bytes())
assert len(frames)==24
for i in (0,12):
 print('KPU replay image',1+i//12,'counts',collections.Counter(x['detected'] for x in frames[i:i+12]),'classes',collections.Counter(t['cls'] for x in frames[i:i+12] for t in x['targets']))
for name in ['baseline32','final']:
 log=Path(name+'.log').read_text()
 packets=b''.join(bytes.fromhex(x) for x in re.findall(r'\[AA56-TX\] ([0-9A-F]+)',log))
 Path(name+'.bin').write_bytes(packets)
 frames=parse(packets)
 assert frames[0]['first'] and [x['seq'] for x in frames]==[0,100,250]
 print(name,'TX trace',[(x['seq'],x['detected']) for x in frames])
 stats=re.findall(r'\[Vision\] FPS=([.0-9]+) .*?AvgInfer=([.0-9]+).*?UART_TX=(\d+)',log)
 print(len(stats),'windows; means FPS, infer_ms, TX_count',[round(statistics.mean(map(float,col)),2) for col in zip(*stats)])
