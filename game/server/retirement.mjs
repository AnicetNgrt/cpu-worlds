// Process startup only. This profile never changes under SIGHUP or by pilot.
const raw=process.env.PERI_RETIRE??'0'
if(!/^(?:0|[1-9][0-9]{0,2})$/.test(raw)||Number(raw)>127)throw Error('Invalid retirement profile')
export const retired=Number(raw)
const source=Number(process.env.PERI_SETTLEMENTS??15)
const fabric=process.env.PERI_FABRIC==='1'
export const settlements=source&(retired&1?13:15)
export const armada=process.env.PERI_ARMADA==='1'&&!(retired&2)
// 1 towns, 2 convoys, 4 ports, 8 stations, 16 Aster, 32 Caldera, 64 passenger services.
export const portsClosed=!!(retired&4)
const family=retired<4?0x52541000:0x52550000
export const identity=retired?family|(retired<<8)|(settlements<<4)|(fabric?2:0)|Number(armada):0
export const profile=identity?{retired,settlements,armada,identity,...(portsClosed?{portsClosed}:{})}:undefined
export class ProfileError extends Error {}

export function checkProfile(cfg,survey){
  if((cfg.renderOptions?.RETIRE??0)!==retired)throw new ProfileError('Retirement profile mismatch')
  if(!identity)return
  const capitals=2-Number(!!(retired&16))-Number(!!(retired&32))
  if(!fabric||!cfg.fabric||cfg.municipal!==1||source!==15||!survey||
     !cfg.armada||process.env.PERI_ARMADA!=='1'||
     (retired&1?survey[0]!==capitals:!(survey[0]>capitals))||
     (survey[0]===0?survey[1]!==0:!(survey[1]>0)))
    throw new ProfileError('Retirement requires a matching municipal and fleet baseline')
}
