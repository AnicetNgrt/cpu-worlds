#pragma once
#include <atomic>

namespace peri::landplants {
// Renderers may be at different seasons even while drawing the same
// terrain. Keep the last published date for background work only.
inline std::atomic<double> date{0.};
inline thread_local const double* boundDate=nullptr;
struct DateScope {
    const double solar;
    const double* previous;
    explicit DateScope(double t):solar(t),previous(boundDate){
        if(!previous)date.store(t,std::memory_order_relaxed);
        boundDate=&solar;
    }
    ~DateScope(){boundDate=previous;}
    DateScope(const DateScope&)=delete;
    DateScope& operator=(const DateScope&)=delete;
};
inline double currentDate(){return boundDate?*boundDate:date.load(std::memory_order_relaxed);}
}
