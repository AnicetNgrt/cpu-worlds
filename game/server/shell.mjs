// One compressed response contains all flight code. This avoids separate
// script fetches after the game is launched on an unstable connection.
import {readFileSync} from 'node:fs'
import {createHash} from 'node:crypto'
import {enabled as newSites} from './sites.mjs'
import {grouped} from './kinds.mjs'
import {brotliCompressSync,gzipSync,constants} from 'node:zlib'
const integrity=source=>"'sha256-"+createHash('sha256').update(source).digest('base64')+"'"
export function shell(){
  const get=path=>readFileSync('web/'+path,'utf8').replace(/\r\n?/g,'\n')
  const sources=['delta.js','metadata.js','tiles.js','aim.js','zoom.js',...(newSites?(grouped?['sites.js','kinds.js']:['sites.js']):[]),'loadmap.js','flight.js'].map(get)
  if(sources.some(code=>/<\/script\b/i.test(code)))throw Error('Script cannot be embedded')
  const html=get('index.html').replace(/<script defer src="(?:delta|metadata|tiles|aim|zoom|loadmap|flight)\.js"><\/script>/g,'')
    .replace('<link rel="stylesheet" href="style.css">',()=>'<style>'+get('style.css')+'</style>')
    .replace('<link rel="stylesheet" href="zoom.css">',()=>'<style>'+get('zoom.css')+(newSites&&grouped?get('kinds.css'):'')+'</style>')
    .replace('</body>',()=>sources.map(s=>'<script>'+s+'</script>').join('')+'</body>')
  const plain=Buffer.from(html)
  const gzip=gzipSync(plain,{level:6})
  const br=brotliCompressSync(plain,{params:{[constants.BROTLI_PARAM_QUALITY]:5}})
  const hashes=sources.map(integrity).join(' ')
  return function serve(req,res){
    const accept=(req.headers['accept-encoding']||'').split(',').map(s=>s.trim().split(';')[0])
    const selected=accept.includes('br')?'br':accept.includes('gzip')?'gzip':null
    const bytes=selected==='br'?br:selected==='gzip'?gzip:plain
    res.setHeader('Vary','Accept-Encoding')
    if(selected)res.setHeader('Content-Encoding',selected)
    res.setHeader('Content-Length',bytes.length)
    res.setHeader('Content-Type','text/html; charset=utf-8')
    res.setHeader('Content-Security-Policy',res.getHeader('Content-Security-Policy')+"; worker-src 'self'; script-src "+hashes)
    res.end(bytes)
  }
}
