import torch,numpy as np,math
from torch import nn
from torch.nn import functional as F
from torchvision.models import resnet18
class Net(nn.Module):
 def __init__(self):
  super().__init__(); self.backbone=resnet18()
  self.backbone.fc=nn.Sequential(nn.Dropout(.2),nn.Linear(512,14))
  self.backbone.layer4=nn.Sequential(self.backbone.layer4[0])
  self.register_buffer('mean',torch.tensor([.485,.456,.406])[None,:,None,None]); self.register_buffer('std',torch.tensor([.229,.224,.225])[None,:,None,None])
 def forward(self,x):return self.backbone((x-self.mean)/self.std)
def data(s):
 a=np.load(s+'.npz')
 return torch.from_numpy(a['x']).cuda().permute(0,3,1,2).float()/255,torch.from_numpy(a['y']).cuda()
def aug(x):
 n=len(x)
 def r():return torch.rand(n,device='cuda')*2-1
 a=r()*math.pi;z=1+.15*r();co=a.cos()*z;si=a.sin()*z
 theta=torch.stack([co,-si+.08*r(),r()*.09,si,co+.10*r(),r()*.09],1).view(n,2,3)
 x=F.grid_sample(x,F.affine_grid(theta,x.size(),align_corners=False),padding_mode='border',align_corners=False)
 if torch.rand(1).item()<.65:
  s=int(np.random.choice([24,32,40,48,64]));x=F.interpolate(F.interpolate(x,s,mode='area'),96,mode='bilinear',align_corners=False)
 x=x*(1+.24*r()[:,None,None,None])+(torch.rand(n,3,1,1,device='cuda')-.5)*.08
 g=x.mean(1,keepdim=True)
 x=g+(x-g)*(1+.23*r()[:,None,None,None])
 x=(x-.45)*(1+.23*r()[:,None,None,None])+.45
 if torch.rand(1).item()<.25:x=F.avg_pool2d(x,(1,5),stride=1,padding=(0,2))
 if torch.rand(1).item()<.15:
  i,j=np.random.randint(5,75,2);x[:,:,i:i+14,j:j+14]=.25
 return x.clamp(0,1)
if __name__=='__main__':
 torch.manual_seed(18);np.random.seed(18)
 old=torch.load('../train18/cls-best.pt',map_location='cpu',weights_only=True)
 print(old['classes'],flush=True)
 m=Net();m.load_state_dict(old['state'])
 m=m.cuda().to(memory_format=torch.channels_last)
 x,y=data('clean');v,w=data('val')
 opt=torch.optim.AdamW([{'params':[p for n,p in m.named_parameters() if '.fc.' not in n],'lr':.000035},{'params':m.backbone.fc.parameters(),'lr':.00009}],weight_decay=.01)
 sched=torch.optim.lr_scheduler.CosineAnnealingLR(opt,14,eta_min=.000012)
 ws=torch.bincount(y).float().rsqrt();ws/=ws.mean()
 best=-1
 for epoch in range(14):
  m.train();m.apply(lambda l: l.eval() if isinstance(l,nn.BatchNorm2d) else None)
  for ids in torch.randperm(len(x),device='cuda').split(96):
   opt.zero_grad(set_to_none=True)
   with torch.autocast('cuda',dtype=torch.bfloat16):
    loss=F.cross_entropy(m(aug(x[ids])),y[ids],weight=ws,label_smoothing=.04)
   loss.backward();opt.step()
  sched.step();m.eval()
  with torch.no_grad():
   logits=torch.cat([m(b) for b in v.split(96)])
   acc=(logits.argmax(1)==w).float().mean().item()
   print(epoch+1,loss.item(),acc,flush=True)
   if acc>best:
    best=acc;torch.save(dict(state=m.state_dict(),classes=old['classes'],val=acc,epoch=epoch+1),'clean-best.pt')
