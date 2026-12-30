// jumpheat.mjs   how much of the learnt cost map a new picture makes worthless: 0 = nothing (camera at rest), 1 = all (another place). Pure calculation. (cfg.poly.fresh, off by default)
// Before, only the difference of the times decided, with a threshold no change of place reached: a jump to another place differs by about .29 and wiped 23 %, so the first new picture counted for 1/19
// and the plan stayed bad for more than ten pictures. Now the camera says it, and the times are measured against how much they differ anyway when nothing moves.
/** s: state kept per player {noise}. apart: |new - known| / (new + known) over the cells seen, 0..1. step: [metres, change of direction] of the camera between the last two pictures learnt, or null. */
export function freshness(s,apart,step,o={}){
  const usual=s.noise??=o.noise??.13,rest=!!step&&step[0]<.03&&step[1]<5e-4
  const camera=step?Math.min(1,step[0]/(o.metres??20)+step[1]/(o.turn??.25)):0
  const times=Math.min(1,Math.max(0,(apart/usual-(o.over??1.6))/(o.within??1)))
  const f=Math.max(camera,times);if(rest||!step&&times===0)s.noise=Math.min(.2,Math.max(.08,usual+.1*(Math.min(apart,1.5*usual)-usual)))
  s.last=f;return f
}
