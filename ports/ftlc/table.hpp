#pragma once
// Hash tables that are gone through in the order of GNU's C++ library. The standard promises no order, FTLC's own library has the
// one of insertion, and the game takes "the first" of a table: of a wall that belongs to no room it is the colour. Written from the
// description of the method: one list of all entries, those of a bucket side by side, a new one before the others of its bucket,
// or first of all if the bucket was empty; as many buckets as a prime of the library's list, twice as many when there are more entries.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
namespace ftl_same {
inline constexpr std::size_t PRIMES[] = {
#include "ftl_primes.inc"
};
inline constexpr int PRIME_COUNT = sizeof PRIMES / sizeof *PRIMES;

template<class K> struct Hash : std::hash<K> {};
template<> struct Hash<std::string> {  // the library's own numbers for text: MurmurHash64A
    std::size_t operator()(const std::string& s) const noexcept {
        const std::uint64_t by = 0xc6a4a7935bd1e995u; const auto mix = [](std::uint64_t v) { return v ^ (v >> 47); };
        std::uint64_t h = 0xc70f6907u ^ (s.size() * by); std::size_t i = 0;
        for (; i + 8 <= s.size(); i += 8) { std::uint64_t v; std::memcpy(&v, s.data() + i, 8); h = (h ^ (mix(v * by) * by)) * by; }
        if (i < s.size()) { std::uint64_t v = 0; std::memcpy(&v, s.data() + i, s.size() - i); h = (h ^ v) * by; }
        return mix(mix(h) * by);
    }
};

struct Link { Link* next = nullptr; };
template<class V> struct Node : Link { std::size_t code; V value; template<class... A> Node(A&&... a) : value(std::forward<A>(a)...) {} };
template<class V, class T> struct Walk {  // T: V or const V
    using iterator_category = std::forward_iterator_tag; using value_type = V; using difference_type = std::ptrdiff_t; using pointer = T*; using reference = T&;
    Link* at = nullptr;
    Walk() = default;
    explicit Walk(Link* l) : at(l) {}
    template<class O, class = std::enable_if_t<std::is_same_v<O, V> && !std::is_same_v<O, T>>> Walk(const Walk<V, O>& o) : at(o.at) {}
    T& operator*() const { return static_cast<Node<V>*>(at)->value; }
    T* operator->() const { return &static_cast<Node<V>*>(at)->value; }
    Walk& operator++() { at = at->next; return *this; }
    Walk operator++(int) { Walk w = *this; at = at->next; return w; }
    friend bool operator==(const Walk& a, const Walk& b) { return a.at == b.at; }
    friend bool operator!=(const Walk& a, const Walk& b) { return a.at != b.at; }
};

template<class K, class V, class H, class E> class Table {  // V: K itself, or std::pair<const K, what belongs to it>
    static constexpr bool SET = std::is_same_v<K, V>;
    using N = Node<V>;
    Link head; Link* one = nullptr; Link** bucket = &one; std::size_t buckets = 1, count = 0, room = 0; std::uint64_t part = 0;  // part: 2^64/buckets, to divide by multiplying
    [[no_unique_address]] H hash; [[no_unique_address]] E same;

    static const K& key(const V& v) { if constexpr (SET) return v; else return v.first; }
    static N* node(Link* l) { return static_cast<N*>(l); }
    std::size_t place(std::size_t code) const { return code >> 32 || buckets >> 32 ? code % buckets : std::size_t((unsigned __int128)(part * code) * buckets >> 64); }
    void divide() { part = ~std::uint64_t(0) / buckets + 1; }
    std::size_t prime(std::size_t least) {
        if (!least) return 1;
        int i = 0, n = PRIME_COUNT - 1;
        if (least < 4) i = least < 3 ? 0 : 1;  // the first few: 2 2 3 5 5 7 7 11 ...
        else while (i < n) { const int m = (i + n) / 2; if (PRIMES[m] < least) i = m + 1; else n = m; }
        room = PRIMES[i]; return room;
    }
    void order(std::size_t many) {  // the same entries in this many buckets
        Link** to = many == 1 ? &one : new Link*[many](); if (many == 1) one = nullptr;
        Link* l = head.next; head.next = nullptr; std::size_t first = 0;
        release(); bucket = to; buckets = many; divide();
        while (l) {
            Link* next = l->next; const std::size_t b = place(node(l)->code);
            if (!to[b]) { l->next = head.next; head.next = l; to[b] = &head; if (l->next) to[first] = l; first = b; }
            else { l->next = to[b]->next; to[b]->next = l; }
            l = next;
        }
    }
    void release() { if (bucket != &one) delete[] bucket; bucket = &one; }
    Link* before(std::size_t b, const K& k, std::size_t code) const {
        Link* p = bucket[b]; if (!p) return nullptr;
        for (Link* l = p->next;;) {
            if (node(l)->code == code && same(k, key(node(l)->value))) return p;
            p = l; l = l->next; if (!l || place(node(l)->code) != b) return nullptr;
        }
    }
    Link* add(N* n, std::size_t code) {
        n->code = code;
        if (count + 1 > room) {
            const std::size_t least = room ? count + 1 : std::max<std::size_t>(count + 1, 11);
            if (least >= buckets) order(prime(std::max(least + 1, buckets * 2))); else room = buckets;
        }
        const std::size_t b = place(code);
        if (bucket[b]) { n->next = bucket[b]->next; bucket[b]->next = n; }
        else { n->next = head.next; head.next = n; if (n->next) bucket[place(node(n->next)->code)] = n; bucket[b] = &head; }
        ++count; return n;
    }
    Link* remove(Link* p) {  // the entry after p
        Link* l = p->next; Link* next = l->next; const std::size_t b = place(node(l)->code), c = next ? place(node(next)->code) : b;
        if (!next || c != b) { if (next) bucket[c] = p; if (bucket[b] == p) bucket[b] = nullptr; }
        p->next = next; delete node(l); --count; return next;
    }
    void copy(const Table& o) {
        buckets = o.buckets; count = o.count; room = o.room; part = o.part; bucket = buckets == 1 ? &one : new Link*[buckets](); one = nullptr;
        Link* p = &head;
        for (Link* l = o.head.next; l; l = l->next) { N* n = new N(node(l)->value); n->code = node(l)->code; p->next = n; if (Link*& b = bucket[place(n->code)]; !b) b = p; p = n; }
    }
    void take(Table& o) {
        head.next = o.head.next; one = o.one; bucket = o.bucket == &o.one ? &one : o.bucket; buckets = o.buckets; count = o.count; room = o.room; part = o.part;
        if (head.next) bucket[place(node(head.next)->code)] = &head;
        o.head.next = o.one = nullptr; o.bucket = &o.one; o.buckets = 1; o.count = o.room = 0; o.divide();
    }

public:
    using key_type = K; using value_type = V; using size_type = std::size_t; using difference_type = std::ptrdiff_t; using hasher = H; using key_equal = E;
    using reference = V&; using const_reference = const V&; using const_iterator = Walk<V, const V>; using iterator = std::conditional_t<SET, const_iterator, Walk<V, V>>;
    Table() { divide(); }
    explicit Table(std::size_t n, const H& h = H(), const E& e = E()) : hash(h), same(e) { divide(); if (n = prime(n); n > 1) order(n); }
    template<class I, class = typename std::iterator_traits<I>::iterator_category> Table(I a, I b) : Table() { insert(a, b); }
    Table(std::initializer_list<V> l) : Table() { insert(l.begin(), l.end()); }
    Table(const Table& o) : hash(o.hash), same(o.same) { copy(o); }
    Table(Table&& o) noexcept : hash(o.hash), same(o.same) { take(o); }
    Table& operator=(const Table& o) { if (this != &o) { clear(); release(); hash = o.hash; same = o.same; copy(o); } return *this; }
    Table& operator=(Table&& o) noexcept { if (this != &o) { clear(); release(); hash = o.hash; same = o.same; take(o); } return *this; }
    Table& operator=(std::initializer_list<V> l) { clear(); if (buckets < l.size()) rehash(l.size()); insert(l.begin(), l.end()); return *this; }
    ~Table() { clear(); release(); }
    void swap(Table& o) noexcept { Table t(std::move(o)); o = std::move(*this); *this = std::move(t); }
    friend void swap(Table& a, Table& b) noexcept { a.swap(b); }

    iterator begin() { return iterator(head.next); }
    iterator end() { return iterator(nullptr); }
    const_iterator begin() const { return const_iterator(head.next); }
    const_iterator end() const { return const_iterator(nullptr); }
    const_iterator cbegin() const { return begin(); }
    const_iterator cend() const { return end(); }
    bool empty() const { return !count; }
    std::size_t size() const { return count; }
    std::size_t bucket_count() const { return buckets; }
    float load_factor() const { return float(count) / float(buckets); }
    void clear() { for (Link* l = head.next; l;) { Link* n = l->next; delete node(l); l = n; } head.next = nullptr; count = 0; for (std::size_t i = 0; i < buckets; ++i) bucket[i] = nullptr; }
    void rehash(std::size_t n) { const std::size_t kept = room; if (n = prime(std::max(n, count + 1)); n != buckets) order(n); else room = kept; }
    void reserve(std::size_t n) { rehash(n); }

    iterator find(const K& k) { return iterator(seek(k)); }
    const_iterator find(const K& k) const { return const_iterator(seek(k)); }
    std::size_t count_of(const K& k) const { return seek(k) != nullptr; }
    bool contains(const K& k) const { return seek(k) != nullptr; }

    std::pair<iterator, bool> insert(const V& v) { return emplace_key(key(v), v); }
    std::pair<iterator, bool> insert(V&& v) { return emplace_key(key(v), std::move(v)); }
    template<class P, class = std::enable_if_t<std::is_constructible_v<V, P&&> && !std::is_same_v<std::decay_t<P>, V>>> std::pair<iterator, bool> insert(P&& p) { return emplace(std::forward<P>(p)); }
    template<class I, class = typename std::iterator_traits<I>::iterator_category> void insert(I a, I b) { for (; a != b; ++a) emplace(*a); }
    void insert(std::initializer_list<V> l) { insert(l.begin(), l.end()); }
    template<class... A> std::pair<iterator, bool> emplace(A&&... a) {
        N* n = new N(std::forward<A>(a)...); const std::size_t code = hash(key(n->value));
        if (Link* p = before(place(code), key(n->value), code)) { delete n; return {iterator(p->next), false}; }
        return {iterator(add(n, code)), true};
    }
    template<class... A> iterator emplace_hint(const_iterator, A&&... a) { return emplace(std::forward<A>(a)...).first; }
    iterator erase(const_iterator at) { const std::size_t b = place(node(at.at)->code); Link* p = bucket[b]; while (p->next != at.at) p = p->next; return iterator(remove(p)); }
    template<class I = iterator, class = std::enable_if_t<!std::is_same_v<I, const_iterator>>> iterator erase(iterator at) { return erase(const_iterator(at)); }
    iterator erase(const_iterator a, const_iterator b) { while (a != b) a = erase(a); return iterator(b.at); }
    std::size_t erase(const K& k) { const std::size_t code = hash(k); Link* p = before(place(code), k, code); if (!p) return 0; remove(p); return 1; }
    friend bool operator==(const Table& a, const Table& b) { if (a.count != b.count) return false; for (const V& v : a) { const auto f = b.find(key(v)); if (f == b.end() || !(*f == v)) return false; } return true; }
    friend bool operator!=(const Table& a, const Table& b) { return !(a == b); }

protected:
    Link* seek(const K& k) const { const std::size_t code = hash(k); Link* p = before(place(code), k, code); return p ? p->next : nullptr; }
    template<class... A> std::pair<iterator, bool> emplace_key(const K& k, A&&... a) {  // makes the entry only if there is none
        const std::size_t code = hash(k);
        if (Link* p = before(place(code), k, code)) return {iterator(p->next), false};
        return {iterator(add(new N(std::forward<A>(a)...), code)), true};
    }
};

template<class K, class T, class H = Hash<K>, class E = std::equal_to<K>> struct unordered_map : Table<K, std::pair<const K, T>, H, E> {
    using Base = Table<K, std::pair<const K, T>, H, E>; using Base::Base; using mapped_type = T; using typename Base::iterator;
    unordered_map() = default;
    std::size_t count(const K& k) const { return this->count_of(k); }
    template<class... A> std::pair<iterator, bool> try_emplace(const K& k, A&&... a) { return this->emplace_key(k, std::piecewise_construct, std::forward_as_tuple(k), std::forward_as_tuple(std::forward<A>(a)...)); }
    template<class... A> std::pair<iterator, bool> try_emplace(K&& k, A&&... a) { return this->emplace_key(k, std::piecewise_construct, std::forward_as_tuple(std::move(k)), std::forward_as_tuple(std::forward<A>(a)...)); }
    template<class O> std::pair<iterator, bool> insert_or_assign(const K& k, O&& o) { auto r = try_emplace(k, std::forward<O>(o)); if (!r.second) r.first->second = std::forward<O>(o); return r; }
    T& operator[](const K& k) { return try_emplace(k).first->second; }
    T& operator[](K&& k) { return try_emplace(std::move(k)).first->second; }
    T& at(const K& k) { if (Link* l = this->seek(k)) return iterator(l)->second; throw std::out_of_range("unordered_map::at"); }
    const T& at(const K& k) const { if (Link* l = this->seek(k)) return typename Base::const_iterator(l)->second; throw std::out_of_range("unordered_map::at"); }
};
template<class K, class H = Hash<K>, class E = std::equal_to<K>> struct unordered_set : Table<K, K, H, E> {
    using Base = Table<K, K, H, E>; using Base::Base;
    unordered_set() = default;
    std::size_t count(const K& k) const { return this->count_of(k); }
};
}
