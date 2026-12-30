// This catalogue is a projection of the renderer's permanent street plan.
// Flight and rendering use the same local body chart, even when the planet
// moves across sectors. Renderer data stays on the server.
import {execFile} from 'node:child_process'
import {existsSync,readFile} from 'node:fs'
import {isMainThread} from 'node:worker_threads'
import {settlements,retired} from './retirement.mjs'

let addresses=new Map(),districts=new Map(),woodland=[]
function easement(text,up){
    if(!text.startsWith('G1')||text.length<34||(text.length-2)%32||
        text.length>262146||/[^a-f0-9]/.test(text.slice(2)))throw Error('Invalid settlement footprint')
    const data=Buffer.from(text.slice(2),'hex')
    const cells=new Int32Array(data.length/16*6)
    let reach=200
    for(let i=0,k=0;i<data.length;i+=16,k+=6){
        const x=cells[k]=data.readInt32BE(i),z=cells[k+1]=data.readInt32BE(i+4)
        const a=cells[k+2]=data.readInt16BE(i+8),b=cells[k+3]=data.readInt16BE(i+10)
        const w=cells[k+4]=data.readUInt16BE(i+12),d=cells[k+5]=data.readUInt16BE(i+14)
        if(!w||!d||Math.abs(Math.hypot(a,b)-32767)>1||Math.max(Math.abs(x),Math.abs(z))>13100000)
            throw Error('Invalid settlement rectangle')
        reach=Math.max(reach,200+.01*Math.hypot(x,z)+.01*(w+d))
    }
    const [x,y,z]=up
    const e=Math.abs(y)<.82?[z,0,-x]:[0,-z,y]
    const len=Math.hypot(...e),east=e.map(v=>v/len)
    const [a,b,c]=east,south=[b*z-c*y,c*x-a*z,a*y-b*x]
    return {up,east,south,cells,reach}
}

// One candidate town per root neighborhood. The city's original
// oriented rectangles survive, including narrow inclined rail strips.
export function forestDistrict(eye,distance,range){
    for(const town of woodland){
        const v=town.up,dx=eye[0]/distance-v[0]
        if(Math.abs(dx)*1e7>town.reach+range)continue
        const dy=eye[1]/distance-v[1],dz=eye[2]/distance-v[2]
        if(Math.hypot(dx,dy,dz)*1e7<town.reach+range)return town
    }
    return null
}
export function reclaimed(town,unit,elevation){
    const scale=1e7+elevation
    const [x,y,z]=unit.map(v=>v*scale)
    const chart=v=>Math.floor(100*(v[0]*x+v[1]*y+v[2]*z)+.5)
    let a=chart(town.east),b=chart(town.south),m=town.cells
    for(let i=0;i<m.length;i+=6){
        let u=a-m[i],v=b-m[i+1]
        if(Math.abs(u*m[i+2]+v*m[i+3])<=32767*m[i+4]&&
           Math.abs(v*m[i+2]-u*m[i+3])<=32767*m[i+5])return true
    }
    return false
}

export function loadTowns(rows){
    if(retired&1)return
    const records=new Map(),groups=new Map(),zones=[]
    for(const row of rows.trim().split(/\r?\n/)){
        const [world,seed,...fields]=row.trim().split(/\s+/)
        const key=world+'-'+seed,body=Number(world)
        const shape=body===0&&fields.length===10?fields.pop():null
        const values=fields.map(Number)
        const eye=values.slice(0,3),aim=values.slice(3,6),up=values.slice(6)
        const vector=aim.map((x,i)=>x-eye[i])
        const rise=vector.reduce((n,x,i)=>n+x*up[i],0)
        if(!/^[0234]$/.test(world)||!/^[a-f0-9]{16}$/.test(seed)||records.has(key)||
            fields.length!==9||!values.every(Number.isFinite)||Math.abs(Math.hypot(...up)-1)>1.e-7||
            Math.hypot(...vector.map((x,i)=>x-rise*up[i]))<1.e-6)
            throw Error('Invalid settlement survey')
        const record=Object.freeze({body,eye:Object.freeze(eye),aim:Object.freeze(aim),up:Object.freeze(up)})
        if(shape)zones.push(easement(shape,up))
        records.set(key,record)
        if(!groups.has(body))groups.set(body,[])
        groups.get(body).push([key,record.eye])
    }
    // A failed refresh never exposes a partially decoded catalogue.
    addresses=records
    districts=groups
    woodland=zones
}
export const town=key=>addresses.get(key)??null
export const hasTowns=body=>districts.has(body)
export function nearestTown(body,position){
    let best=Infinity,choice=null
    for(const [key,eye] of districts.get(body)??[]){
        const dx=position[0]-eye[0],dy=position[1]-eye[1],dz=position[2]-eye[2]
        const d=dx*dx+dy*dy+dz*dz
        if(d<best){best=d;choice=key}
    }
    return choice
}

// Settlement seeds survive a revision of the terrain, but their assigned
// terrace can move. A saved visitor must remain on the same geographic
// column even if an old key was reused at a different site.
export function sameTown(body,normal){
    for(const [key,eye] of districts.get(body.id)??[]){
        const v=eye.map((x,i)=>x-body.pos[i])
        const r=Math.hypot(...v)
        if(Math.hypot(...v.map((x,i)=>x-r*normal[i]))<.01e-6)return town(key)
    }
    return null
}

let finish
export const townSurvey=new Promise(resolve=>{finish=resolve})
function complete(err,data){
    try{
        if(err)throw err
        loadTowns(data)
    }catch{console.warn('Settlement survey unavailable. Local settlement approach disabled.')}
    finish()
}
if(isMainThread&&process.env.PERI_FABRIC==='1'&&(settlements&2)){
    const file=process.env.PERI_TOWN_SURVEY
    if(file){if(file!=='none')readFile(file,'utf8',complete);else finish()}
    else if(existsSync('./worker'))execFile('./worker',['--town-survey'],
        {timeout:30000,maxBuffer:8<<20},complete)
    else finish()
}else finish()
