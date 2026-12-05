# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""One pair, one rational time and one native image per backend request."""
from fractions import Fraction
import subprocess
from typing import Protocol

import cv2 as cv
import numpy as np


class Reconstruction(Protocol):
    def reconstruct(self, left: bytes, right: bytes, alpha: Fraction) -> bytes:
        ...


class BackendError(RuntimeError):
    pass


class Yuv420:
    def __init__(self,width,height,matrix="bt470bg",full=False):
        self.w,self.h = width,height
        self.shape = (height,width)
        self.kr,self.kb = {
            "bt709":(.2126,.0722), "bt470bg":(.299,.114), "smpte170m":(.299,.114),
            "bt2020nc":(.2627,.0593)
        }.get(matrix,(.299,.114))
        self.ys,self.cs,self.offset = (255,255,0) if full else (219,224,16)

    def planes(self,frame):
        count = self.w*self.h
        data = np.frombuffer(frame,np.uint8)
        return (data[:count].reshape(self.shape),
                data[count:count*5//4].reshape((self.h//2,self.w//2)),
                data[count*5//4:].reshape((self.h//2,self.w//2)))

    def bgr(self,frame):
        y,u,v = (p.astype(np.float32) for p in self.planes(frame))
        y = (y-self.offset)/self.ys
        u,v = ((cv.resize(p,(self.w,self.h),interpolation=cv.INTER_LINEAR)-128)/self.cs for p in (u,v))
        red = y+2*(1-self.kr)*v
        blue = y+2*(1-self.kb)*u
        green = (y-self.kr*red-self.kb*blue)/(1-self.kr-self.kb)
        return np.clip(np.rint(cv.merge((blue,green,red))*255),0,255).astype(np.uint8)

    def native(self,image):
        if image.shape!=(self.h,self.w,3) or image.dtype!=np.uint8:
            raise BackendError("RIFE returned unexpected image dimensions or format")
        b,g,r = cv.split(image.astype(np.float32)/255)
        y = self.kr*r+(1-self.kr-self.kb)*g+self.kb*b
        u = (b-y)/(2*(1-self.kb))
        v = (r-y)/(2*(1-self.kr))
        chroma = [cv.resize(p,(self.w//2,self.h//2),interpolation=cv.INTER_AREA)*self.cs+128
                  for p in (u,v)]
        return b"".join(np.clip(np.rint(p),0,255).astype(np.uint8).tobytes()
                        for p in (y*self.ys+self.offset,*chroma))


class Rife:
    def __init__(self,binary,model,gpu,color,work):
        self.binary = binary.resolve(strict=True)
        self.model = model.resolve(strict=True)
        if not self.model.is_dir() or not self.model.name.startswith("rife-v4"):
            raise BackendError("Use a local RIFE v4 model with arbitrary timestep support")
        self.gpu,self.color,self.work = gpu,color,work
        self.anchors = None

    def reconstruct(self,left,right,alpha):
        if not 0<alpha<1:
            raise BackendError("Interpolation must be strictly inside the anchors")
        output = self.work/"rife-result.png"
        # Consecutive approved slots can share a pair, with a different factor.
        if self.anchors != (left,right):
            for name,frame in (("left",left),("right",right)):
                if not cv.imwrite(str(self.work/f"{name}.png"),self.color.bgr(frame),
                                  [cv.IMWRITE_PNG_COMPRESSION,1]):
                    raise BackendError("Could not stage RIFE input image")
            self.anchors = (left,right)
        output.unlink(missing_ok=True)
        try:
            result = subprocess.run([self.binary,"-0",self.work/"left.png","-1",self.work/"right.png",
                                     "-o",output,"-m",self.model,"-g",str(self.gpu),"-j","1:2:1",
                                     "-s",format(float(alpha),".17g")],cwd=self.binary.parent,
                                    stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,timeout=60)
        except (OSError,subprocess.TimeoutExpired) as error:
            raise BackendError(f"RIFE invocation failed ({type(error).__name__})") from None
        if result.returncode or not output.is_file():
            raise BackendError(f"RIFE did not produce an image (exit {result.returncode})")
        image = cv.imread(str(output),cv.IMREAD_COLOR)
        if image is None:
            raise BackendError("RIFE output is unreadable")
        return self.color.native(image)


def remap(image,x,y):
    return cv.remap(image,x,y,cv.INTER_LINEAR,borderMode=cv.BORDER_REFLECT101)


class Quality:
    """Conservative rejection cues, evaluated on the native luminance plane."""
    def __init__(self,color):
        self.color = color
        w = min(480,color.w)
        h = max(8,round(color.h*w/color.w))
        self.size = (w,h)
        self.x,self.y = np.meshgrid(np.arange(w,dtype=np.float32),np.arange(h,dtype=np.float32))
        self.flow = cv.DISOpticalFlow_create(cv.DISOPTICAL_FLOW_PRESET_FAST) if min(w,h)>=16 else None
        self.anchors = None

    def gray(self,frame):
        return cv.resize(self.color.planes(frame)[0],self.size,interpolation=cv.INTER_AREA)

    def observe(self,left,right):
        images = self.gray(left),self.gray(right)
        a,b = images
        if self.flow is None:
            forward = backward = np.zeros((*a.shape,2),np.float32)
        else:
            forward = self.flow.calc(a,b,None)
            backward = self.flow.calc(b,a,None)
        length = np.linalg.norm(forward,axis=2)
        returned = remap(backward,self.x+forward[:,:,0],self.y+forward[:,:,1])
        cycle = np.linalg.norm(forward+returned,axis=2)
        change = cv.absdiff(a,b)
        active = (change>6) | (length>1)
        quiet = (change<3) & (length<.5)
        motion = float(np.percentile(length[active],95)) if active.any() else 0.
        inconsistent = float((cycle[active]>1.1+.22*length[active]).mean()) if active.any() else 0.
        self.pair = images,forward,backward,active,quiet,motion,inconsistent
        self.anchors = (left,right)

    def check(self,original,left,right,alpha,candidate):
        if len(candidate)!=len(original):
            return "invalid_size",{}
        if candidate in (original,left,right):
            return "unchanged_or_endpoint",{}
        if self.anchors != (left,right):
            self.observe(left,right)
        images,forward,backward,active,quiet,motion,inconsistent = self.pair
        a,b = images
        c = self.gray(candidate)
        t = float(alpha)
        left_warp = remap(a,self.x-t*forward[:,:,0],self.y-t*forward[:,:,1])
        right_warp = remap(b,self.x-(1-t)*backward[:,:,0],self.y-(1-t)*backward[:,:,1])
        quiet_damage = float((cv.absdiff(c,a)[quiet]>10).mean()) if quiet.any() else 0.
        disagreement = np.minimum(cv.absdiff(c,left_warp),cv.absdiff(c,right_warp))
        outliers = float((disagreement[active]>24).mean()) if active.any() else 0.
        # Compare edge strength only in the area with potentially moving content.
        def edge(image):
            return float(np.abs(cv.Laplacian(image,cv.CV_32F))[active].mean()) if active.any() else 0.
        edge_reference = (1-t)*edge(left_warp)+t*edge(right_warp)
        detail = edge(c)/max(1.,edge_reference)
        metrics = {k: round(v,5) for k,v in dict(motion_px_p95=motion, inconsistent_flow=inconsistent,
                                                static_damage=quiet_damage, aligned_outliers=outliers,
                                                relative_edge_detail=detail).items()}
        if quiet_damage>.035 or outliers>.23:
            return "photometric_outlier",metrics
        if motion>25 or (motion>5 and inconsistent>.39):
            return "fast_or_occluded_motion",metrics
        if edge_reference>4 and detail<.55:
            return "detail_loss",metrics
        if not active.any() or cv.absdiff(c,self.gray(original)).mean()<.015:
            return "insufficient_visible_change",metrics
        return None,metrics
