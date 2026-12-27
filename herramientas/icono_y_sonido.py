import numpy as np, wave
from PIL import Image, ImageDraw
def ic(n):
    k=4 if n>=64 else 8; N=n*k; im=Image.new('RGBA',(N,N),(0,0,0,0)); d=ImageDraw.Draw(im)
    g=Image.new('RGBA',(1,N)); [g.putpixel((0,y),tuple(int(p+(q-p)*y/N) for p,q in zip((251,146,74),(249,115,22)))+(255,)) for y in range(N)]
    mk=Image.new('L',(N,N),0); ImageDraw.Draw(mk).rounded_rectangle([0,0,N-1,N-1],N*.21,fill=255); im.paste(g.resize((N,N)),(0,0),mk)
    a,b=N*.2,N*.8; t=N*(.09 if n>=32 else .12); L=N*.2; c=(22,12,5,255)
    for x,sx in((a,1),(b,-1)):
        for y,sy in((a,1),(b,-1)):
            d.rounded_rectangle([min(x,x+sx*L),min(y,y+sy*t),max(x,x+sx*L),max(y,y+sy*t)],t*.3,fill=c)
            d.rounded_rectangle([min(x,x+sx*t),min(y,y+sy*L),max(x,x+sx*t),max(y,y+sy*L)],t*.3,fill=c)
    r=N*.13; d.ellipse([N/2-r,N/2-r,N/2+r,N/2+r],fill=c)
    return im.resize((n,n),Image.LANCZOS)
S=[256,128,64,48,40,32,24,20,16]; I=[ic(s) for s in S]
I[0].save('app.ico',sizes=[(s,s) for s in S],append_images=I[1:]); I[0].save('icon.png')
sr=22050; rng=np.random.default_rng(3); n=int(sr*.16); t=np.arange(n)/sr; x=np.zeros(n)
for t0,am,dec in((0,.8,150),(.06,.55,110)):
    m=t>=t0; u=t[m]-t0; x[m]+=am*np.exp(-u*dec)*(rng.normal(0,.5,m.sum())+.5*np.sin(2*np.pi*1900*u))
x=np.convolve(x,[.25,.5,.25],'same'); x=x/abs(x).max()*.5
w=wave.open('click.wav','wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr); w.writeframes((x*32767).astype('<i2').tobytes())
