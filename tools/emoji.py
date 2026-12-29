"""Makes modes/emoji.txt.h from Unicode's data: emoji.py EMOJI-TEST.TXT ANNOTATIONS.XML LICENSE
Those are https://unicode.org/Public/16.0.0/emoji/emoji-test.txt (or the same for a newer version), and from https://github.com/unicode-org/cldr common/annotations/en.xml and LICENSE."""
import html,os,re,sys
kw,name={},{}
for cp,tts,t in re.findall(r'<annotation cp="([^"]+)"( type="tts")?>([^<]*)<',open(sys.argv[2],encoding='utf8').read()):
    (name if tts else kw)[html.unescape(cp)]=html.unescape(t)
out=[]
for l in open(sys.argv[1],encoding='utf8'):
    m=re.match(r'([0-9A-F ]+?)\s*; fully-qualified\s*# (\S+) E\S+ (.*)',l)
    # One of each: with all skin tones there'd be three times as many.
    if not m or re.search('1F3F[B-F]',m[1]): continue
    e=''.join(chr(int(c,16)) for c in m[1].split());bare=e.replace('️','')
    n=name.get(bare,m[3]).lower();have=set(re.findall(r'\w+',n))
    more=[]
    for k in kw.get(bare,'').lower().split(' | '):
        for w in k.split():
            if w not in have: have.add(w);more.append(w)
    out.append((e,n,' '.join(more)))
q=lambda s:s.replace('\\','\\\\').replace('"','\\"')
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'../modes/emoji.txt.h'),'w',encoding='utf8') as f:
    f.write('/* Made by tools/emoji.py: each emoji, its name, and what else to find it by. The data is Unicode\'s, under this license:\n\n'+open(sys.argv[3],encoding='utf8').read().strip().replace('*/','* /')+'\n*/\n')
    for e in out: f.write('"%s\\t%s\\t%s\\n"\n'%tuple(map(q,e)))
print(len(out))
