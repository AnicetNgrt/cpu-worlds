#pragma once
#include <array>
#include <tuple>

// A separable field carries the part of its distribution that is below
// the resolving power of the receiver. The response is the same callable
// as at a point. Every argument contributes its own moments, including
// an argument whose mean has already vanished.
namespace peri::footprint {
template<class T> struct FieldMoment {
    T mean,variance;
};

// Paired samples on the principal axes integrate all polynomials through
// degree three for independent symmetric fluctuations. A nonlinear response
// is a quadrature estimate, not the response to the mean of the inputs.
// root and occupied handle both scalars and packets of rays.
template<class Root,class Any,class Response,class T,class... Rest>
inline auto resolveFields(Root root,Any occupied,Response response,
                          FieldMoment<T> first,Rest... rest){
    constexpr int n=1+sizeof...(rest);
    const std::array<FieldMoment<T>,n> fields{first,rest...};
    std::array<T,n> x{first.mean,rest.mean...};
    T total=first.variance;
    ((total=total+rest.variance),...);
    if(!occupied(total))return std::apply(response,x);
    const auto pair=[&](int i){
        const T width=root(fields[i].variance*float(n));
        x[i]=fields[i].mean-width;
        auto left=std::apply(response,x);
        x[i]=fields[i].mean+width;
        auto right=std::apply(response,x);
        x[i]=fields[i].mean;
        return left+right;
    };
    auto sum=pair(0);
    for(int i=1;i<n;++i)sum=sum+pair(i);
    return sum*(.5/double(n));
}
}
