from ultralytics import YOLO
from pathlib import Path
if __name__=='__main__':
 m=YOLO('../../k230_chess_vision_v2_handoff/models_export/det_yolov8n_2cls_384.pt')
 m.train(data=str(Path('mix/data.yaml').resolve()),project=str(Path.cwd()),name='black20',epochs=32,imgsz=448,batch=24,device=0,workers=3,amp=True,cache='ram',optimizer='AdamW',lr0=.0008,lrf=.05,warmup_epochs=2,patience=16,cos_lr=True,fliplr=0,flipud=0,mosaic=.7,close_mosaic=10,scale=.35,perspective=.00025,degrees=15,hsv_h=.015,hsv_s=.7,hsv_v=.4,plots=False,seed=18,save_period=-1)
