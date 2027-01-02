# Things we use from others

Add a line before you commit anything that is not ours, or publish pictures made from it.

| What | Where from | Licence | Used in |
| --- | --- | --- | --- |
| Reflectance of rocks, minerals, sands, snow, lichens and leaves; only derived colours are kept here | [USGS Spectral Library 7](https://doi.org/10.5066/F7RR1WDJ), Kokaly and others 2017 | Public domain (US government) | `planets/materials/table.hpp` |
| How much light ice absorbs, three numbers | Warren and Brandt 2008, Journal of Geophysical Research 113 | Published facts | `planets/materials/material.hpp` |
| x264, H.264 encoder | Ubuntu 24.04 package `libx264-dev` 0.164, https://www.videolan.org/developers/x264.html | GPL 2 or later. Linked, not copied here | `platform/stream`, `game/stream` |
| Terrain Tiles (elevation and sea floor of Earth) | [Registry of Open Data](https://registry.opendata.aws/terrain-tiles/) | [Many open sources, credit asked](https://github.com/tilezen/joerd/blob/master/docs/attribution.md) | `planets/check`, downloaded on VMs, not in Git |
| Copernicus DEM GLO-30 | [Registry of Open Data](https://registry.opendata.aws/copernicus-dem/) | Free with credit: © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018, provided under COPERNICUS by the European Union and ESA | `planets/check`, downloaded on VMs, not in Git |
| USGS 3DEP, 1 m laser scans | [USGS](https://www.usgs.gov/3d-elevation-program) | Public domain | `planets/check`, downloaded on VMs, not in Git |
| Moon height map, LRO LOLA, 118 m | [USGS Astrogeology](https://astrogeology.usgs.gov/search/map/moon_lro_lola_dem_118m) | Public domain | `planets/check`, downloaded on VMs, not in Git |
| Mars height map, MGS MOLA, 463 m | [USGS Astrogeology](https://astrogeology.usgs.gov/search/map/mars_mgs_mola_dem_463m) | Public domain | `planets/check`, downloaded on VMs, not in Git |
| swissALTI3D, ground at 2 m | [swisstopo](https://www.swisstopo.admin.ch/en/height-model-swissalti3d) | Open data, name the source: "© swisstopo" | Snow check; not in the repository |
| Sentinel-2 pictures | [AWS open data](https://registry.opendata.aws/sentinel-2-l2a-cogs/) | Free, name the source: "Contains modified Copernicus Sentinel data" | Snow check; not in the repository |
| Scanned grounds to compare our pictures with. Not in the repository | [Poly Haven](https://polyhaven.com/license) | CC0 | Pictures of `planets/materials` |
| How rough broken surfaces are at each size, one number | Bouchaud 1997, Journal of Physics: Condensed Matter 9 | Published fact | `planets/materials/shapes.hpp` |
| How steep the dust of the Moon is at millimetres to centimetres, one number | Helfenstein and Shepard 1999, Icarus 141 | Published fact | `planets/materials/material.hpp` |
| Photos of a birch, an oak, a spruce and oat grass, by AnRo0002 | Wikimedia Commons: 20160816Betula pendula1, 20250806Quercus robur, 20130816Picea abies, 20170609Arrhenatherum elatius | CC0 | Comparison pictures in the gallery. Not in this repository |
| Coefficients of the lunar crater production function and chronology | Neukum, Ivanov and Hartmann 2001 | Published facts, cited | `planets/simulate/impacts.hpp` |
| How much brighter lunar dust gets with the sun behind the eye; how far lava and highland dust mix; shapes of small craters in loose dust | Sato and others 2014; Li and Mustard 2000; Quaide and Oberbeck 1968 | Published facts | `game/scene/render/lunar.hpp`, `cinder.hpp`, `planets/live/cinder-map.cpp` |
| Lunar elevation: LOLA `LDEM_16`, SLDEM2015, LROC narrow-angle models of Apollo 11 and 16 | NASA Planetary Data System, MIT, Arizona State University | Public domain, credit asked: NASA/GSFC/MIT/Arizona State University | Only to compare with. Not in the repository |
| Ground photos of known size | [Poly Haven](https://polyhaven.com/license) | CC0 | `planets/check/photos.py`, downloaded on VMs to compare with, not in Git |
| NAIP air photos | [USGS](https://www.usgs.gov/centers/eros/science/usgs-eros-archive-aerial-photography-national-agriculture-imagery-program-naip) | Public domain | `planets/check`, downloaded on VMs, not in Git |
| Sentinel-2 pictures, 10 m | [Copernicus](https://sentinels.copernicus.eu/web/sentinel/terms-conditions) | Free with credit: contains modified Copernicus Sentinel data | `planets/check`, downloaded on VMs, not in Git |
| Blue Marble | [NASA](https://earthobservatory.nasa.gov/features/BlueMarble) | Public domain | `planets/check`, downloaded on VMs, not in Git |
| Pictures of the whole Earth in daylight from the EPIC camera on DSCOVR, and cloud pictures of NASA Worldview | [EPIC](https://epic.gsfc.nasa.gov/), [Worldview](https://worldview.earthdata.nasa.gov/) | Public domain | Only looked at beside the clouds of `planets/simulate/globe_air.cpp`, not in Git |
| Cassini map of Jupiter PIA07782 and other pictures of Jupiter and Saturn, to compare with. Not in the repository | [NASA Photojournal](https://photojournal.jpl.nasa.gov/catalog/PIA07782) | Free to use, name the source: NASA/JPL/Space Science Institute | Pictures of `planets/check/gas.py` |
| Clang and LLVM 23.1.8 | https://github.com/llvm/llvm-project/releases | Apache-2.0 with LLVM exceptions | `ports/cpp`, installed on VMs, not copied here |
| FTLC 0.5.7 | https://ftlc.sh | None stated on its site or in the program. Used as a compiler only | `ports/ftlc`, same |
| Mathematical functions of glibc 2.39 | https://ftp.gnu.org/gnu/glibc/ | LGPL-2.1 or later | `ports/ftlc/maths.py`, fetched when the benchmark's player is built, changed there, not copied here. Only in that program |
| Doug Lea's malloc 2.8.6 | https://gee.cs.oswego.edu/pub/misc/malloc.c | MIT-0 | `ports/ftlc/build.py`, fetched when the benchmark's player is built, not copied here. Only in that program |
| Odin dev-2026-12a | https://github.com/odin-lang/Odin | zlib | `ports/odin`, same |
| Blood 0.0.28 | https://github.com/anomalyco/blood | MIT | `ports/blood`, same |
| Rattle | https://github.com/anthropics/rattle | Apache-2.0 | `ports/rattle`, built on a VM, not copied here |
| ETOPO 2022, heights of Earth at 60 s | [NOAA NCEI](https://www.ncei.noaa.gov/products/etopo-global-relief-model) | Public domain | `planets/check/climate.py`, `planets/simulate/crust.py`, downloaded on VMs, not in Git |
| WorldClim 2.1, rain and warmth by month | [WorldClim](https://worldclim.org/data/worldclim21.html), Fick and Hijmans 2017 | Free for research and other use that does not pass the data on | Same: only compared with, never in the game or in Git |
| Snow charts of the northern half, IMS, 2012-2016 | [NSIDC G02156](https://nsidc.org/data/g02156), U.S. National Ice Center | Free with credit | `planets/check/snow_months.py`, downloaded on VMs, not in Git |
| GPCP rain, NCEP/NCAR winds and warmth, 1991-2020 | [NOAA PSL](https://psl.noaa.gov/) | Free with credit | Same |
| GRUN v1, runoff of the land 1902-2014 | [figshare](https://doi.org/10.6084/m9.figshare.9228176), Ghiggi and others 2019 | No licence named on its page | `planets/check/runs_off.py`: only compared with on VMs, never in the game or in Git |
| CAMELS, 671 gauged rivers of the USA | [Zenodo](https://doi.org/10.5065/D6MW2F4D), Addor and others 2017 | CC BY 4.0 | Same |
| Ecoregions 2017 | [RESOLVE](https://ecoregions.appspot.com/) | CC BY 4.0 | `planets/plants/earth.py`, with WorldClim: test of the plant rule on a VM, not in Git |
| 3DEP elevation, 1 m and 10 m | [USGS](https://www.usgs.gov/3d-elevation-program) | Public domain | `planets/check/refined.cpp`, `planets/check/shapes.py`, downloaded on VMs to compare our land with, not in Git |
| Player-selected color palettes | [Lospec palette API](https://lospec.com/palettes/api) | Credits come from each palette listing. The game fetches only the palette selected by the player. No Lospec palette is bundled. | Browser storage in `game/page/paint.js` |
