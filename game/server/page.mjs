// All that a browser loads as a file: the game, the frame that renews it during a flight, the fonts. The gateway answers with it,
// and so does the page server in platform/deploy/page, so a new page reaches the players without a new gateway.
import {readFileSync,readdirSync} from 'node:fs'
import {shell} from './shell.mjs'
const types={html:'text/html; charset=utf-8',js:'text/javascript; charset=utf-8',css:'text/css; charset=utf-8',svg:'image/svg+xml',woff2:'font/woff2',png:'image/png',jpg:'image/jpeg',webp:'image/webp'}
export function guard(res){
  res.setHeader('Referrer-Policy','no-referrer')
  res.setHeader('X-Content-Type-Options','nosniff')
  res.setHeader('Cache-Control','no-store')
  res.setHeader('Content-Security-Policy',"default-src 'self'; connect-src 'self' wss: ws: https://lospec.com/palette-list/; img-src 'self' blob: data:; style-src 'self' 'unsafe-inline'; frame-ancestors 'self'")
}
/** folder: the files. sites, grouped: which menu of places the gateway offers. All is read once, here, so a page never mixes two releases. */
export function pages({folder,sites,grouped}){
  const files=new Map(readdirSync(folder).filter(n=>types[n.split('.').at(-1)]).map(n=>[n,readFileSync(folder+'/'+n)]))
  const cockpit=shell(name=>files.get(name).toString(),sites,grouped)
  // A mixed install must not start a second ordinary game during preparation.
  const frame=['wake.html','wake.js','flight.js'].every(n=>files.get(n)?.includes('peri-flight-shell/v1'))
  /** Answers and returns true, or leaves the request alone. version: the one that runs, a page that wants to move over asks for it. */
  return (req,res,version)=>{
    let path=req.url.split('?')[0]
    // Every window a browser opens at the plain address gets the outer frame, so that it renews itself after a release.
    // Never change an upgrade or a child URL. /index.html stays the way past the frame.
    if(frame&&req.method==='GET'){
      const dest=req.headers['sec-fetch-dest'],args=new URLSearchParams(req.url.slice(path.length))
      if((path==='/'||path==='/index.html')&&(!dest||dest==='document')){
        if(path==='/'&&dest==='document'||args.getAll('stay').join()==='1')path='/wake.html'
      }else if(path==='/wake-stage.html'&&(!dest||dest==='iframe')&&args.getAll('v').length===1&&args.get('v')===String(version))path='/index.html'
    }
    const name=path==='/favicon.ico'?'mark.svg':path.slice(1)
    if(path!=='/'&&!files.has(name))return false
    guard(res)
    if(path==='/'||path==='/index.html')cockpit(req,res)
    else{
      const type=name.split('.').at(-1)
      res.setHeader('Content-Type',types[type])
      if(/^(woff2|png|svg)$/.test(type))res.setHeader('Cache-Control','private, max-age=120')
      res.end(files.get(name))
    }
    return true
  }
}
