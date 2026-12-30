# Shared resources

Check the licence of anything you copy, and list it in [THIRD-PARTY.md](THIRD-PARTY.md).

## In this repository

| What | Where |
| --- | --- |
| The 51 places of the previous game, with planet and kind | [`content/places.json`](../content/places.json) |
| The 254 flights of the previous benchmark: 250 of 30 s, 4 of 5 minutes | [`benchmark/old-scenarios.json`](../benchmark/old-scenarios.json) |
| Flies the live game in Chrome and measures shown pictures and gaps | [`tools/fly.mjs`](../tools/fly.mjs) |
| Puts a picture in the gallery | [`tools/show`](../tools/README.md) |
| Planet sizes, units and the 24 distances | [`contracts/planet-state.md`](../contracts/planet-state.md) |

## Engine

| Topic | Source |
| --- | --- |
| Detail tree of triangle clusters | Karis and others, "A Deep Dive into Nanite", [SIGGRAPH 2021 course](https://advances.realtimerendering.com/s2021/index.html). Clusters and simplification: [meshoptimizer](https://github.com/zeux/meshoptimizer) |
| Voxels | Laine and Karras, [Efficient Sparse Voxel Octrees](https://research.nvidia.com/publication/2010-02_efficient-sparse-voxel-octrees) |
| Drawing triangles and skipping hidden ones on CPUs | [Masked Occlusion Culling](https://github.com/GameTechDev/MaskedOcclusionCulling) |
| Ray tracing on CPUs | [Embree](https://github.com/embree/embree) |
| Wide vector code | [ispc](https://ispc.github.io/), [Intel intrinsics guide](https://www.intel.com/content/www/us/en/docs/intrinsics-guide/index.html), [uops.info](https://uops.info/table.html), [Agner Fog's manuals](https://www.agner.org/optimize/) |
| Air and sky | [Bruneton](https://ebruneton.github.io/precomputed_atmospheric_scattering/), [Hillaire](https://github.com/sebh/UnrealEngineSkyAtmosphere) |
| Light and materials | [Physically Based Rendering](https://www.pbr-book.org/), [measured material values](https://physicallybased.info/) |
| Splats, suggested by the user | [mote](https://github.com/3merillon/mote) |

## Planets

| Topic | Source |
| --- | --- |
| Earth elevation | [Copernicus DEM](https://registry.opendata.aws/copernicus-dem/), [Terrain Tiles](https://registry.opendata.aws/terrain-tiles/), [OpenTopography](https://opentopography.org/) (down to centimetres), [USGS 3DEP](https://www.usgs.gov/3d-elevation-program) |
| Sea floor | [GEBCO](https://www.gebco.net/) |
| Moon and Mars | [SLDEM2015](https://pgda.gsfc.nasa.gov/products/54), [USGS Astrogeology](https://astrogeology.usgs.gov/search), HiRISE elevation models |
| Plates | [GPlates](https://www.gplates.org/) |
| Rivers and erosion | [FastScape](https://fastscape.org/), [Landlab](https://landlab.csdms.io/). Cordonnier and others, "Large Scale Terrain Generation from Tectonic Uplift and Fluvial Erosion" (2016) |
| Terrain together with plants | Cordonnier and others, "Authoring Landscapes by Combining Ecosystem and Terrain Erosion Simulation" (2017) |
| Whole planets | Cortial and others, "Procedural Tectonic Planets" (2019) |
| Climate | [Isca](https://github.com/ExeClim/Isca) (planets unlike Earth), [climlab](https://climlab.readthedocs.io/), [WorldClim](https://worldclim.org/) (real climate to compare with) |
| Glaciers | [OGGM](https://oggm.org/) |
| Colours of real minerals, soils, snow and plants | [ECOSTRESS spectral library](https://speclib.jpl.nasa.gov/), [USGS Spectroscopy Lab](https://www.usgs.gov/labs/spectroscopy-lab) |
| Photos from space to compare with | [NASA images](https://images.nasa.gov/), [Earth Observatory](https://earthobservatory.nasa.gov/) |
| Scanned ground and rock, free to use | [Poly Haven](https://polyhaven.com/license) |

## Platform, benchmark and languages

| Topic | Source |
| --- | --- |
| Video in the browser | [WebCodecs](https://w3c.github.io/webcodecs/), [x264](https://code.videolan.org/videolan/x264), [FFmpeg H.264 guide](https://trac.ffmpeg.org/wiki/Encode/H.264) |
| Exchange format for city geometry | [glTF 2.0](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html) |
| Languages | [Odin](https://odin-lang.org/docs/), [FTLC](https://ftlc.sh), [Rattle](https://github.com/anthropics/rattle), [Blood](https://blood-lang.org/) |
| Secret scanning | [gitleaks](https://github.com/gitleaks/gitleaks) |
| VMs | `boat --help` and `boat <command> --help` |
