# rtsplit.py out|in  - RtShaders.h <-> rt/*.glsl
import re, sys, os
H = r'C:/Users/Vlad/CLionProjects/beta1.7.3cpp-main/src/client/renderer/rt/RtShaders.h'
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'glsl')
NAMES = {'COMMON':'common','MAIN':'main','GI_MAIN':'gi','ADAPT':'adapt','FINAL':'final','TERRAIN_VERTEX':'terrain_vs','TERRAIN_FRAGMENT':'terrain_fs','VERTEX':'vertex','SKY_MAIN':'sky','RAIN_VERTEX':'rain_vs','RAIN_FRAGMENT':'rain_fs','TRANS_MAIN':'trans','MS_MAIN':'ms','ATROUS_MAIN':'atrous','TAA_MAIN':'taa'}
src = open(H, encoding='utf-8').read()
pat = re.compile(r'static const char \*(\w+) = ((?:\s*R"\((?:.*?)\)"\s*)+);', re.S)
if sys.argv[1] == 'out':
    for m in pat.finditer(src):
        body = ''.join(re.findall(r'R"\((.*?)\)"', m.group(2), re.S))
        open(os.path.join(D, NAMES[m.group(1)] + '.glsl'), 'w', encoding='utf-8', newline='\n').write(body)
        print(m.group(1), len(body))
else:
    def emit(m):
        body = open(os.path.join(D, NAMES[m.group(1)] + '.glsl'), encoding='utf-8').read()
        # MSVC: строковый литерал не длиннее ~16 КБ - режем по строкам на куски
        parts, cur = [], ''
        for line in body.splitlines(True):
            if len((cur + line).encode("utf-8")) > 12000:
                parts.append(cur); cur = ''
            cur += line
        parts.append(cur)
        return 'static const char *%s = %s;' % (m.group(1), '\n\t'.join('R"(%s)"' % p for p in parts))
    out = pat.sub(emit, src)
    open(H, 'w', encoding='utf-8', newline='').write(out)
    print('written')
