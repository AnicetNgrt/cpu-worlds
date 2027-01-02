// New places of the menu and the way there. PERI_SITES="gorge,wheel" (ids of sites.json) lists what the render workers really draw;
// `all` lists everything. Unset: nothing here does anything and the page gets no extra script.
import {existsSync,readFileSync} from 'node:fs'
import {pathToFileURL} from 'node:url'
import {grouped,list as kindList} from './kinds.mjs'
import {position,directions} from './ephemeris.mjs'
import {skyClock} from './daylight.mjs'
import {trunksNear} from './trees.mjs'
import {civGap,civWay} from './civ-course.mjs'
import {surfaceHeight,terrainDatum} from './surface.mjs'
import {islandAt} from './landforms.mjs'
const sunsAt=t=>directions(position(0,t))
const releasePlaces=(()=>{
  if(!process.argv[1]||pathToFileURL(process.argv[1]).href!==new URL('./main.mjs',import.meta.url).href)return null
  const path=new URL('../config.json',import.meta.url)
  if(!existsSync(path))return null
  const cfg=JSON.parse(readFileSync(path,'utf8'))
  if(!cfg.civ)return []
  if(!Array.isArray(cfg.cities)||!cfg.cities.length||cfg.renderOptions?.CIV!==1)throw Error('Missing installed places')
  return cfg.cities
})()
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],add=(a,b,k=1)=>[a[0]+b[0]*k,a[1]+b[1]*k,a[2]+b[2]*k]
const len=a=>Math.sqrt(dot(a,a)),clamp=t=>Math.max(0,Math.min(1,t)),smooth=t=>(t=clamp(t),t*t*(3-2*t))
const want=(releasePlaces??(process.env.PERI_SITES||'').split(',')).map(s=>s.trim()).filter(Boolean)
// PERI_MENU_MORE="id,id": places that the pictures already show and the installed list does not name yet. Each is one entry of more-places.json;
// a line with the id of an older row takes that row's place. A line that is wrong stops the start, it never vanishes silently.
// PERI_MENU_ANOTHER=1: a line with a long list ("more") leads to another of its spots at each click.
// Extra beach arrivals must still belong to warm islands. An installed
// map has a content hash in its name and may keep only some of the sites.
function destinations(r){
  if(!another||!r.more)return r
  const extra=(r.far??[]).filter(([eye])=>{
    const spot=islandAt(...eye)
    return spot&&!spot.cool
  })
  const days=[...r.more,...extra].map(([eye,aim])=>({eye,aim}))
  return {...r,days,text:r.say,many:true}
}
// Test the approach against this release's terrain. A view can start
// on dry ground and look out over water, so also sample the sightline.
function fitting(r){
  const needs=r.needs
  if(!needs)return r
  const {radius,sea}=terrainDatum(r.body)
  const samples=another&&r.more?r.more:r.days.map(o=>[o.eye,o.aim])
  const good=samples.map(([eye,aim])=>{
    const ground=p=>{
      const size=len(p),up=p.map(v=>v/size),info={}
      const height=surfaceHeight(r.body,...up,info)*1e6
      return {up,height,info}
    }
    const {up,height,info}=ground(eye)
    if(needs.sand!==undefined&&needs.sand!==(info.sand>.3))return false
    if(needs.trees!==undefined&&needs.trees!==(trunksNear(up.map(v=>v*(radius+height)),30).length>0))return false
    if(!(needs.coast||needs.lake||needs.river||needs.drop))return true
    const direction=add(aim,eye,-1)
    const points=[0,.25,.5,.75,1,1.25,1.5].map(t=>ground(add(eye,direction,t)))
    if(needs.coast&&(sea<0||height>sea+10||!points.some(p=>p.height<=sea+.05)||!points.some(p=>p.height>sea+.1)))return false
    if(needs.lake&&!points.some(p=>p.info.lakeDepth>.1))return false
    if(needs.river&&!points.some(p=>p.info.riverDepth>0))return false
    const heights=points.map(p=>p.height)
    return !needs.drop||Math.max(...heights)-Math.min(...heights)>=needs.drop
  })
  const keep=list=>list.filter((_,i)=>good[i])
  const valid=keep(samples)
  if(!valid.length)throw Error(r.id+': no spot has what it needs')
  const [eye,aim]=valid[0]
  return {...r,eye,aim,...(another&&r.more?{more:valid}:{days:keep(r.days)}),
    ...(r.facets?{facets:keep(r.facets),sand:keep(r.sand)}:null)}
}
const another=process.env.PERI_MENU_ANOTHER==='1'
const more=(process.env.PERI_MENU_MORE||'').split(',').map(s=>s.trim()).filter(s=>s&&!want.includes(s)),moreRows=!more.length?[]:
  JSON.parse(readFileSync(new URL('./more-places.json',import.meta.url),'utf8')).filter(r=>more.includes(r.id)).map(fitting).map(destinations)
for(const id of more)if(!want.length||moreRows.filter(r=>r.id===id).length!==1)throw Error('PERI_MENU_MORE: no single line for '+id)
want.push(...more)
let rows=[]
if(want.length)try{
  rows=(more.length?r=>[...r.filter(q=>!more.includes(q.id)),...moreRows]:r=>r)([{"id":"gorge","name":"Gorge city","note":"Tundra \u00b7 carver \u00b7 energy \u00b7 1,545,400 people","text":"A river drops 161 m into a lake here; the first mills lived from that fall, and later its power houses did. Terraces climb the gorge on both sides, and flood marks are cut into the walls by the river.","body":0,"eye":[-7988149.423,296558.972,6025444.883],"aim":[-7988047.631,296482.544,6025669.974],"radius":6000,"floats":false,"switch":"place folder tonight/plan/b17h-gorge1","source":"over the bank of the river, 53 m above the ground of the game, along river and quay to the great buildings (work/gorge, g2c)","collision":false,"handed_in":true},{"id":"harbour","name":"Harbour city","note":"Rainforest \u00b7 neon \u00b7 harbour \u00b7 45,300 people","text":"Boats can lie here out of the open lake, and fresh water runs close by. The city has two basins, moles and several kilometres of quay, and it is a town for walking.","body":0,"eye":[5081463.831,8274688.277,-2427551.975],"aim":[5080589.916,8274255.411,-2426115.131],"radius":3000,"floats":false,"switch":"place folder tonight/plan/c12h-harbour1","source":"its camera \"above\", half as far away: 1.7 km, 41 degrees up, in the open air","collision":false,"handed_in":true},{"id":"pass-city","name":"Pass city","note":"Ice \u00b7 terrace \u00b7 trade \u00b7 179,800 people","text":"The lowest way over the ridge, where four ways meet. A monastery stood here first; the yards for travellers came a hundred years later. Weeks of snow have closed every road again and again.","body":0,"eye":[-8059066.764,230799.194,5938265.298],"aim":[-8058670.129,231692.899,5936829.698],"radius":5000,"floats":false,"switch":"place folder tonight/plan/c12h-pass1","source":"its camera \"above\", half as far away: 1.7 km, 41 degrees up, in the open air","collision":false,"handed_in":true},{"id":"river-plain","name":"River plain city","note":"Warm woodland \u00b7 neon \u00b7 harbour \u00b7 469,400 people","text":"A city at the place where a deep river leaves a great lake: fresh water, a harbour, and a crossing where six ways meet. It has long quays and thousands of workshops and shops.","body":0,"eye":[9224357.649,924240.483,-3774434.718],"aim":[9222805.357,924130.972,-3775205.492],"radius":7000,"floats":false,"switch":"place folder tonight/plan/c12h-river-plain1","source":"its camera \"above\", half as far away: 1.7 km, 41 degrees up, in the open air","collision":false,"handed_in":true},{"id":"hamlet","name":"Vaulted hamlet","note":"Tundra \u00b7 terrace \u00b7 farm \u00b7 330 people","text":"Higher ground keeps the wind off here. There is no timber for roofs, so people built round houses and vaults of stone and dug some of them into the ground. Old hulls serve as houses in the ship street, and every gardener has a terrace.","body":0,"eye":[-7994735.059,303308.065,6017500.337],"aim":[-7994734.16,303385.182,6017372.87],"radius":300,"floats":false,"switch":"place folder tonight/styles/hamlet","source":"its camera \"fresh-sheet-all-day\"","collision":false,"handed_in":true},{"id":"harbour-ship","name":"Harbour ship","note":"Orbit \u00b7 shipwright \u00b7 harbour \u00b7 38,108 people","text":"A ship made of berths, in the orbit it has kept from the start. Riggers of every crew eat at one long table along the first berth.","body":0,"eye":[-8065140.528,286610.997,6112545.736],"aim":[-8012641.574,247091.161,6157512.862],"radius":60000,"floats":true,"switch":"place folder tonight/fleet/ship","source":"fleet/arrive-poses.txt (a61a9040274ba32fd, 20:30): 79.6 km from the middle of the ship, which is 90 km long","collision":false,"handed_in":true},{"id":"ocean-capital","name":"Ocean capital","note":"Open sea \u00b7 neon \u00b7 capital \u00b7 300,000,000 people","text":"The foot of the elevator, the terminal and the crossing of the sea routes, on water six kilometres deep. It began as 40,000 builders living on old ships tied together.","body":0,"eye":[5619958.485,6126525.719,-5635553.815],"aim":[5627278.764,6096218.661,-5627278.764],"radius":200000,"floats":false,"switch":"place folder tonight/sea/capital","source":"update-0300-early/HANDOVER.md","collision":false,"handed_in":true},{"id":"moon-capital","name":"Moon capital","note":"Crater \u00b7 carver \u00b7 capital \u00b7 3,118,801 people","text":"A city hanging on cables above the anchor of the elevator. It began as a camp of rock drillers; their dark drill hall is now the arrival hall.","body":2,"eye":[-812882.72,-862363.495,850445.837],"aim":[-810382.307,-877914.166,810382.307],"radius":30000,"floats":true,"switch":"place folder tonight/moon/capital","source":"civ/moon/cinder.py view \"isle40\": 40 km out, 31 km up","collision":false,"handed_in":true},{"id":"ark","name":"Ark","note":"On board \u00b7 terrace \u00b7 trade \u00b7 17,640 people","text":"Built for families who wanted to take their gardens along, with soil from three home valleys. It has made 16 journeys, and four generations have been born on board.","body":0,"eye":[-9763129.094,-467331.688,2161422.519],"aim":[-9763327.467,-465335.887,2161159.44],"radius":30000,"floats":true,"switch":"place folder tonight/fleet/ark","source":"confirmed by its maker (a61a9040274ba32fd) with engine/out/arkvalley-tc1.png: camera a2-valley, over the lake in the valley","collision":false,"handed_in":true},{"id":"lava-bridge","name":"Lava bridge","note":"Lava lake \u00b7 vault \u00b7 trade \u00b7 8,800 people","text":"A town on a bridge over a molten lake 1,900 m wide. Vault people came from one wall and cable people from the other; a step of half a metre shows where the two halves met.","body":3,"eye":[12968063.71,1412357.95,-5099996.65],"aim":[12968018.31,1412132.62,-5100045.4],"radius":1500,"floats":false,"switch":"rock group (ad7378fe48484eefe)","source":"tonight/rock/arrival.json","collision":false,"handed_in":true},{"id":"bow","name":"Bow city","note":"Lava flow \u00b7 vault \u00b7 mine","text":"A wall splits a lava flow, and the town lives in its shelter from what the flow brings: slag, tapped and cast in slabs. Eight strips of ground were won one after the other; the farther from the prow, the younger the houses.","body":3,"eye":[-12606841.583,-3422885.857,5055630.021],"aim":[-12606657.104,-3423091.857,5055744.701],"radius":1500,"floats":false},{"id":"cliff-city","name":"Cliff city","note":"Cliff \u00b7 vault \u00b7 homes \u00b7 3,100 people","text":"The wind brings ash, and only the sheltered side of this cliff stays clear of it. People widened the niches that the wind had cut, one group after another, and cable lifts hang down to the ground.","body":3,"eye":[10495542.3,-9273679.46,308677.13],"aim":[10495454.37,-9273787.91,308635.54],"radius":1500,"floats":false,"switch":"rock group (ad7378fe48484eefe)","source":"tonight/rock/arrival.json","collision":false,"handed_in":true},{"id":"cave-foundry","name":"Cave foundry","note":"Lava tube \u00b7 carver \u00b7 mine \u00b7 330 people","text":"A lava tube ran empty and left a hall without a builder, with hot rock behind the wall and sand before the door. Five ovens melt glass here, and the homes stand in two rows beside them.","body":3,"eye":[47254.195,-10918918.429,-8777575.611],"aim":[47209.378,-10918982.948,-8777504.211],"radius":1500,"floats":false,"switch":"rock group (ad7378fe48484eefe)","source":"tonight/rock/arrival.json","collision":false,"handed_in":true},{"id":"sledge-town","name":"Sledge town","note":"Ice \u00b7 shipwright \u00b7 harbour \u00b7 550 people","text":"The ice moves, so every house stands on a sledge of its own. The town follows the fish under the ice; its catch hangs drying by the common kitchen, and four tractors pull everything on when it is time.","body":4,"eye":[5392249.5553,8406867.4297,4626702.5495],"aim":[5392265.3091,8406864.9827,4626690.5382],"radius":1000,"floats":false,"switch":"rock group (ad7378fe48484eefe)","source":"tonight/rock/arrival.json","collision":false,"handed_in":true},{"id":"rock-island","name":"Rock island","note":"Ice \u00b7 carver \u00b7 energy \u00b7 2,400 people","text":"The only rock in the ice, and it is warm below. A shaft brings hot water up into the well house, pipes warm the lowest street, and halls are cut into the mountain.","body":4,"eye":[1454284.57,8860924.25,6366930.1],"aim":[1454241.5,8860716.98,6367262.95],"radius":1500,"floats":false,"switch":"rock group (ad7378fe48484eefe)","source":"tonight/rock/arrival.json","collision":false,"handed_in":true},{"id":"elevator-ring","name":"Elevator ring","note":"Orbit \u00b7 disc \u00b7 harbour \u00b7 1,665,560 people","text":"A closed hoop on great cables that turned before anybody lived on it. At the gap 52,000 people lost their homes; 13,000 lamps on the gate walls burn for them.","body":0,"eye":[10666778.172,11517703.082,-10541452.132],"aim":[10586658.987,11460174.451,-10557925.530],"down":true,"radius":60000,"floats":true,"switch":"PERI_CIV_CABLE=1 (aa8e7ecf0909ee1cf)","source":"civ/cable/poses-hill5.txt h1km","collision":false,"handed_in":true},{"id":"pass-town","name":"Toll town","note":"Tundra \u00b7 vault \u00b7 trade \u00b7 13,955 people","text":"The one saddle between two valleys: whoever crosses must stop here, and whoever holds it takes the toll. Storm and drifting snow have closed the road for weeks at a time.","body":0,"eye":[-7768990.27,6012684.191,-1920220.81],"aim":[-7768971.726,6012705.664,-1920223.96],"radius":1500,"floats":false,"switch":"place folder tonight/towns/14166","source":"update-0300-early/HANDOVER.md","collision":false,"handed_in":true},{"id":"garden-town","name":"Garden town","note":"Town with gardens","text":"Town with gardens","body":0,"eye":[347404.1,4589751.702,-8889141.239],"aim":[347374.165,4589784.903,-8889125.097],"radius":1500,"floats":false,"switch":"place folder tonight/towns/14737","source":"update-0300-early/HANDOVER.md","collision":false,"handed_in":true},{"id":"cloud-ring","name":"Cloud city","note":"Clouds \u00b7 cable \u00b7 harbour","text":"Twelve balloons, each about two kilometres wide, carry a street that closes to a ring of 25 km. Ferries land on the decks under every balloon. Nothing grows outside, so the food grows in glasshouses and beds under the vault of the street.","body":1,"eye":[-7031466.784,3771045.6,-14008584.947],"aim":[-7040805.863,3763951.625,-14005341.345],"radius":6000,"floats":true,"switch":"clouds ring (aa4e9a1c895aca90e)","source":"civ/clouds/void745.py ring","collision":false,"handed_in":false},{"id":"cloud-mast","name":"Mast town","note":"Houses hung on a mast above the clouds","text":"Houses hung on a mast above the clouds","body":1,"eye":[-7031077.611,3769733.608,-14006026.188],"aim":[-7039670.327,3763344.577,-14003082.573],"radius":6000,"floats":true,"switch":"clouds mast (aa4e9a1c895aca90e)","source":"civ/clouds/void745.py mast","collision":false,"handed_in":false},{"id":"wheel","name":"Wheel city","note":"Planet rings \u00b7 shipwright \u00b7 homes and gardens \u00b7 35,001 people","text":"A green valley bent into a circle, so that its far side hangs over your head. A river runs all the way round, and everybody sets the clock by the bell of the pump house.","body":1,"eye":[-9526858.698,1848393.637,-22057882.721],"aim":[-9526446.998,1848650.861,-22058115.147],"radius":4000,"floats":true,"switch":"clouds wheel (aa4e9a1c895aca90e)","source":"civ/clouds/void745.py wheel","collision":false,"handed_in":false},{"id":"ring-yard","name":"Shipyard","note":"Planet rings \u00b7 cable \u00b7 shipyard \u00b7 3,000 people","text":"A long row of ribs with a ship growing inside. 26 ships were built here; the longest measured 2,142 m.","body":1,"eye":[-10258265.924,1569066.953,-21751196.981],"aim":[-10258513.784,1569340.498,-21750960.625],"radius":1500,"floats":true,"switch":"clouds yard (aa4e9a1c895aca90e)","source":"tonight/clouds/shipyard/arrival.json","collision":false,"handed_in":false},{"id":"boulder-village","name":"Boulder village","note":"Planet rings \u00b7 neon \u00b7 trade \u00b7 abandoned","text":"A street of signs between rocks in the ring, once a stop on the way to the cloud cities. Ships grew, carried more fuel and flew past; the last shop closed 29 years ago. Nobody lives here now, but visitors still come by boat.","body":1,"eye":[-8786777.698,2132935.569,-22339498.98],"aim":[-8786903.016,2132930.699,-22339451.501],"beside":[[-43.509,-8.978,16.418],[-67.673,-7.982,26.018],[-109.679,-11.967,42.16],[-140.834,2.974,55.841]],"radius":800,"floats":true,"switch":"clouds village (aa4e9a1c895aca90e)","source":"civ/clouds/void745.py village","collision":false,"handed_in":false},{"id":"hot-quay","name":"Hot quay","note":"Stepped quay of a desert village","text":"Stepped quay of a desert village","body":0,"eye":[-574804.74,3612547.02,-9315338.14],"aim":[-574722.843,3612401.31,-9315374.882],"radius":500,"floats":false,"switch":"villages (a6e22a62aab4f7d94)","source":"history/villages hot-quay: sea camera, 60 m further out, 25 m higher","collision":false,"handed_in":false},{"id":"warm-beach","name":"Warm beach","note":"Village on the beach","text":"Village on the beach","body":0,"eye":[4351239.114,8818110.984,-1861197.996],"aim":[4351109.876,8818142.799,-1861225.186],"radius":500,"floats":false,"switch":"villages (a6e22a62aab4f7d94)","source":"history/villages warm-beach: sea camera, 60 m further out, 25 m higher","collision":false,"handed_in":false},{"id":"lagoon","name":"Lagoon village","note":"Village on a mountain lagoon","text":"Village on a mountain lagoon","body":0,"eye":[-7462373.628,-830346.812,6617970.962],"aim":[-7462379.486,-830282.592,6617937.479],"radius":500,"floats":false,"switch":"villages (a6e22a62aab4f7d94)","source":"history/villages lagoon: sea camera, 60 m further out, 25 m higher","collision":false,"handed_in":false},{"id":"steep-shore","name":"Steep shore","note":"Village on a steep shore","text":"Village on a steep shore","body":0,"eye":[9519674.823,-1285155.996,-2807238.228],"aim":[9519679.109,-1285021.548,-2807202.888],"radius":500,"floats":false,"switch":"villages (a6e22a62aab4f7d94)","source":"history/villages steep-shore: sea camera, 60 m further out, 25 m higher","collision":false,"handed_in":false},{"id":"shipstreet","name":"Ship street","note":"Pelagos \u00b7 Ship street","text":"The street runs through a ship in the gorge region of Pelagos.","body":0,"eye":[-7995178.312,302900.062,6016738.857],"aim":[-7995186.322,302912.46,6016725.362],"radius":300,"floats":false,"collision":false,"handed_in":true},{"id":"walk-town","name":"Walking mine town","note":"Moon Cinder \u00b7 a town on twenty legs","text":"It walks a ring six kilometres across and eats the dust of the plain. One step takes almost two minutes. Look for it on the ring of deep footprints.","body":2,"eye":[-620149.471,-382293.305,-1229819.922],"aim":[-619283.853,-375654.483,-1228103.313],"radius":4500,"floats":false},{"id":"breakers-wreck","name":"Breakers' wreck","note":"Lava plain \u00b7 wreck \u00b7 breakers \u00b7 1,370 people","text":"A giant ship that will never fly again hangs over the lava. The breakers live inside its open ribs and take it apart piece by piece; boats carry the metal away.","body":3,"eye":[12967633.117,1423411.55,-5099704.251],"aim":[12967405.84,1422914.341,-5100375.243],"radius":1500,"floats":true},{"id":"harbour-tropic","name":"Tropic harbour town","note":"Lagoon \u00b7 piers \u00b7 fishing","text":"Houses stand on piles over a lagoon, and a shore walk more than five hundred metres long joins them to the land. Boats tie up at the piers below the floors.","body":0,"eye":[5367831.829,2953883.602,7913096.996],"aim":[5367797.731,2954071.887,7913037.822],"radius":1500,"floats":false},{"id":"monolith-street","name":"Monolith street","note":"Tundra \u00b7 monolith \u00b7 trade","text":"One street of houses cast from great blocks, with rails for handcarts down the middle. The yards and folds of its farmers lie around it on the open hill.","body":0,"eye":[-7994641.743,302243.949,6017673.201],"aim":[-7994666.78,302223.013,6017589.417],"radius":1500,"floats":false},{"id":"carved-town","name":"Rock carvers' town","note":"Canyon \u00b7 carver \u00b7 halls in the rock","text":"The Rock Carvers' Town: streets, stairs and tall halls cut deep into a red canyon wall.","body":0,"eye":[4244724.55659,-5306507.906771,7347694.427541],"aim":[4244784.934927,-5306669.624218,7347472.133805],"radius":3000,"floats":false}])
    .filter(s=>(want.includes('all')||want.includes(s.id))&&[...s.eye,...s.aim].every(Number.isFinite)&&s.body>=0&&s.body<5)
    .map(s=>({...s,eye:s.eye.map(v=>v*1e-6),aim:s.aim.map(v=>v*1e-6)}))           // game units: 1 = 1000 km
}catch(e){rows=[];console.error('New places stay off:',e.message)}
if((releasePlaces||more.length)&&rows.length!==want.length)throw Error('Missing installed destination')
export const enabled=rows.length>0
export const shortcut=key=>rows.find(s=>s.shortcut===key)
const byId=new Map(rows.map(s=>[s.id,s]))
export const find=id=>typeof id==='string'?byId.get(id)??null:null
/** The place of the list that is nearest to this position on that world, and how far it is. */
export function nearest(pos,body){
  if(!body)return null
  const here=add(pos,body.pos,-1);let best=null
  for(const s of rows)if(s.body===body.id){const d=len(add(here,s.aim,-1));if(!best||d<best.d)best={s,d}}
  return best&&{id:best.s.id,metres:Math.round(best.d*1e6)}
}
// PERI_RING_SIDES=1: eight points around the shaft of the elevator, all looking at the middle of the ring. A trip there gets the one
// whose side of the ring has the most light of both suns from arrival (15 s) to two minutes later. Whoever sets out again within two
// minutes gets the same one. An eclipse darkens all eight alike.
const ringSides=process.env.PERI_RING_SIDES==='1'?[[10616713.312,11423338.970,-10616713.312],[10577904.747,11437754.783,-10639904.746],
  [10546212.581,11472557.635,-10633893.822],[10540201.657,11507360.487,-10602201.657],[10563393.091,11521776.300,-10563393.091],
  [10602201.657,11507360.487,-10540201.657],[10633893.822,11472557.635,-10546212.581],[10639904.746,11437754.783,-10577904.747]].map(e=>e.map(v=>v*1e-6)):null
const ringAim=[10578265.139e-6,11459787.234e-6,-10578265.139e-6],lastSide=new WeakMap()
// An entry of more-places.json may name several spots, the best one first ("days"). A trip goes to the first of them that has a sun more than
// 14 degrees high from arrival (15 s) to two minutes later; if none has, to the one with the most light. The same one again within two minutes.
const lastDay=new WeakMap()
// One of many: a spot in daylight that this pilot has not seen yet; when he has seen them all, from the beginning. Clicked again on the way there it stays the same.
const seenBy=new WeakMap()
// Another world before a sun is an eclipse: that sun does not count as daylight at the spot.
const worldSize=[1e7,1.6e7,1.42e6,1.4e7,1.1e7]
function shades(body,t,p=position(body,t)){return worldSize.flatMap((r,o)=>{if(o===body)return [];const c=position(o,t).center,d=c.map((v,i)=>v-p.center[i]);return [{r,at:p.local.map(f=>dot(f,d))}]})}
function covers(w,eye,sun,margin=0){
  const x=w.at[0]-eye[0],y=w.at[1]-eye[1],z=w.at[2]-eye[2],along=x*sun[0]+y*sun[1]+z*sun[2]
  if(along<=0)return false
  const a=x-sun[0]*along,b=y-sun[1]*along,c=z-sun[2]*along
  return Math.sqrt(a*a+b*b+c*c)<w.r+margin*along
}
// Read the active Pelagos volume once per command. Use the same two
// levels and density weights as airflow::surface. The pressure grid
// suggests broken cloud, but cannot resolve individual patches of sand.
let pelagos
export function observePelagos(read){pelagos=read}
function cloudLight(up,pic){
  if(!(pic?.body?.length>=161*80*18*4))return 0
  const x=(.5+Math.atan2(up[0],up[2])/(2*Math.PI))*160
  const y=(.5+Math.asin(up[1])/Math.PI)*79
  const i=Math.min(159,Math.floor(x)),j=Math.min(78,Math.floor(y))
  const mix=(a,b,f)=>a+(b-a)*f
  const byte=q=>pic.past?mix(pic.past[q],pic.body[q],pic.weight):pic.body[q]
  function sample(height,channel=0){
    const z=(height-4)*(17/30),k=Math.floor(z)
    const row=index=>mix(byte(index),byte(index+4),x-i)
    const plane=k=>{
      const at=(i+161*(j+80*k))*4+channel
      return mix(row(at),row(at+161*4),y-j)
    }
    return mix(plane(k),plane(k+1),z-k)/255
  }
  const cover=.412*sample(10.68)**2+.588*sample(15.3)**2
  const beam=sample(10.68,1)
  return .14*(4*beam*(1-beam))*smooth(cover/.04)-.36*smooth(cover/.28)*(1-beam)
}
// The survey records visible sand contacts from approach and at eye level.
// Each has a ground normal, range and local skyline sampled around the point.
function reliefEstimate(o,field,lights,others){
  const eye=o.eye,up=eye.map(x=>x/len(eye)),dir=add(o.aim,eye,-1)
  const horizon=add(dir,up,-dot(dir,up)),front=horizon.map(x=>x/len(horizon))
  const right=[front[1]*up[2]-front[2]*up[1],front[2]*up[0]-front[0]*up[2],front[0]*up[1]-front[1]*up[0]]
  const beam=lights.map((s,k)=>{
    const azimuth=20+Math.atan2(dot(s,right),dot(s,front))*(10/Math.PI)
    const n=Math.floor(azimuth)
    return {s,key:others.some(w=>covers(w,eye,s))?0:(k===0?.81:.19),height:dot(s,up),u:4+n%20,v:4+(n+1)%20,f:azimuth-n}
  })
  const a=beam[0]
  let score=0,lit=1
  for(let k=0;k<2;k++){
    let mean=0,second=0,count=0,near=0,rim=0,frontSum=0,frontSq=0,frontCount=0
    for(let i=k*9;i<k*9+9;i++){
      const row=field[i]
      if(!row)continue
      let level=0
      for(const d of beam){
         if(d.key===0||d.height<=0)continue
         const slope=(row[d.u]+(row[d.v]-row[d.u])*d.f)/200
         const open=smooth((d.height-slope)*25+.5)
         level+=d.key*open*Math.max(0,dot(row,d.s))
      }
      const clear=smooth((level-.055)/.17)
      if(i%9<6){
        // A contact six eye heights away is about ten degrees below the horizon.
        near+=clear*Math.min(1,6*(k?1.7:15)/row[3])
        frontSum+=level;frontSq+=level*level;++frontCount
      }else rim+=clear
      mean+=level
      second+=level*level
      ++count
    }
    if(!frontCount)return -10
    mean/=count
    const spread=Math.sqrt(Math.max(0,second/count-mean*mean))
    const texture=Math.sqrt(Math.max(0,frontSq/frontCount-(frontSum/frontCount)**2))
    lit=Math.min(lit,near/6,rim/2)
    score+=(k?.37:.63)*(.85*spread+.95*texture+.13*smooth(mean/.29))
  }
  // Favor light across the view around 22 degrees above the horizon.
  // Both the foreground and the distant ridges must retain lit facets.
  const along=dot(front,a.s),across=dot(right,a.s)
  return score+.25*across**2-.78*Math.abs(a.height-.375)-
         .65*Math.max(0,.66-lit)-.2*Math.max(0,along)-.8*(1-a.key/.81)
}
function reliefOnArrival(site,available,suns,others,time){
  const pic=site.body===0?pelagos?.(time):null
  const scores=available.map(i=>{
    const o=site.days[i],up=o.eye.map(x=>x/len(o.eye))
    const grade=k=>reliefEstimate(o,site.facets[i],suns[k],others[k])
    const lasting=others[2].some(w=>covers(w,o.eye,suns[2][0]))?0:dot(suns[2][0],up)
    // Dry sand inherits its local mineral reflectance. Prefer visible
    // warm grains and broad slip faces over dark ash or coarse gravel.
    const [red,blue,rough]=site.sand[i]
    const sand=.17*smooth((red-blue)/.2)-.9*smooth((.4-red)/.25)-.9*smooth((rough-.03)/.1)
    return sand+.75*grade(0)+.25*grade(1)+.19*smooth(lasting/.2)+cloudLight(up,pic)
  })
  const best=Math.max(...scores)
  return available.filter((_,k)=>scores[k]>=best-.023)
}
// Forecast a continuous interval of daylight from nominal touchdown.
// Keep the longest bright start if no spot gets the whole minute. With
// a slow sky, prefer spots also clear of an eclipse on a shorter approach.
function keepDaylight(site,t,light){
  const rate=skyClock.frame(t+15)?.speed??1
  const radii=site.days.map(o=>len(o.eye)),low=radii.map(()=>1)
  let open=site.days.map((_,i)=>i)
  // Count the first half minute on foot at accelerated rates too,
  // stopping near half a rotation. Flight itself uses real seconds.
  const span=Math.max(site.facets?60:120,Math.min(240,30*rate))
  for(let k=0;k<=span+Math.min(5*rate,60);k+=3){
    const when=t+15+(k<=span?k:span-k)/rate
    const p=position(site.body,when),suns=directions(p),other=shades(site.body,when,p)
    // Samples are at most 1.5 sky seconds away on either side. Allow
    // just over one degree of motion across an occulting limb.
    const next=[]
    for(const i of open){
      const eye=site.days[i].eye
      let best=0
      for(const s of suns){
        const h=dot(eye,s)/radii[i]
        if(h>best&&!other.some(w=>covers(w,eye,s,.022)))best=h
      }
      if(best>0){
        next.push(i)
        low[i]=Math.min(low[i],best)
      }
    }
    if(!next.length)break
    open=next
    if(open.length===1)break
  }
  if(open.length===light.length)return
  const ranked=open.some(i=>light[i]>.25)
  if(site.facets&&10*rate>60&&!ranked)return
  const prior=light.slice()
  light.fill(-3)
  for(const i of open)light[i]=ranked?prior[i]:low[i]
}
function another_(site,t,pilot){
  const kept=pilot&&lastDay.get(pilot)
  const route=pilot?.plan?.town??pilot?.town
  // A fallback from a curved approach must keep its actual bearing,
  // even when a checkpoint restore has recreated the pilot object.
  if(site.facets&&route?.site===site.id&&route.duneView)return {...site,...route.duneView}
  if(kept&&kept.id===site.id&&t>=kept.t&&t-kept.t<20)return kept.site
  // Time to arrival is in flight seconds. Once there, check the
  // next quarter minute and minute of daylight at the current rate.
  const rate=site.facets?(skyClock.frame(t+15)?.speed??1):1
  const times=site.facets?[15,15+15/rate,15+60/rate]:[15,75,135]
  // If ordinary variations in the length of a trip exceed a minute of
  // daylight, also check shorter and longer approaches in flight time.
  if(site.facets&&10*rate>60)for(let s=10;s<=25;s+=30/rate)times.push(s)
  const suns=times.map(s=>directions(position(site.body,t+s))),others=times.map(s=>shades(site.body,t+s))
  const height=(o,i,s)=>dot(o.eye,s)/len(o.eye)-(others[i].some(w=>covers(w,o.eye,s))?2:0)
  const light=site.days.map(o=>site.facets?
    Math.min(height(o,0,suns[0][0]),height(o,1,suns[1][0])):
    Math.min(...suns.map((two,i)=>Math.max(...two.map(s=>height(o,i,s))))))
  if(site.facets){
    if(times.length>3){
      // At the highest rate one trip can span nearly a full rotation.
      // Favor daylight throughout the approach window, with a margin
      // at each end. Taper the contribution within 4 degrees of sunset.
      const window=suns.slice(3)
      const cover=site.days.map(o=>window.reduce((sum,b,k)=>{
        const weight=k===0||k===window.length-1?1.5:1
        return sum+weight*smooth(height(o,k+3,b[0])/.07)
      },0))
      const best=Math.max(...cover)
      if(best>0)for(let i=0;i<light.length;i++)light[i]=cover[i]<best-.35?-2:1
    }
    // Prefer a sun still above the horizon a sky minute after arrival.
    const lasts=site.days.map(o=>height(o,2,suns[2][0])>0)
    if(light.some((h,i)=>h>.25&&lasts[i])){
      for(let i=0;i<light.length;i++)if(!lasts[i])light[i]=-2
    }else if(!light.some(h=>h>.25)){
      // During a planetary eclipse the companion may be the only daylight.
      const star=site.days.some(o=>height(o,0,suns[0][0])>0)?0:1
      for(let i=0;i<light.length;i++)light[i]=height(site.days[i],0,suns[0][star])
    }
  }
  keepDaylight(site,t,light)
  let mine=pilot&&seenBy.get(pilot);if(pilot&&!mine)seenBy.set(pilot,mine=new Map())
  let seen=mine?.get(site.id);if(!seen){seen=new Set();mine?.set(site.id,seen)}
  const lit=light.flatMap((v,i)=>v>.25?[i]:[]);let free=lit.filter(i=>!seen.has(i))
  if(!free.length&&lit.length){const last=[...seen].at(-1);seen.clear();free=lit.filter(i=>i!==last);if(!free.length)free=lit}
  if(free.length>1&&site.facets)free=reliefOnArrival(site,free,suns,others,t)
  let n
  if(free.length){let h=(Math.floor(t*90)^Math.imul((pilot?.id??0)|0,0x9e3779b1))|0;h=Math.imul(h^(h>>>16),0x7feb352d);h=Math.imul(h^(h>>>15),0x846ca68b);n=free[((h^(h>>>16))>>>0)%free.length]}
  else n=light.indexOf(Math.max(...light))
  seen.add(n);const chosen=atSpot(site,site.days[n]);if(pilot)lastDay.set(pilot,{t,id:site.id,site:chosen})
  return chosen
}
function byDay(site,t,pilot){
  if(site.many||site.facets)return another_(site,t,pilot)
  const kept=pilot&&lastDay.get(pilot);if(kept&&kept.id===site.id&&t>=kept.t&&t-kept.t<120)return kept.site
  const suns=[15,75,135].map(s=>directions(position(site.body,t+s)));let best=site.days[0],most=-2
  const light=site.days.map(o=>Math.min(...suns.map(two=>Math.max(...two.map(sun=>dot(o.eye,sun)/len(o.eye))))))
  keepDaylight(site,t,light)
  for(const [i,spot] of site.days.entries()){
    const low=light[i]
    if(low>.25){best=spot;break}
    if(low>most){most=low;best=spot}
  }
  const chosen={...site,eye:best.eye.map(v=>v*1e-6),aim:best.aim.map(v=>v*1e-6)};if(pilot)lastDay.set(pilot,{t,id:site.id,site:chosen})
  return chosen
}
// The walking mine town of Cinder (body 2) goes round once in 6.5 hours, .8 m/s on a round of 3 km radius: where it is follows from the world second alone,
// as in walk-town.hpp. x towards the middle of the round, y up from its hips, z ahead. Whoever sets out again within two minutes gets the same eye.
const walkRound={o:[-619390.372498,-374786.133380,-1228314.551928],e:[-.892900372813147,0,.450254288408387],u:[-.434420293436633,-.262862823298812,-.861499938930821],n:[-.118355113453426,.964833216741307,-.234710312922226]},lastWalk=new WeakMap()
function besideWalker(site,t,pilot){
  const kept=pilot&&lastWalk.get(pilot);if(kept&&t>=kept.t&&t-kept.t<120)return kept.site
  const a=(t+20)*.8/3000,s=Math.sin(a),c=Math.cos(a),turn=(x,y,z)=>add(add(add([0,0,0],walkRound.e,z*c-x*s),walkRound.u,y),walkRound.n,-x*c-z*s)
  const at=(x,y,z)=>add(add(walkRound.o,turn(x-3000,y+205,z)),[0,0,0]).map(v=>v*1e-6)
  const v=pilot?.visitLight,from=v&&(v[0]===0||v[0]===2)?v[1]:0,suns=k=>directions(position(2,t+12+from+k)),high=k=>{const [p,q]=suns(k).map(d=>dot(d,walkRound.u));return Math.max(p,.65*q)}
  const clear=k=>{for(let i=0;i<=93;i+=3)if(high(k+i)<=0)return false;return true}      // the hour of the arrival, by the rule of fixedDay in flight.mjs
  let hour=0;if(!(high(0)>=.08&&clear(0))){let top=-1e9;for(let i=1;i<49;i++){const k=3*Math.round(i*494/144),h=high(k),g=.2*(high(k+3)>h)-Math.abs(h-.47);if(h>0&&g>top&&clear(k)){top=g;hour=k}}}
  const light=[0,20,40,60].flatMap(k=>suns(hour+k)).filter(v=>dot(v,walkRound.u)>.03)
  let best=null,most=-1
  for(const [x,z] of [[-1000,1200],[1000,1200],[-1000,-1200],[1000,-1200]]){
    const o=turn(x,400,z),l=len(o),sum=light.reduce((q,v)=>q+Math.max(0,dot(o,v)/l),0)*(z>0?1.15:1)
    if(sum>most+1e-9){most=sum;best={...site,eye:at(x,400,z),aim:at(x*.016,-90,z>0?120:-60)}}
  }
  if(pilot)lastWalk.set(pilot,{t,site:best})
  return best
}
export function sunny(site,t,pilot){
  if(site?.id==='walk-town'&&Number.isFinite(t))return besideWalker(site,t,pilot)
  if(site?.days&&Number.isFinite(t))return byDay(site,t,pilot)
  if(!ringSides||site?.id!=='elevator-ring'||!Number.isFinite(t))return site
  const kept=pilot&&lastSide.get(pilot);if(kept&&t>=kept.t&&t-kept.t<120)return kept.site
  const n=len(ringAim),shaft=ringAim.map(v=>v/n);let best=site.eye,most=-1
  const suns=[15,75,135].flatMap(s=>sunsAt(t+s))
  for(const eye of ringSides){
    const o=add(eye,shaft,-dot(eye,shaft)),l=len(o),light=suns.reduce((a,sun)=>a+Math.max(0,dot(o,sun)/l),0)
    if(light>most+1e-9){most=light;best=eye}
  }
  const chosen={...site,eye:best,aim:ringAim};if(pilot)lastSide.set(pilot,{t,site:chosen})
  return chosen
}
// PERI_SITES_SOLID="gorge": places whose floors and walls the flight code knows. All others say that they are a view from the ship.
const solid=new Set((process.env.PERI_SITES_SOLID||'').split(',').map(s=>s.trim()).filter(Boolean))
const page=JSON.stringify(rows.map(({id,name,note,text,body,shortcut,needs})=>{
  const category=/^Nature\b/.test(note)?'Nature':/^(Sky|On board|Orbit|Planet rings)\b/.test(note)?'Space':'Places'
  const tags=[shortcut,needs?.trees&&'trees',needs?.coast&&'beach coast',needs?.river&&'river',needs?.sand&&'sand'].filter(Boolean)
  return {id,name,note,text,body,shortcut,category,tags,ship:!solid.has(id)}
}))
export function serve(path,res){
  if(grouped&&path==='/kinds.json'){
    let body='[]';try{body=kindList(rows,solid)}catch(e){console.error('Grouped menu off:',e.message)}
    res.setHeader('Content-Type','application/json');res.end(body);return true
  }
  if(path!=='/sites.json')return false
  res.setHeader('Content-Type','application/json');res.end(page);return true
}
// The arrival as the town route of flight.mjs wants it. Several pilots hang 32 m apart above each other.
const atSpot=(site,o)=>({...site,eye:o.eye.map(v=>v*1e-6),aim:o.aim.map(v=>v*1e-6)})
// The place once for each of its spots.
export const atEach=site=>[site,...(site.days??[]).map(o=>atSpot(site,o))]
// height(direction,altitude): the game's own ground or water; an eye below it is lifted, never left inside.
export function visit(s,body,slot,height){
  const by=slot>0&&s.beside?.[slot-1]           // side by side: metres from the first ship's eye, the same look
  if(by)return {...visit({...s,beside:null,eye:add(s.eye,by,1e-6),aim:add(s.aim,by,1e-6)},body,0,height),beside:true}
  const r=len(s.eye),up=s.eye.map(v=>v/r)
  let h=r-body.radius
  if(!s.floats)h=Math.max(h,height(up)+12e-6)
  h+=(s.down?-1:1)*slot*32e-6                   // down: the queue hangs below the first ship, away from the side where the ways lead out
  const wish=up.map(v=>v*(body.radius+h)*1e6),view=add(s.aim,s.eye,-1),spot=s.floats?wish:freeSpot(wish,view.map(v=>v/len(view)),body,n=>(body.radius+height(n))*1e6+12),moved=add(spot,wish,-1)
  const eye=add(body.pos,spot,1e-6)
  // Separate approach bearings even when several pilots request the same
  // place on the same tick. The last leg converges on the original sightline.
  const a=slot*Math.PI*(3-Math.sqrt(5)),lon=Math.atan2(up[0],up[2]),x=Math.sin(lon),z=Math.cos(lon)
  const east=[z,0,-x],north=[-up[1]*x,Math.hypot(up[0],up[2]),-up[1]*z]
  const lane=160e-6*Math.sqrt(slot)
  const entry=add(add(eye,east,lane*Math.cos(a)),north,lane*Math.sin(a))
  return {id:s.id,site:s.id,body:body.id,eye,aim:add(add(body.pos,s.aim),moved,1e-6),up,entry,
    ...(s.facets?{duneView:{eye:s.eye,aim:s.aim}}:null),...(s.beside?{beside:true}:null),route:body.radius+h+Math.max(.021+slot*32e-6-h,.012)}
}
// Near a floating place the ground is far below, so free flight would be far too fast, and the rings would carry the pilot away.
// Speed follows the distance to what he looks at. Not by the nearest planet: high on the elevator that is already the moon.
// same(id): is that planet in the pilot's chart? Returns {speed, still 0..1} or null
export function calm(pos,bodies,same){
  let out=null
  for(const s of rows)if(s.floats&&same(s.body)){
    const at=add(pos,bodies[s.body].pos,-1),near=(s.radius+12000)*1e-6
    const d=Math.min(len(add(at,s.aim,-1)),len(add(at,s.eye,-1))+.3*near)
    if(d>near*8)continue
    const speed=60e-6+.25*d+4*Math.max(0,d-2*near),still=1-smooth((d-near*3)/(near*5))
    if(!out||speed<out.speed)out={speed,still}
  }
  return out
}

// Whoever arrives hangs free: no trunk, crown or wall near his eye or on the first metres of his view. Woods, dunes and towns change, the lists of spots do not:
// where something stands there now, the nearest free spot takes its place, with the same look. In metres from the planet's middle.
const NEAR=4,AHEAD=10,REACH=40,SLOPE=Math.tan(25*Math.PI/180),freeSpots=new Map()
// How far a point is from the bark and the leaves of a tree. The crown is the widest that the form of its kind reaches; each drawn one is a little smaller.
function treeGap(q,{segments,height,type,base,top,up}){
  let gap=Infinity
  for(const {a,b,r0,r1} of segments){const v=add(b,a,-1),w=add(q,a,-1);gap=Math.min(gap,len(add(w,v,-clamp(dot(w,v)/dot(v,v))))-Math.max(r0,r1))}
  const pine=type<.266,fan=type>.81,rise=dot(add(q,base,-1),up)/height,from=pine?.12:fan?.7:.3,axis=add(base,add(top,base,-1),Math.max(0,rise)/.922),off=add(q,axis,-1)
  const wide=height*.955*(pine?.178*1.23*clamp((1.05-rise)/.9):fan?.371*1.071:.307*1.12)
  const beside=len(add(off,up,-dot(off,up)))-wide,over=Math.max(from-rise,rise-1.05)*height
  return Math.min(gap,Math.max(beside,over))
}
function open(q,look,trees,body){
  const up=q.map(v=>v/len(q));let near=civGap(q,body.id,NEAR)
  if(near?.gap>1.5&&dot(near.normal,up)>.7)near=civGap(add(q,up,NEAR+.1-near.gap),body.id,NEAR)       // the floor he stands over is no wall: ask again from where it is out of reach
  if(near||(civWay(q,body.id,look,AHEAD)??AHEAD)<AHEAD)return false
  for(const tree of trees){if(treeGap(q,tree)<NEAR)return false;for(let d=2;d<=AHEAD;d+=2)if(treeGap(add(q,look,d),tree)<.5)return false}
  return true
}
// eye: metres; level(direction): the lowest an eye may be there, metres from the middle
export function freeSpot(eye,look,body,level){
  const key=eye.join();if(freeSpots.has(key))return freeSpots.get(key)
  const up=eye.map(v=>v/len(eye)),woods=(at,range)=>body.id===0?trunksNear(at,range):[];let found=eye
  if(!open(eye,look,woods(eye,AHEAD+12),body)){
    const flat=add(look,up,-dot(look,up)),ahead=len(flat)>1e-6?flat.map(v=>v/len(flat)):[up[1],-up[0],0].map(v=>v/Math.hypot(up[0],up[1]))
    const side=[up[1]*ahead[2]-up[2]*ahead[1],up[2]*ahead[0]-up[0]*ahead[2],up[0]*ahead[1]-up[1]*ahead[0]]
    let trees,wide=0
    search:for(let d=1;d<=REACH;d+=1){
      if(d>wide)trees=woods(eye,(wide=Math.min(REACH,wide*2||10))+AHEAD+12)
      for(let k=0;k<16;k++){
        const w=k*Math.PI/8,at=add(add(eye,ahead,d*Math.cos(w)),side,d*Math.sin(w)),n=at.map(v=>v/len(at)),here=level(n),q=n.map(v=>v*Math.max(len(eye),here))
        if([ahead,side].every(e=>Math.abs(level(add(n,e,2/len(eye)))-here)<2*SLOPE)&&open(q,look,trees,body)){found=q;break search}
      }
    }
  }
  freeSpots.set(key,found);return found
}
