# Genera las variantes de Archivo (licencia OFL) que lleva el programa
import sys
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from fontTools import subset
src=sys.argv[1]
def mk(f,wd,wg,fam,sty,out,weight,bold,ital):
    t=instantiateVariableFont(TTFont(f'{src}/{f}'),{'wdth':wd,'wght':wg})
    o=subset.Options(); o.layout_features=['kern','liga']; o.name_IDs=['*']; o.hinting=True
    s=subset.Subsetter(o); s.populate(unicodes=list(range(0x20,0x180))+[0x2013,0x2014,0x2018,0x2019,0x201c,0x201d,0x2022,0x2026,0x2039,0x203a,0x2212]); s.subset(t)
    n=t['name']; n.names=[x for x in n.names if x.nameID in(0,13,14)]
    for i,v in{1:fam,2:sty,3:fam+sty,4:fam+' '+sty,5:'Version 1.0',6:(fam+'-'+sty).replace(' ','')}.items(): n.setName(v,i,3,1,0x409)
    os2=t['OS/2']; os2.usWeightClass=weight; os2.usWidthClass=5
    os2.fsSelection=(os2.fsSelection&~0x61)|(0x20 if bold else 0)|(1 if ital else 0)|(0 if bold or ital else 0x40)
    t['head'].macStyle=(1 if bold else 0)|(2 if ital else 0)
    if 'STAT' in t: del t['STAT']
    t.save(out)
A='Archivo%5Bwdth,wght%5D.ttf'; I='Archivo-Italic%5Bwdth,wght%5D.ttf'
mk(A,100,500,'PzTexto','Regular','f_texto.ttf',400,0,0)
mk(A,102,700,'PzTexto','Bold','f_negrita.ttf',700,1,0)
mk(A,125,800,'PzTitulo','Regular','f_titulo.ttf',400,0,0)
mk(I,125,900,'PzTitulo','Italic','f_cursiva.ttf',400,0,1)
