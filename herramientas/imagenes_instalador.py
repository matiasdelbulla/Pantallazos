# Imagen lateral del instalador
from PIL import Image, ImageDraw, ImageFont
k=4; W,H=164*k,314*k; im=Image.new('RGB',(W,H),(12,11,10)); d=ImageDraw.Draw(im)
for i,(x,c) in enumerate(((-60,(28,25,23)),(30,(249,115,22)),(74,(251,146,74)))):
    w=(70,30,8)[i]*k; x*=k; s=60*k; d.polygon([(x+s,H*.55),(x+s+w,H*.55),(x+w,H),(x,H)],fill=c)
ic=Image.open('icon.png').convert('RGBA').resize((64*k,64*k),Image.LANCZOS); im.paste(ic,(20*k,28*k),ic)
f=ImageFont.truetype('f_cursiva.ttf',15*k); d.text((18*k,104*k),'PANTALLAZOS',font=f,fill=(250,250,249))
im.resize((164,314),Image.LANCZOS).save('lateral.bmp')
