import assert from 'node:assert/strict'
import {CameraTeams} from '../server/camera-teams.mjs'

const p=new CameraTeams(),a={},b={},both=[a,b],none=[undefined,undefined]
let t=0
function sample(c,cpu,n=5){
  const v=p.view(c)
  while(n-->0)p.drawn(v,cpu,++t)
}
function check(expected,players=both,count=12){
  p.update(players,count,t)
  assert.deepEqual(both.map(c=>p.limit(c)),expected)
}
sample(a,10)
sample(b,22,4)
check(none)
sample(b,22,1)
check([4,8])
check([4,8],[b,a])
sample(a,800,1)
check([4,8])
sample(b,17)
check([4,8])
sample(b,14)
check(none)
sample(b,17)
check(none)
sample(b,30)
check([4,9],both,13)
check(none,both,5)
check(none,[a])
check(none,[a,b,{}])
for(const opt of [{vms:{wish:[1,6]}},{pause:true},{surround:true}]){
  Object.assign(a,opt)
  check(none)
  delete a[Object.keys(opt)[0]]
  check([4,8])
}
const old=p.view(b)
p.view(b,true)
for(let i=0;i<5;i++)p.drawn(old,100,++t)
check(none)
sample(b,25)
check([4,8])
sample(a,70)
check(none)
check([8,4])
t+=2501
check(none)
sample(b,30)
sample(a,80,4)
check(none)
sample(a,NaN)
check(none)
sample(a,80,1)
check([8,4])
sample(a,30)
check(none)
