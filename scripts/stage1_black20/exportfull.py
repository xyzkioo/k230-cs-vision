import torch,numpy as np,sys,random
from pathlib import Path
from PIL import Image
from ultralytics import YOLO
sys.path.insert(0,'../../experiments/yolov8_p3')
sys.path.insert(0,'../../k230_chess_vision_v2_handoff/models_export')
import compile_rect,convert_both_to_kmodel
torch.set_num_threads(3)
def export(m,s,name):
 m.eval()
 with torch.no_grad():m(torch.zeros(s))
 torch.onnx.export(m,torch.zeros(s),name,opset_version=13,dynamo=False,input_names=['images'],output_names=['output0'])
if sys.argv[1]=='det':
 m=YOLO('black20/weights/best.pt').model.float().eval().fuse()
 m.model[-1].export=True;m.model[-1].format='onnx';m.model[-1].dynamic=False
 export(m,(1,3,256,448),'det20.onnx')
 d=Path('cal19');d.mkdir(exist_ok=True)
 for p in random.Random(18).sample(sorted(Path('mix/images/train').glob('*.jpg')),40):(d/p.name).write_bytes(p.read_bytes())
 compile_rect.compile_model(Path('det20.onnx'),d)
