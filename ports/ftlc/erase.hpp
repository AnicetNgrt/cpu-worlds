#pragma once
// FTLC reaches a function through a pointer only if both sides name exactly the same types. The towns have types of their own,
// see OWN in build.py. So between them and the part that chooses among them every reference and pointer goes as a void*.
#include <memory>
#include <new>
#include <type_traits>
#include "place.hpp"
namespace ftl_erase {
template<class T> struct Flat {
    using type = T;
    static T out(T v) { return v; }
    static T in(T v) { return v; }
};
template<> struct Flat<void> {
    using type = void;
};
template<class T> struct Flat<T&> {
    using type = void*;
    static void* out(T& v) { return const_cast<void*>(static_cast<const volatile void*>(std::addressof(v))); }
    static T& in(void* v) { return *static_cast<T*>(v); }
};
template<class T> struct Flat<T*> {
    using type = void*;
    static void* out(T* v) { return const_cast<void*>(static_cast<const volatile void*>(v)); }
    static T* in(void* v) { return static_cast<T*>(v); }
};
template<class T> struct Flat<std::shared_ptr<T>> {
    using type = std::shared_ptr<const void>;
    static type out(std::shared_ptr<T> v) { return v; }
    static type in(type v) { return v; }
};
template<class T> struct Shared : std::false_type {};
template<class T> struct Shared<std::shared_ptr<T>> : std::true_type {};
// The town's side: As<&function, town, seen>::go. An object of a town's own type is returned into memory of the caller.
template<class T> constexpr bool own = std::is_class_v<T> && !Shared<T>::value;
template<auto F, int town, bool seen, class = void> struct As;
template<class R, class... A, R (*F)(A...), int town, bool seen> struct As<F, town, seen, std::enable_if_t<!own<R>>> {
    static typename Flat<R>::type go(typename Flat<A>::type... a) {
        if constexpr (seen) ftl_place::seen(town);
        const ftl_place::At here(town);
        if constexpr (std::is_void_v<R>) F(Flat<A>::in(a)...);
        else return Flat<R>::out(F(Flat<A>::in(a)...));
    }
};
template<class R, class... A, R (*F)(A...), int town, bool seen> struct As<F, town, seen, std::enable_if_t<own<R>>> {
    static void go(void* to, typename Flat<A>::type... a) { const ftl_place::At here(town); new (to) R(F(Flat<A>::in(a)...)); }
};
// The other side: a cast to Call<type of the function pointer> in the place of one to that type.
template<class F, class = void> struct Call;
template<class R, class... A> struct Call<R (*)(A...), std::enable_if_t<own<R>>> {
    void (*f)(void*, typename Flat<A>::type...);
    explicit Call(void* to) : f((void (*)(void*, typename Flat<A>::type...))to) {}
    R operator()(A... a) const {
        union Room { char none; R it; Room() {} ~Room() {} } room;
        f(&room.it, Flat<A>::out(a)...);
        R it = room.it;
        room.it.~R();
        return it;
    }
};
template<class R, class... A> struct Call<R (*)(A...), std::enable_if_t<!own<R>>> {
    typename Flat<R>::type (*f)(typename Flat<A>::type...);
    explicit Call(void* to) : f((typename Flat<R>::type (*)(typename Flat<A>::type...))to) {}
    explicit operator bool() const { return f; }
    R operator()(A... a) const {
        if constexpr (std::is_void_v<R>) f(Flat<A>::out(a)...);
        else return Flat<R>::in(f(Flat<A>::out(a)...));
    }
};
}
