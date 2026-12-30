// Include after world-state.hpp at global scope. One binder call per draw.
// Field::activate runs only with render jobs drained. The worker must keep
// those four vectors per channel immutable until peri_rt_draw returns.
#ifndef PERI_RT_WEATHER_81
#define PERI_RT_WEATHER_81
extern "C" int peri_rt_weather(void*, const void*);
namespace peri_weather81 {
struct Epoch {
    const uint32_t *current,*past,*column,*older;
    uint32_t words,prior,columns,previousColumns,active,previous;
    float start,inverse;
};
struct Fields {Epoch c0,c1;};
static_assert(sizeof(Epoch)==64 && alignof(Epoch)==8 && sizeof(Fields)==128);
inline Epoch published(int channel) {
    const auto& f=atmosphere::fields[channel];
    if(!f.valid())return {};
    const bool giant=channel==1;
    const bool use=!giant||(f.hasDecks()&&atmosphere::OpticalColumns::enabled());
    const auto &column=giant?f.optical.current:f.column;
    const auto &older=giant?f.optical.past:f.pastColumn;
    const bool prior=!f.past.empty();
    return {f.current.data(),prior?f.past.data():nullptr,
            use?column.data():nullptr,use&&prior?older.data():nullptr,
            uint32_t(f.current.size()),uint32_t(f.past.size()),
            use?uint32_t(column.size()):0u,use&&prior?uint32_t(older.size()):0u,
            f.active,f.previousActive,f.start,f.inverse};
}
}
inline bool peri_bind_weather(void* worker) {
    const peri_weather81::Fields fields{peri_weather81::published(0),peri_weather81::published(1)};
    return peri_rt_weather(worker,&fields)==1;
}
#endif
