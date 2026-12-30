"""Lower the production OpenMP work-sharing directives for FTLC."""
import re
from pathlib import Path

directive=re.compile(r'^[ \t]*#pragma[ \t]+omp[ \t]+([^\n]*)\n',re.M)
body_token=re.compile(r'''//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|[{}]''',re.S)
loop=re.compile(r'\s*for\s*\(\s*(int|unsigned)\s+(\w+)\s*=\s*([^;]+);'
                r'\s*\2\s*<\s*([^;]+);\s*([^;{}()]+?)\s*\)\s*(?=\{|for\b)')
def close(text,pos):
    if text[pos]!='{':raise ValueError('braced parallel body required')
    pending=0
    for m in body_token.finditer(text,pos):
        if m[0]=='{':pending+=1
        if m[0]=='}':
            pending-=1
            if pending==0:return m.end()
    raise ValueError('unterminated parallel region')

def lower(text,sites):
    edits=[]
    for match in directive.finditer(text):
        op=' '.join(match[1].split())
        if op=='simd':continue
        op=re.sub(r' num_threads\(\w+\)','',op)
        op=re.sub(r'dynamic,\d+','dynamic,1',op)
        if op=='parallel for':op+=' schedule(static)'
        parallel=op=='parallel'
        if not parallel and op not in ('parallel for schedule(static)','parallel for schedule(dynamic,1)',
                                        'for schedule(static)','for schedule(static) nowait'):
            raise ValueError('review new work-sharing directive '+op)
        start,end=match.span()
        prev=text.rfind('\n',0,start-1)+1
        if text[prev:start].strip()=='#ifdef _OPENMP':
            start=prev
            after=text.index('\n',end)+1
            if text[end:after].strip()!='#endif':raise ValueError('changed conditional parallel body')
            end=after
        sites.append({'line':text.count('\n',0,match.start())+1,'directive':op})
        run='::ftlc_work::parallel([&](::ftlc_work::Member& ftl_member)'
        if parallel:
            b=re.compile(r'\s*').match(text,end).end()
            edits.extend([(start,end,run+'\n'),(close(text,b),close(text,b),');')])
            continue
        m=loop.match(text,end)
        if not m:raise ValueError('unexpected loop '+repr(text[end:end+120]))
        ty,iv,first,last,inc=m.groups()
        step='1'
        inc=''.join(inc.split())
        if inc.startswith(iv+'+='):step=inc[len(iv)+2:]
        elif inc not in (iv+'++','++'+iv):raise ValueError('unexpected loop increment '+inc)
        after=close(text,text.index('{',m.end()))  # of a loop right inside this one, if there is one
        if 'dynamic' in op:
            prefix=('{std::atomic<'+ty+'> ftl_next{'+ty+'('+first+')};'
                    'const '+ty+' ftl_stop='+ty+'('+last+');\n'+run+'{\n'
                    '(void)ftl_member;\nfor('+ty+' '+iv+'=ftl_next.fetch_add('+step+');'
                    +iv+'<ftl_stop;'+iv+'=ftl_next.fetch_add('+step+'))')
            suffix='\n});}'
        else:
            prefix=('{auto ftl_part=ftl_member.range('+first+','+last+','+step+');\n'
                    'for('+ty+' '+iv+'='+ty+'(ftl_part.first);'
                    +iv+'<'+ty+'(ftl_part.last);'+inc+')')
            if op.startswith('parallel '):
                prefix=run+prefix
                suffix='\n});'
            else:
                suffix='\n}' if op.endswith(' nowait') else '\nftl_member.barrier();}'
        edits.extend([(start,m.end(),prefix),(after,after,suffix)])
    for a,b,replace in sorted(edits,reverse=True):
        text=text[:a]+replace+text[b:]
    return text
