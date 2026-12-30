// holes.mjs   tells a page which cells of a picture hold only a smooth colour, because no picture kept here has that place: mostly places the strip's own machine drew itself, so the page does have them, in its last picture.
// Text message on the first connection: {"holes":{"frame":N,"cells":[...]}}, cell = row*60+column of 32 x 8 pixels in the 1920 x 1080 picture. Only to pages that say holes:1.
export const pages=new Map(),counts={told:0,cells:0,noPage:0}
export function tellHoles(part,cells){
  counts.cells+=cells.length;const s=pages.get(part.who)?.socket;if(s?.readyState!==1||part.frame===undefined){counts.noPage++;return}
  counts.told++;s.send(JSON.stringify({holes:{frame:part.frame,cells}}))
}
