// One compressed response contains all flight code. This avoids separate
// script fetches after the game is launched on an unstable connection.
import {createHash} from 'node:crypto'
import {brotliCompressSync,gzipSync,constants} from 'node:zlib'
const integrity=source=>"'sha256-"+createHash('sha256').update(source).digest('base64')+"'"
export function shell(read,sites,grouped){
  const get=path=>read(path).replace(/\r\n?/g,'\n')
  const sources=['delta.js','metadata.js','finish.js','video.js','tiles.js','aim.js','zoom.js','sites.js','loadmap.js','mixtures.js','pigment.js','paint.js','runs.js','flight.js'].map(get)
  if(sources.some(code=>/<\/script\b/i.test(code)))throw Error('Script cannot be embedded')
  const html=get('index.html').replace(/<script defer src="(?:delta|metadata|finish|video|tiles|aim|zoom|sites|loadmap|mixtures|pigment|paint|runs|flight)\.js"><\/script>/g,'')
    .replace('<link rel="stylesheet" href="style.css">',()=>'<style>'+get('style.css')+'</style>')
    .replace('<link rel="stylesheet" href="zoom.css">',()=>'<style>'+get('zoom.css')+'</style>')
    .replace('</body>',()=>sources.map(s=>'<script>'+s+'</script>').join('')+'</body>')
  const revision=createHash('sha256').update(html).digest('hex').slice(0,16)
  const plain=Buffer.from(html.replace('<head>','<head><meta name="flight-code" content="'+revision+'">'))
  const gzip=gzipSync(plain,{level:6})
  const br=brotliCompressSync(plain,{params:{[constants.BROTLI_PARAM_QUALITY]:5}})
  const hashes=sources.map(integrity).join(' ')
  return function serve(req,res){
    const accept=(req.headers['accept-encoding']||'').split(',').map(s=>s.trim().split(';')[0])
    const selected=accept.includes('br')?'br':accept.includes('gzip')?'gzip':null
    const bytes=selected==='br'?br:selected==='gzip'?gzip:plain
    res.setHeader('Vary','Accept-Encoding')
    res.setHeader('Document-Policy','js-profiling')
    if(selected)res.setHeader('Content-Encoding',selected)
    res.setHeader('Content-Length',bytes.length)
    res.setHeader('Content-Type','text/html; charset=utf-8')
    res.setHeader('Content-Security-Policy',res.getHeader('Content-Security-Policy')+"; worker-src 'self'; script-src "+hashes)
    res.end(bytes)
  }
}
