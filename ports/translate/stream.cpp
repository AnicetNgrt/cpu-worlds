// Writes one unit of LLVM IR as a typed stream of functions that other languages turn into their own source, and the bridge that
// is left: the unit's data, the C++ calling conventions and the calls into the system. README.md has the format.
//   stream input.bc OUT BASE
#include "llvm/ADT/MapVector.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/GetElementPtrTypeIterator.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/Transforms/Utils/Local.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/IntrinsicsX86.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Verifier.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/Bitcode/BitcodeWriter.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/SHA256.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Transforms/Utils/Cloning.h"
#include "llvm/Transforms/Utils/Local.h"
#include <zstd.h>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
using namespace llvm;
using S = std::string;
using U = uint64_t;
using Types = std::vector<S>;
static Function* active = nullptr;

[[noreturn]] static void fatal(const Twine& what, const Value* v = nullptr) {
    errs() << "stream: " << what;
    if (active) errs() << " in " << active->getName();
    if (v) errs() << " at " << *v;
    errs() << "\n";
    std::exit(1);
}
static U up(U a, U n) { return (a + n - 1) & ~(n - 1); }
static S str(U i) { return std::to_string(i); }
static S quote(StringRef s) { S out; raw_string_ostream os(out); os << json::Value(s); return os.str(); }
static S list(const Types& ts) { S s = "["; for (auto& t : ts) s += (s.size() > 1 ? ",\"" : "\"") + t + "\""; return s + "]"; }

// The name of a type that languages know: a scalar, or 2 to 64 lanes of one ("v16f32"). "" for all others.
static S name(Type* t) {
    if (t->isPointerTy()) return "p";
    if (t->isFloatTy()) return "f32";
    if (t->isDoubleTy()) return "f64";
    if (auto* i = dyn_cast<IntegerType>(t)) switch (i->getBitWidth()) { case 1: case 8: case 16: case 32: case 64: return "i" + str(i->getBitWidth()); }
    if (auto* v = dyn_cast<FixedVectorType>(t)) {
        const unsigned n = v->getNumElements();
        const S e = name(v->getElementType());
        if (n >= 2 && n <= 64 && !(n & (n - 1)) && !e.empty()) return "v" + str(n) + e;
    }
    return "";
}
static bool isvec(const S& t) { return t[0] == 'v' && t.size() > 1; }
static unsigned lanes(const S& t) { return isvec(t) ? std::stoul(t.substr(1)) : 1; }
static S element(const S& t) { return isvec(t) ? t.substr(t.find_first_not_of("0123456789", 1)) : t; }
static S wide(unsigned n, const S& e) { return n == 1 ? e : "v" + str(n) + e; }
static unsigned width(const S& t) {
    const S e = element(t);
    return lanes(t) * (e == "i1" || e == "i8" ? 1 : e == "i16" ? 2 : e == "i32" || e == "f32" ? 4 : 8);
}
static unsigned arity(Type* t) {
    if (auto* s = dyn_cast<StructType>(t)) return s->getNumElements();
    if (auto* a = dyn_cast<ArrayType>(t)) return a->getNumElements();
    if (auto* v = dyn_cast<FixedVectorType>(t)) return v->getNumElements();
    return 0;
}
static Type* field(Type* t, unsigned i) {
    if (auto* s = dyn_cast<StructType>(t)) return s->getElementType(i);
    if (auto* a = dyn_cast<ArrayType>(t)) return a->getElementType();
    return cast<FixedVectorType>(t)->getElementType();
}

// A whole number of 2 to 7 bits, and lanes of tests with a name.
static bool odd(Type* t) { return t->isIntegerTy() && t->getIntegerBitWidth() > 1 && t->getIntegerBitWidth() < 8; }
static bool tests(Type* t) { return t->isVectorTy() && t->getScalarType()->isIntegerTy(1) && !name(t).empty(); }

struct Slot { S type; U offset; };
using Layout = std::vector<Slot>;
// A function reached through the C calling convention. Vectors go by address, and so do several results: "p" first.
struct Door { S name; Types args; S ret = "v"; Layout result; U size = 0; std::vector<char> address; S symbol, thread; };
struct Native { S name, door; Types args, rets; bool outside = false; };

struct Atom { int kind; int r = -1; S type; std::vector<U> bits; }; // kind: 0 register, 1 constant, 2 address of a global
using Group = std::vector<Atom>;
static Atom K(const S& t, U n) { return {1, -1, t, {n}}; }
static void put(raw_ostream& os, const Atom& a) {
    if (a.kind == 0) os << "[\"r\"," << a.r << "]";
    else if (a.kind == 2) os << "[\"g\"," << a.r << "]";
    else if (a.bits.size() == 1) os << "[\"k\",\"" << a.type << "\",\"" << a.bits[0] << "\"]";
    else { os << "[\"k\",\"" << a.type << "\",["; for (size_t i = 0; i < a.bits.size(); ++i) os << (i ? ",\"" : "\"") << a.bits[i] << "\""; os << "]]"; }
}
static void put(raw_ostream& os, ArrayRef<Atom> g) { os << '['; bool c = false; for (auto& a : g) { if (c) os << ','; put(os, a); c = true; } os << ']'; }

struct Compressed {
    std::ofstream out;
    ZSTD_CCtx* ctx = ZSTD_createCCtx();
    std::vector<char> buffer = std::vector<char>(ZSTD_CStreamOutSize());
    Compressed(S path) : out(path, std::ios::binary) { ZSTD_CCtx_setParameter(ctx, ZSTD_c_compressionLevel, 3); }
    void write(StringRef text, bool final = false) {
        ZSTD_inBuffer in = {text.data(), text.size(), 0};
        size_t left;
        do {
            ZSTD_outBuffer o = {buffer.data(), buffer.size(), 0};
            left = ZSTD_compressStream2(ctx, &o, &in, final ? ZSTD_e_end : ZSTD_e_continue);
            if (ZSTD_isError(left)) fatal(ZSTD_getErrorName(left));
            out.write(buffer.data(), o.pos);
        } while (in.pos < in.size || (final && left));
        if (!out) fatal("cannot write the stream");
    }
};

// A hash of what a global starts with, without the numbers that the compiler gives to names, so that by_hand.py sees a change of a table.
static S mark(const GlobalVariable& g, const DataLayout& dl);
static void content(raw_ostream& os, const Constant* k, const DataLayout& dl) {
    auto own = [](StringRef n) { auto [head, tail] = n.rsplit('.'); return !tail.empty() && all_of(tail, isDigit) ? head : n; };
    if (auto* g = dyn_cast<GlobalVariable>(k); g && g->hasPrivateLinkage() && g->hasInitializer()) { os << "{" << mark(*g, dl) << "}"; return; }
    if (auto* g = dyn_cast<GlobalValue>(k)) { os << "@" << own(g->getName()); return; }
    if (auto* d = dyn_cast<ConstantDataSequential>(k)) { os << "=" << d->getRawDataValues(); return; }
    if (auto* i = dyn_cast<ConstantInt>(k)) { os << "i" << i->getBitWidth() << ":" << toString(i->getValue(), 16, false); return; }
    if (auto* f = dyn_cast<ConstantFP>(k)) { os << "f:" << toString(f->getValueAPF().bitcastToAPInt(), 16, false); return; }
    if (auto* e = dyn_cast<ConstantExpr>(k); e && e->getType()->isPointerTy()) {
        APInt delta(64, 0);
        if (auto* at = dyn_cast<Constant>(e->stripAndAccumulateConstantOffsets(dl, delta, true)); at && at != k) { content(os, at, dl), os << "+" << delta.getSExtValue(); return; }
    }
    os << "(" << (isa<ConstantExpr>(k) ? cast<ConstantExpr>(k)->getOpcodeName() : isa<UndefValue>(k) ? "any" : "") << dl.getTypeAllocSize(k->getType()).getFixedValue();
    for (auto& o : k->operands()) os << ",", content(os, cast<Constant>(o), dl);
    os << ")";
}
static S mark(const GlobalVariable& g, const DataLayout& dl) {
    static std::unordered_map<const GlobalVariable*, S> known; // each once, however many others lead to it
    if (auto [it, first] = known.emplace(&g, "itself"); !first) return it->second;
    S text; raw_string_ostream os(text);
    content(os, g.getInitializer(), dl);
    os.flush();
    return known[&g] = toHex(ArrayRef(SHA256::hash(arrayRefFromStringRef(text))).take_front(8), true);
}

// The C library's function of the same meaning. A name that ends with f takes f32.
static const char* libm(Intrinsic::ID id) {
    switch (id) {
    case Intrinsic::sin: return "sin"; case Intrinsic::cos: return "cos"; case Intrinsic::exp: return "exp"; case Intrinsic::exp2: return "exp2"; case Intrinsic::pow: return "pow";
    case Intrinsic::log: return "log"; case Intrinsic::log2: return "log2"; case Intrinsic::log10: return "log10";
    case Intrinsic::lround: return "lround"; case Intrinsic::llround: return "llround"; case Intrinsic::lrint: return "lrint"; case Intrinsic::llrint: return "llrint";
    default: return nullptr;
    }
}
static void lanewise(Function& f) { // the C library knows no vectors
    for (auto& i : make_early_inc_range(instructions(f))) {
        auto* call = dyn_cast<IntrinsicInst>(&i);
        auto* v = call && libm(call->getIntrinsicID()) ? dyn_cast<FixedVectorType>(call->getType()) : nullptr;
        if (!v) continue;
        IRBuilder<> b(call);
        Value* out = PoisonValue::get(v);
        for (unsigned k = 0; k < v->getNumElements(); ++k) {
            std::vector<Value*> args;
            for (auto& a : call->args()) args.push_back(b.CreateExtractElement(a, k));
            out = b.CreateInsertElement(out, b.CreateIntrinsic(v->getElementType(), call->getIntrinsicID(), args), k);
        }
        call->replaceAllUsesWith(out);
        call->eraseFromParent();
    }
}

struct Program {
    Module& m;
    LLVMContext& c;
    const DataLayout& dl;
    S dir, base;
    U next = 0;
    std::map<Type*, Layout> layouts;
    MapVector<Function*, Native> native;
    std::unordered_map<S, Door> services;
    std::map<S, U> used; // calls into the bridge, as they stand in the code
    std::map<S, S> what;
    MapVector<Constant*, unsigned> globals;
    std::unordered_map<Constant*, Door> constants;
    std::vector<std::pair<S, GlobalVariable*>> threads;
    Function* barrier = nullptr;

    Program(Module& m, S dir, S base) : m(m), c(m.getContext()), dl(m.getDataLayout()), dir(dir + "/"), base(base) {}
    S number(const char* kind, U n) { S s = str(n); return kind + base + S(s.size() < 5 ? 5 - s.size() : 0, '0') + s; }

    Type* abi(const S& t) {
        if (t == "v") return Type::getVoidTy(c);
        if (t == "f32") return Type::getFloatTy(c);
        if (t == "f64") return Type::getDoubleTy(c);
        if (t == "p") return PointerType::getUnqual(c);
        return Type::getIntNTy(c, t == "i1" ? 8 : std::stoul(t.substr(1)));
    }
    Type* real(const S& t) { // as the unit itself has it
        Type* e = element(t) == "i1" ? Type::getInt1Ty(c) : abi(element(t));
        return isvec(t) ? FixedVectorType::get(e, lanes(t)) : e;
    }
    const Layout& shape(Type* t) {
        auto [it, fresh] = layouts.try_emplace(t);
        Layout v;
        if (!fresh || t->isVoidTy()) return it->second;
        if (const S s = name(t); !s.empty()) v.push_back({s, 0});
        else if (t->isIntegerTy() || t->isFloatingPointTy()) {
            const U n = dl.getTypeSizeInBits(t);
            for (U i = 0; i < n; i += 64) v.push_back({n - i <= 8 ? "i8" : n - i <= 16 ? "i16" : n - i <= 32 ? "i32" : "i64", i / 8});
        } else if (arity(t) || t->isAggregateType()) {
            for (unsigned i = 0; i < arity(t); ++i) {
                Type* e = field(t, i);
                const U at = isa<StructType>(t) ? U(dl.getStructLayout(cast<StructType>(t))->getElementOffset(i)) : i * U(dl.getTypeAllocSize(e));
                for (auto& s : shape(e)) v.push_back({s.type, s.offset + at});
            }
        } else fatal("a type without a shape");
        return layouts[t] = v;
    }
    Door door(S name, Layout result, ArrayRef<S> args) {
        Door d; d.name = name; d.result = result;
        if (result.size() == 1 && !isvec(result[0].type)) d.ret = result[0].type;
        else if (!result.empty()) {
            d.args.push_back("p"), d.address.push_back(0);
            for (auto& q : d.result) q.offset = up(d.size, width(q.type)), d.size = q.offset + width(q.type);
        }
        for (auto& a : args) d.args.push_back(isvec(a) ? "p" : a), d.address.push_back(isvec(a));
        return d;
    }
    Function* declare(const Door& d) {
        std::vector<Type*> args;
        for (auto& a : d.args) args.push_back(abi(a));
        auto* f = Function::Create(FunctionType::get(abi(d.ret), args, false), GlobalValue::ExternalLinkage, d.name, m);
        if (f->getName() != d.name) fatal("a name twice: " + d.name);
        f->setDoesNotThrow();
        if (active) for (auto* a : {"target-features", "target-cpu", "tune-cpu", "min-legal-vector-width"}) if (active->hasFnAttribute(a)) f->addFnAttr(active->getFnAttribute(a));
        return f;
    }
    // A value into its pieces and back.
    void split(IRBuilder<>& b, Value* v, std::vector<Value*>& out) {
        Type* t = v->getType();
        if (t->isVoidTy()) return;
        if (!name(t).empty()) { out.push_back(v); return; }
        if (t->isIntegerTy() || t->isFloatingPointTy()) {
            v = b.CreateBitCast(v, b.getIntNTy(dl.getTypeSizeInBits(t)));
            for (auto& s : shape(t)) out.push_back(b.CreateZExtOrTrunc(s.offset ? b.CreateLShr(v, s.offset * 8) : v, abi(s.type)));
            return;
        }
        for (unsigned i = 0; i < arity(t); ++i) split(b, t->isVectorTy() ? b.CreateExtractElement(v, i) : b.CreateExtractValue(v, {i}), out);
    }
    Value* join(IRBuilder<>& b, Type* t, ArrayRef<Value*>& in) {
        if (t->isVoidTy()) return nullptr;
        if (!name(t).empty()) { auto* v = in.front(); in = in.drop_front(); return v; }
        if (t->isIntegerTy() || t->isFloatingPointTy()) {
            Type* i = b.getIntNTy(dl.getTypeSizeInBits(t));
            Value* u = ConstantInt::get(i, 0);
            for (auto& s : shape(t)) { auto* part = b.CreateZExtOrTrunc(in.front(), i); in = in.drop_front(); u = b.CreateOr(u, s.offset ? b.CreateShl(part, s.offset * 8) : part); }
            return b.CreateBitCast(u, t);
        }
        Value* v = PoisonValue::get(t);
        for (unsigned i = 0; i < arity(t); ++i) {
            Value* e = join(b, field(t, i), in);
            v = t->isVectorTy() ? b.CreateInsertElement(v, e, U(i)) : b.CreateInsertValue(v, e, {i});
        }
        return v;
    }
    // A vector of i1 lies in memory as one byte for each lane.
    void store(IRBuilder<>& b, Value* v, Value* at, U align) {
        if (v->getType()->isIntOrIntVectorTy(1)) v = b.CreateZExt(v, v->getType()->getWithNewBitWidth(8));
        b.CreateAlignedStore(v, at, Align(align));
    }
    Value* load(IRBuilder<>& b, const S& t, Value* at, U align) {
        Type* r = real(t);
        if (element(t) != "i1") return b.CreateAlignedLoad(r, at, Align(align));
        return b.CreateTrunc(b.CreateAlignedLoad(r->getWithNewBitWidth(8), at, Align(align)), r);
    }
    static U aligned(const Slot& q) { return commonAlignment(Align(64), q.offset).value(); }
    // The end of a bridge function: gives v back the way the door says.
    void finish(IRBuilder<>& b, Function* f, const Door& d, Value* v) {
        std::vector<Value*> out;
        split(b, v, out);
        if (d.ret == "v") {
            for (unsigned i = 0; i < out.size(); ++i) store(b, out[i], b.CreateConstGEP1_64(b.getInt8Ty(), f->getArg(0), d.result[i].offset), aligned(d.result[i]));
            b.CreateRetVoid();
        } else b.CreateRet(d.ret == "i1" ? b.CreateZExt(out[0], b.getInt8Ty()) : out[0]);
    }
    std::vector<Value*> arrived(IRBuilder<>& b, Function* f, const Door& d, ArrayRef<S> types) {
        std::vector<Value*> v;
        const unsigned skip = d.args.size() - types.size();
        for (unsigned i = 0; i < types.size(); ++i) {
            Value* a = f->getArg(i + skip);
            v.push_back(isvec(types[i]) ? load(b, types[i], a, 64) : types[i] == "i1" ? b.CreateTrunc(a, b.getInt1Ty()) : a);
        }
        return v;
    }
    unsigned global(Constant* k) { return globals.insert({k, unsigned(globals.size())}).first->second; }
    const Door& constant(Constant* k) {
        auto it = constants.find(k);
        if (it != constants.end()) return it->second;
        Door d = door(number("pxc", next++), shape(k->getType()), {});
        auto* f = declare(d);
        IRBuilder<> b(BasicBlock::Create(c, "", f));
        finish(b, f, d, k);
        what[d.name] = "constant\t" + k->getName().str();
        auto* g = dyn_cast<GlobalVariable>(k);
        // Those of the C++ library lie elsewhere for each program, so they stay behind the call.
        if (g && g->isThreadLocal() && !(g->isDeclaration() && (!g->getName().starts_with("_Z") || g->getName().starts_with("_ZSt") || g->getName().starts_with("_ZNSt")))) d.thread = number("pxv", next - 1), threads.push_back({d.thread, g});
        return constants.emplace(k, d).first->second;
    }
    const Door& service(Instruction& I, std::vector<Value*>& vals) {
        auto* call = dyn_cast<CallInst>(&I);
        S key; raw_string_ostream os(key);
        os << I.getOpcode() << ":" << (void*)I.getType() << ":";
        S kind = "machine", label = I.getOpcodeName();
        if (call) {
            auto* callee = call->getCalledFunction();
            kind = call->isInlineAsm() ? "asm" : !callee ? "indirect" : callee->isIntrinsic() ? "intrinsic" : native.count(callee) ? "own" : "external";
            if (callee) label = callee->getName().str();
            if (call->getIntrinsicID() == Intrinsic::vastart || call->getIntrinsicID() == Intrinsic::vaend) fatal("varargs", call);
            os << call->getCallingConv() << ":" << (void*)call->getFunctionType() << ":";
            call->getAttributes().print(os);
            if (call->hasOperandBundles()) os << "bundle" << (void*)call;
        } else os << (void*)&I;
        std::vector<unsigned> dynamic;
        Types args;
        for (unsigned j = 0; j < I.getNumOperands(); ++j) {
            Value* v = I.getOperand(j);
            const bool pinned = isa<InlineAsm>(v) || v->getType()->isMetadataTy() || isa<Function>(v) ||
                (call && j < call->arg_size() && call->paramHasAttr(j, Attribute::ImmArg)) || (call && call->isInlineAsm() && isa<ConstantInt>(v));
            if (pinned) { os << "#" << (void*)v; continue; }
            os << "@" << (void*)v->getType();
            dynamic.push_back(j), vals.push_back(v);
            for (auto& q : shape(v->getType())) args.push_back(q.type);
        }
        auto it = services.find(os.str());
        if (it != services.end()) return it->second;
        Door d = door(number("pxc", next++), shape(I.getType()), args);
        // A plain C function of the system can be called without the bridge.
        if (call && kind == "external" && !call->getFunctionType()->isVarArg() && call->getCallingConv() == CallingConv::C && !call->hasOperandBundles()) {
            bool plain = d.args.size() == call->arg_size() && dynamic.size() == call->arg_size() && shape(I.getType()).size() <= 1;
            for (unsigned j = 0; j < call->arg_size(); ++j) if (auto* t = call->getArgOperand(j)->getType(); call->isByValArgument(j) || name(t).empty() || t->isVectorTy() || t->isIntegerTy(1)) plain = false;
            if (plain && d.ret != "i1") d.symbol = label;
        }
        if (kind == "intrinsic") if (auto* n = libm(call->getIntrinsicID()); n && !I.getType()->isVectorTy()) d.symbol = n + S(call->getArgOperand(0)->getType()->isFloatTy() ? "f" : "");
        auto* f = declare(d);
        f->removeFnAttr(Attribute::NoUnwind);
        IRBuilder<> b(BasicBlock::Create(c, "", f));
        auto raw = arrived(b, f, d, args);
        ArrayRef<Value*> in(raw);
        auto* clone = I.clone();
        clone->dropUnknownNonDebugMetadata();
        clone->setDebugLoc(DebugLoc());
        if (auto* ci = dyn_cast<CallInst>(clone)) ci->setTailCallKind(CallInst::TCK_None);
        for (auto j : dynamic) clone->setOperand(j, join(b, I.getOperand(j)->getType(), in));
        b.Insert(clone);
        finish(b, f, d, clone);
        what[d.name] = kind + "\t" + label;
        return services.emplace(os.str(), d).first->second;
    }
    void wrapper(Function* f, const Native& n) {
        Types args;
        for (auto& a : f->args()) for (auto& q : shape(a.getType())) args.push_back(q.type);
        Door d = door(n.door, shape(f->getReturnType()), args);
        active = f;
        auto* nf = declare(d);
        if (barrier) f->setPersonalityFn(barrier);
        IRBuilder<> b(BasicBlock::Create(c, "", f));
        std::vector<Value*> pieces, in;
        Value* room = nullptr;
        if (d.size) { auto* a = b.CreateAlloca(b.getInt8Ty(), b.getInt64(d.size)); a->setAlignment(Align(64)); in.push_back(room = a); }
        for (auto& a : f->args()) split(b, &a, pieces);
        for (auto* v : pieces) {
            if (v->getType()->isVectorTy()) { auto* a = b.CreateAlloca(b.getInt8Ty(), b.getInt64(64 * 8)); a->setAlignment(Align(64)); store(b, v, a, 64); v = a; }
            else if (v->getType()->isIntegerTy(1)) v = b.CreateZExt(v, b.getInt8Ty());
            in.push_back(v);
        }
        auto* call = b.CreateCall(nf, in);
        std::vector<Value*> out;
        if (d.size) for (auto& q : d.result) out.push_back(load(b, q.type, b.CreateConstGEP1_64(b.getInt8Ty(), room, q.offset), aligned(q)));
        else if (d.ret != "v") out.push_back(d.ret == "i1" ? b.CreateTrunc(call, b.getInt1Ty()) : (Value*)call);
        ArrayRef<Value*> parts(out);
        if (f->getReturnType()->isVoidTy()) b.CreateRetVoid(); else b.CreateRet(join(b, f->getReturnType(), parts));
        active = nullptr;
    }
    void run();
};

// Ends the program as an exception does that nobody catches.
static void ending(IRBuilder<>& b, Value* exception) {
    auto& m = *b.GetInsertBlock()->getModule();
    auto* p = b.getPtrTy();
    b.CreateCall(m.getOrInsertFunction("__cxa_begin_catch", FunctionType::get(p, {p}, false)), {exception});
    b.CreateCall(m.getOrInsertFunction("_ZSt9terminatev", FunctionType::get(b.getVoidTy(), false)));
    b.CreateUnreachable();
}

// Calls that the languages make among themselves, without the C calling convention.
static bool direct(const CallBase* call, const Function* f) {
    if (call->getCalledOperand() != f || call->hasOperandBundles() || f->isVarArg() || call->getFunctionType() != f->getFunctionType()) return false;
    for (unsigned i = 0; i < call->arg_size(); ++i) if (call->isByValArgument(i) != f->hasParamAttribute(i, Attribute::ByVal)) return false;
    return true;
}

struct Procedure {
    Program& p; Function& f; const Native& n;
    std::unordered_map<Value*, Group> slots;
    std::unordered_map<BasicBlock*, unsigned> ids;
    Types types;
    S body, setup, frames;
    raw_string_ostream os{body}, first{setup};
    bool pre = false, comma = false, setupcomma = false;
    int scratch = -1; U room = 0, count = 0;

    Procedure(Program& p, Function& f) : p(p), f(f), n(p.native.find(&f)->second) {}
    Atom reg(const S& t) { types.push_back(t); return {0, int(types.size()) - 1, t, {}}; }
    Group reserve(Type* t) { Group g; for (auto& q : p.shape(t)) g.push_back(reg(q.type)); return g; }
    void emit(StringRef op, int dst, ArrayRef<Atom> args, const S& more = "") {
        auto& o = pre ? first : os; bool& sep = pre ? setupcomma : comma;
        if (sep) o << ',';
        sep = true;
        o << "{\"op\":\"" << op << "\",\"dst\":" << dst << ",\"args\":";
        put(o, args);
        o << more << "}";
        ++count;
    }
    Atom temp(StringRef op, const S& t, ArrayRef<Atom> args, const S& more = "") { auto a = reg(t); emit(op, a.r, args, more); return a; }
    static S al(U a) { return ",\"align\":" + str(a); }
    Atom offset(Atom at, U delta) { return delta ? temp("ptradd", "p", {at, K("i64", delta)}) : at; }
    Atom frame(U bytes, U align) {
        auto a = reg("p");
        frames += (frames.empty() ? "" : ",") + S("{\"op\":\"frame\",\"dst\":") + str(a.r) + ",\"args\":[],\"bytes\":" + str(std::max<U>(1, bytes)) + ",\"align\":" + str(align) + "}";
        ++count;
        return a;
    }
    Atom area() { if (scratch < 0) scratch = reg("p").r; return {0, scratch, "p", {}}; }
    // A call through the C calling convention.
    void outside(const Door& d, const Group& args, const Group& result, StringRef op = "call") {
        Group in; U at = 0;
        const unsigned skip = d.args.size() - args.size();
        if (d.size) in.push_back(area()), at = up(d.size, 64);
        for (unsigned i = 0; i < args.size(); ++i) {
            if (!d.address[i + skip]) { in.push_back(args[i]); continue; }
            auto a = offset(area(), at);
            emit("store", -1, {a, args[i]}, al(64));
            in.push_back(a), at = up(at + width(args[i].type), 64);
        }
        room = std::max(room, at);
        S more = ",\"name\":\"" + d.name + "\"";
        if (!d.symbol.empty()) more += ",\"symbol\":" + quote(d.symbol);
        if (!d.thread.empty()) more += ",\"thread\":\"" + d.thread + "\"";
        ++p.used[d.name];
        emit(op, d.ret == "v" ? -1 : result.at(0).r, in, more);
        if (d.size) for (unsigned i = 0; i < result.size(); ++i) emit("load", result[i].r, {offset(area(), d.result[i].offset)}, al(Program::aligned(d.result[i])));
    }
    void service(Instruction& I) {
        std::vector<Value*> vals;
        auto& d = p.service(I, vals);
        Group args;
        for (auto* v : vals) for (auto& a : get(v)) args.push_back(a);
        auto* call = dyn_cast<CallInst>(&I);
        bool pointer = call && !call->getCalledFunction() && !call->isInlineAsm() && !call->getFunctionType()->isVarArg() && !d.size && call->getCallingConv() == CallingConv::C && !call->hasOperandBundles();
        if (pointer) for (unsigned i = 0; i < d.address.size(); ++i) if (d.address[i]) pointer = false;
        if (pointer) for (unsigned i = 0; i < call->arg_size(); ++i) if (call->isByValArgument(i) || name(call->getArgOperand(i)->getType()).empty()) pointer = false;
        outside(d, args, get(&I), pointer ? "calli" : "call"); // calli: its last argument is the C function to call
    }
    U bitsof(Constant* k) { return isa<ConstantInt>(k) ? cast<ConstantInt>(k)->getZExtValue() : cast<ConstantFP>(k)->getValueAPF().bitcastToAPInt().getZExtValue(); }
    Group constant(Constant* k) {
        Type* t = k->getType();
        Group g;
        if (isa<UndefValue>(k) || k->isNullValue()) { for (auto& q : p.shape(t)) g.push_back(K(q.type, 0)); return g; }
        if (const S s = name(t); isvec(s)) {
            Atom a{1, -1, s, {}};
            for (unsigned i = 0; i < lanes(s); ++i) {
                auto* e = k->getAggregateElement(i);
                if (e && (isa<UndefValue>(e) || e->isNullValue())) a.bits.push_back(0);
                else if (e && (isa<ConstantInt>(e) || isa<ConstantFP>(e))) a.bits.push_back(bitsof(e));
                else { a.bits.clear(); break; }
            }
            if (!a.bits.empty()) { if (std::set<U>(a.bits.begin(), a.bits.end()).size() == 1) a.bits.resize(1); return {a}; }
        } else if (isa<ConstantInt>(k) || isa<ConstantFP>(k)) {
            const APInt bits = isa<ConstantInt>(k) ? cast<ConstantInt>(k)->getValue() : cast<ConstantFP>(k)->getValueAPF().bitcastToAPInt();
            for (auto& q : p.shape(t)) g.push_back(K(q.type, bits.lshr(q.offset * 8).zextOrTrunc(64).getZExtValue()));
            return g;
        } else if (arity(t)) {
            for (unsigned i = 0; i < arity(t); ++i) for (auto& a : get(k->getAggregateElement(i))) g.push_back(a);
            return g;
        } else if (t->isPointerTy()) {
            APInt delta(64, 0);
            auto* at = k->stripAndAccumulateConstantOffsets(p.dl, delta, true);
            auto* own = dyn_cast<GlobalVariable>(at);
            const bool thread = own && own->isThreadLocal();
            if (isa<GlobalValue>(at) && !(thread && at == k)) {
                Atom a = thread ? one(at) : Atom{2, int(p.global(cast<Constant>(at))), "p", {}};
                const bool old = pre; pre = true;
                a = offset(a, delta.getZExtValue());
                pre = old;
                return {a};
            }
        }
        g = reserve(t);
        const bool old = pre; pre = true;
        outside(p.constant(k), {}, g);
        pre = old;
        return g;
    }
    const Group& get(Value* v) {
        auto i = slots.find(v);
        if (i != slots.end()) return i->second;
        if (auto* k = dyn_cast<Constant>(v)) { Group g = constant(k); return slots.emplace(v, g).first->second; }
        fatal("an unknown value", v);
    }
    Atom one(Value* v) { auto& g = get(v); if (g.size() != 1) fatal("not one value", v); return g[0]; }
    void copy(const Group& to, const Group& from) {
        if (to.size() != from.size()) fatal("copy of another shape");
        for (unsigned i = 0; i < to.size(); ++i) emit("copy", to[i].r, {from[i]});
    }
    // One op for each piece: one for a scalar or a vector, several for the lanes of an odd vector.
    void each(Instruction& I, const S& op, ArrayRef<Value*> in, const S& more = "") {
        auto to = get(&I);
        std::vector<Group> args;
        for (auto* v : in) args.push_back(get(v));
        for (unsigned i = 0; i < to.size(); ++i) {
            Group g;
            for (auto& a : args) g.push_back(a.at(a.size() == 1 ? 0 : i));
            emit(op, to[i].r, g, more);
        }
    }
    // Lane after lane where the processor has no conversion for all of them.
    Atom cvtt(Atom x, const S& t) {
        static const std::set<S> has = {"v4f32v4i32", "v8f32v8i32", "v16f32v16i32", "v4f64v4i32", "v8f64v8i32"};
        if (!isvec(t) || has.count(x.type + t)) return temp("fptosi.x86", t, {x});
        Atom all = K(t, 0);
        for (unsigned i = 0; i < lanes(t); ++i) all = temp("insert", t, {all, temp("fptosi.x86", element(t), {temp("extract", element(x.type), {x, K("i64", i)})}), K("i64", i)});
        return all;
    }
    // A number to a whole one where C++ promises nothing if it does not fit, as a negative one to an unsigned type. The C++
    // program does have a result there, by the instructions that its compiler takes, and pictures show it.
    Atom whole(Atom x, const S& t) {
        const unsigned n = lanes(t); const S e = element(t);
        if (e == "i8" || e == "i16") return temp("trunc", t, {cvtt(x, wide(n, "i32"))});
        if (e == "i32" && n == 1) return temp("trunc", t, {cvtt(x, "i64")});
        const bool one = element(x.type) == "f32", far = e == "i64";
        const Atom half = K(x.type, one ? (far ? 0x5f000000u : 0x4f000000u) : (far ? 0x43e0000000000000ull : 0x41e0000000000000ull)); // 2^63 or 2^31
        const Atom low = cvtt(x, t), high = cvtt(temp("fsub", x.type, {x, half}), t);
        return temp("or", t, {low, temp("and", t, {high, temp("ashr", t, {low, K(t, far ? 63 : 31)})})});
    }
    bool known(Type* t) { return !name(t->getScalarType()).empty(); }
    void gep(GetElementPtrInst& I) {
        const S t = name(I.getType()), i = wide(lanes(t), "i64");
        if (t.empty()) fatal("an address of odd lanes", &I);
        Atom sum{-1}; U fixed = 0;
        for (auto j = gep_type_begin(I); j != gep_type_end(I); ++j) {
            auto* idx = j.getOperand();
            if (j.isStruct()) { auto* k = cast<Constant>(idx); if (k->getType()->isVectorTy()) k = k->getSplatValue(); fixed += p.dl.getStructLayout(j.getStructType())->getElementOffset(cast<ConstantInt>(k)->getZExtValue()); continue; }
            const U stride = j.getSequentialElementStride(p.dl);
            auto* k = dyn_cast<Constant>(idx);
            if (k && k->getType()->isVectorTy()) k = k->getSplatValue();
            if (k && isa<ConstantInt>(k)) { fixed += cast<ConstantInt>(k)->getSExtValue() * stride; continue; }
            Atom a = one(idx);
            if (element(a.type) != "i64") a = temp("sext", wide(lanes(a.type), "i64"), {a});
            if (lanes(a.type) != lanes(t)) a = temp("splat", i, {a});
            if (stride != 1) a = temp("mul", i, {a, K(i, stride)});
            sum = sum.kind < 0 ? a : temp("add", i, {sum, a});
        }
        Atom at = one(I.getPointerOperand());
        if (lanes(at.type) != lanes(t)) at = temp("splat", t, {at});
        if (sum.kind >= 0) at = fixed ? temp("ptradd", t, {at, sum}) : (emit("ptradd", one(&I).r, {at, sum}), at);
        if (fixed) emit("ptradd", one(&I).r, {at, K(i, fixed)});
        else if (sum.kind < 0) copy(get(&I), {at});
    }
    // Whether a value lies in memory as its pieces do.
    bool simple(Type* t) {
        if (t->isVectorTy()) return known(t) && !t->getScalarType()->isIntegerTy(1);
        if (known(t)) return true;
        if (!t->isAggregateType()) return false;
        for (unsigned i = 0; i < arity(t); ++i) if (!simple(field(t, i))) return false;
        return true;
    }
    void memory(Instruction& I, bool write, Value* at, Value* v, U align) {
        Type* t = v->getType();
        if (t->isVectorTy() && t->getScalarType()->isIntegerTy(1) && !name(t).empty() && lanes(name(t)) >= 8) { // a bit for each lane
            const S i = "i" + str(lanes(name(t)));
            if (write) emit("store", -1, {one(at), temp("bitcast", i, {one(v)})}, al(align));
            else emit("bitcast", one(v).r, {temp("load", i, {one(at)}, al(align))});
            return;
        }
        if (!simple(t)) { service(I); return; }
        auto g = get(v); auto shape = p.shape(t); auto from = one(at);
        for (unsigned i = 0; i < g.size(); ++i) {
            const Atom x = offset(from, shape[i].offset);
            const S a = al(commonAlignment(Align(align), shape[i].offset).value());
            if (write) emit("store", -1, {x, g[i]}, a); else emit("load", g[i].r, {x}, a);
        }
    }
    unsigned index(Type* t, ArrayRef<unsigned> at) {
        unsigned n = 0;
        for (unsigned j : at) { for (unsigned k = 0; k < j; ++k) n += p.shape(field(t, k)).size(); t = field(t, j); }
        return n;
    }
    static S order(AtomicOrdering o) { return ",\"order\":\"" + S(toIRString(o)) + "\""; }
    bool intrinsic(IntrinsicInst& I);
    void instruction(Instruction& I);
    S edge(BasicBlock* from, BasicBlock* to);
    void block(BasicBlock& bb);
    void write(Compressed& out);
};

bool Procedure::intrinsic(IntrinsicInst& I) {
    const auto id = I.getIntrinsicID();
    std::vector<Value*> args(I.arg_begin(), I.arg_end());
    auto constantly = [&](unsigned i) { return cast<ConstantInt>(args[i])->getZExtValue(); };
    static const std::map<unsigned, std::pair<const char*, unsigned>> same = { // the op of the same meaning, and how many arguments count
        {Intrinsic::sqrt, {"sqrt", 1}}, {Intrinsic::fabs, {"fabs", 1}}, {Intrinsic::floor, {"floor", 1}}, {Intrinsic::ceil, {"ceil", 1}}, {Intrinsic::trunc, {"ftrunc", 1}},
        {Intrinsic::rint, {"rint", 1}}, {Intrinsic::nearbyint, {"rint", 1}}, {Intrinsic::roundeven, {"rint", 1}}, {Intrinsic::round, {"round", 1}},
        {Intrinsic::ctlz, {"ctlz", 1}}, {Intrinsic::cttz, {"cttz", 1}}, {Intrinsic::ctpop, {"ctpop", 1}}, {Intrinsic::bswap, {"bswap", 1}}, {Intrinsic::bitreverse, {"bitreverse", 1}},
        {Intrinsic::copysign, {"copysign", 2}}, {Intrinsic::minnum, {"minnum", 2}}, {Intrinsic::maxnum, {"maxnum", 2}},
        {Intrinsic::smin, {"smin", 2}}, {Intrinsic::smax, {"smax", 2}}, {Intrinsic::umin, {"umin", 2}}, {Intrinsic::umax, {"umax", 2}},
        {Intrinsic::uadd_sat, {"uadd.sat", 2}}, {Intrinsic::usub_sat, {"usub.sat", 2}}, {Intrinsic::sadd_sat, {"sadd.sat", 2}}, {Intrinsic::ssub_sat, {"ssub.sat", 2}},
        {Intrinsic::fptosi_sat, {"fptosi.sat", 1}}, {Intrinsic::fptoui_sat, {"fptoui.sat", 1}},
        {Intrinsic::fma, {"fma", 3}}, {Intrinsic::fshl, {"fshl", 3}}, {Intrinsic::fshr, {"fshr", 3}},
        {Intrinsic::x86_avx512_sqrt_ps_512, {"sqrt", 1}}, {Intrinsic::x86_avx512_sqrt_pd_512, {"sqrt", 1}},
    };
    static const std::map<unsigned, const char*> folds = {
        {Intrinsic::vector_reduce_add, "add"}, {Intrinsic::vector_reduce_mul, "mul"}, {Intrinsic::vector_reduce_and, "and"}, {Intrinsic::vector_reduce_or, "or"}, {Intrinsic::vector_reduce_xor, "xor"},
        {Intrinsic::vector_reduce_smin, "smin"}, {Intrinsic::vector_reduce_smax, "smax"}, {Intrinsic::vector_reduce_umin, "umin"}, {Intrinsic::vector_reduce_umax, "umax"},
        {Intrinsic::vector_reduce_fmin, "minnum"}, {Intrinsic::vector_reduce_fmax, "maxnum"}, {Intrinsic::vector_reduce_fadd, "fadd"}, {Intrinsic::vector_reduce_fmul, "fmul"},
    };
    auto fine = [&](unsigned n) { for (unsigned i = 0; i < n; ++i) if (!known(args[i]->getType())) return false; return known(I.getType()); };
    if (auto it = same.find(id); it != same.end() && fine(it->second.second)) { each(I, it->second.first, ArrayRef(args).take_front(it->second.second)); return true; }
    if (auto it = folds.find(id); it != folds.end() && fine(1) && !name(args.back()->getType()).empty()) {
        Group g; for (auto* a : args) g.push_back(one(a));
        if (args.size() == 2 && I.hasAllowReassoc()) { // _mm512_reduce_add_ps and its like: g++ and clang both add one half to the other until one lane is left
            auto x = g[1];
            const S t = element(x.type);
            for (unsigned n = lanes(x.type) / 2; n > 1; n /= 2) {
                Atom half[2];
                for (unsigned h = 0; h < 2; ++h) {
                    S k; for (unsigned i = 0; i < n; ++i) k += (i ? "," : "") + str(h * n + i);
                    half[h] = temp("shuffle", wide(n, t), {x, x}, ",\"mask\":[" + k + "]");
                }
                x = temp(it->second, wide(n, t), {half[0], half[1]});
            }
            x = temp(it->second, t, {temp("extract", t, {x, K("i64", 0)}), temp("extract", t, {x, K("i64", 1)})});
            emit(it->second, one(&I).r, {g[0], x});
            return true;
        }
        emit(S("reduce.") + it->second, one(&I).r, g); // fadd and fmul: the start first, then lane after lane in order
        return true;
    }
    auto both = [&](const char* cmp) { // a cmp b ? a : b, what the processor's own min and max do
        auto a = one(args[0]), b = one(args[1]);
        emit("select", one(&I).r, {temp(cmp, wide(lanes(a.type), "i1"), {a, b}), a, b});
        return true;
    };
    auto masked = [&](Atom x, unsigned pass, unsigned mask) { // keep x where the bits of an integer mask say so
        const Atom m = one(args[mask]);
        if (m.kind == 1 && isa<Constant>(args[mask]) && cast<Constant>(args[mask])->isAllOnesValue()) { emit("copy", one(&I).r, {x}); return true; }
        Atom bits = m;
        if (!isvec(m.type)) { bits = temp("bitcast", "v" + m.type.substr(1) + "i1", {m});
            if (lanes(bits.type) != lanes(x.type)) { S k; for (unsigned i = 0; i < lanes(x.type); ++i) k += (i ? "," : "") + str(i); bits = temp("shuffle", wide(lanes(x.type), "i1"), {bits, bits}, ",\"mask\":[" + k + "]"); } }
        emit("select", one(&I).r, {bits, x, one(args[pass])});
        return true;
    };
    auto rounded = [&](Atom x, U how) -> Atom { // how: the processor's number. 0 nearest, 1 down, 2 up, 3 to zero, 4 as set, which is nearest
        static const char* names[] = {"rint", "floor", "ceil", "ftrunc", "rint", "rint", "rint", "rint"};
        return temp(names[how & 7], x.type, {x});
    };
    switch (id) {
    case Intrinsic::lifetime_start: case Intrinsic::lifetime_end: case Intrinsic::assume: case Intrinsic::experimental_noalias_scope_decl: case Intrinsic::prefetch:
    case Intrinsic::dbg_declare: case Intrinsic::dbg_value: case Intrinsic::dbg_assign: case Intrinsic::dbg_label: case Intrinsic::invariant_start: case Intrinsic::invariant_end:
        return true;
    case Intrinsic::expect: case Intrinsic::expect_with_probability: case Intrinsic::launder_invariant_group: case Intrinsic::strip_invariant_group: case Intrinsic::ssa_copy: case Intrinsic::threadlocal_address:
        copy(get(&I), get(args[0])); return true;
    case Intrinsic::abs: {
        const S t = name(args[0]->getType());
        if (t.empty()) return false;
        emit("smax", one(&I).r, {one(args[0]), temp("sub", t, {K(t, 0), one(args[0])})}); return true;
    }
    case Intrinsic::trap: emit("trap", -1, {}); return true;
    case Intrinsic::memcpy: case Intrinsic::memmove: case Intrinsic::memset: case Intrinsic::memcpy_inline: case Intrinsic::memset_inline: {
        if (cast<MemIntrinsic>(I).isVolatile()) return false;
        Atom n = one(args[2]);
        if (n.type != "i64") n = n.kind == 1 ? K("i64", n.bits[0]) : temp("zext", "i64", {n});
        emit(isa<MemSetInst>(I) ? "memset" : isa<MemMoveInst>(I) ? "memmove" : "memcpy", -1, {one(args[0]), one(args[1]), n});
        return true;
    }
    case Intrinsic::uadd_with_overflow: case Intrinsic::usub_with_overflow: case Intrinsic::sadd_with_overflow: case Intrinsic::ssub_with_overflow: case Intrinsic::umul_with_overflow: case Intrinsic::smul_with_overflow: {
        const S t = name(args[0]->getType());
        if (t.empty()) return false;
        const S b1 = wide(lanes(t), "i1");
        const Atom a = one(args[0]), b = one(args[1]), zero = K(t, 0);
        auto out = get(&I);
        const bool add = id == Intrinsic::uadd_with_overflow || id == Intrinsic::sadd_with_overflow, sub = id == Intrinsic::usub_with_overflow || id == Intrinsic::ssub_with_overflow;
        const Atom r = temp(add ? "add" : sub ? "sub" : "mul", t, {a, b});
        if (id == Intrinsic::uadd_with_overflow) emit("icmp.ult", out[1].r, {r, a});
        else if (id == Intrinsic::usub_with_overflow) emit("icmp.ult", out[1].r, {a, b});
        else if (add) emit("icmp.slt", out[1].r, {temp("and", t, {temp("xor", t, {r, a}), temp("xor", t, {r, b})}), zero});
        else if (sub) emit("icmp.slt", out[1].r, {temp("and", t, {temp("xor", t, {a, b}), temp("xor", t, {r, a})}), zero});
        else if (id == Intrinsic::umul_with_overflow) { // a / 0 is 0 in the stream
            emit("and", out[1].r, {temp("icmp.ne", b1, {a, zero}), temp("icmp.ne", b1, {temp("udiv", t, {r, a}), b})});
        } else return false;
        emit("copy", out[0].r, {r});
        return true;
    }
    case Intrinsic::masked_load: {
        if (!fine(1) || name(I.getType()).empty()) return false;
        emit("mload", one(&I).r, {one(args[0]), one(args[2]), one(args[3])}, al(constantly(1))); return true;
    }
    case Intrinsic::masked_store: {
        if (name(args[0]->getType()).empty()) return false;
        emit("mstore", -1, {one(args[1]), one(args[3]), one(args[0])}, al(constantly(2))); return true;
    }
    case Intrinsic::masked_gather: {
        if (name(I.getType()).empty()) return false;
        emit("gather", one(&I).r, {one(args[0]), one(args[2]), one(args[3])}, al(std::max<U>(1, constantly(1)))); return true;
    }
    case Intrinsic::masked_scatter: {
        if (name(args[0]->getType()).empty()) return false;
        emit("scatter", -1, {one(args[1]), one(args[3]), one(args[0])}, al(std::max<U>(1, constantly(2)))); return true;
    }
    case Intrinsic::x86_sse_max_ps: case Intrinsic::x86_sse2_max_pd: case Intrinsic::x86_avx_max_ps_256: case Intrinsic::x86_avx_max_pd_256: return both("fcmp.ogt");
    case Intrinsic::x86_sse_min_ps: case Intrinsic::x86_sse2_min_pd: case Intrinsic::x86_avx_min_ps_256: case Intrinsic::x86_avx_min_pd_256: return both("fcmp.olt");
    case Intrinsic::x86_avx512_max_ps_512: case Intrinsic::x86_avx512_max_pd_512: return constantly(2) == 4 && both("fcmp.ogt");
    case Intrinsic::x86_avx512_min_ps_512: case Intrinsic::x86_avx512_min_pd_512: return constantly(2) == 4 && both("fcmp.olt");
    case Intrinsic::x86_sse41_round_ps: case Intrinsic::x86_sse41_round_pd: case Intrinsic::x86_avx_round_ps_256: case Intrinsic::x86_avx_round_pd_256:
        emit("copy", one(&I).r, {rounded(one(args[0]), constantly(1))}); return true;
    case Intrinsic::x86_avx512_mask_rndscale_ps_512: case Intrinsic::x86_avx512_mask_rndscale_pd_512:
        if (constantly(1) >> 4) return false;
        return masked(rounded(one(args[0]), constantly(1)), 2, 3);
    case Intrinsic::x86_avx512_mask_rndscale_ps_256: case Intrinsic::x86_avx512_mask_rndscale_pd_256: case Intrinsic::x86_avx512_mask_rndscale_ps_128: case Intrinsic::x86_avx512_mask_rndscale_pd_128:
        if (constantly(1) >> 4) return false;
        return masked(rounded(one(args[0]), constantly(1)), 2, 3);
    // The processor's conversion to i32: what does not fit becomes 0x80000000.
    case Intrinsic::x86_sse2_cvttps2dq: case Intrinsic::x86_avx_cvtt_ps2dq_256: case Intrinsic::x86_sse_cvttss2si: case Intrinsic::x86_sse_cvttss2si64: case Intrinsic::x86_sse2_cvttsd2si: case Intrinsic::x86_sse2_cvttsd2si64:
    case Intrinsic::x86_avx_cvtt_pd2dq_256: case Intrinsic::x86_sse2_cvtps2dq: case Intrinsic::x86_avx_cvt_ps2dq_256: case Intrinsic::x86_avx_cvt_pd2_ps_256: {
        if (id == Intrinsic::x86_avx_cvt_pd2_ps_256) { emit("fptrunc", one(&I).r, {one(args[0])}); return true; }
        Atom x = one(args[0]);
        if (!isvec(name(I.getType()))) x = temp("extract", element(x.type), {x, K("i64", 0)});
        if (id == Intrinsic::x86_sse2_cvtps2dq || id == Intrinsic::x86_avx_cvt_ps2dq_256) x = temp("rint", x.type, {x});
        emit("fptosi.x86", one(&I).r, {x}); return true;
    }
    case Intrinsic::x86_avx512_mask_cvttps2dq_512: case Intrinsic::x86_avx512_mask_cvttpd2dq_512: case Intrinsic::x86_avx512_mask_cvtps2dq_512: {
        Atom x = one(args[0]);
        const U how = constantly(3);
        if (id == Intrinsic::x86_avx512_mask_cvtps2dq_512) x = rounded(x, how == 4 ? 0 : how & 3);
        return masked(temp("fptosi.x86", name(I.getType()), {x}), 1, 2);
    }
    // The sign of every lane, as the bits of an integer.
    case Intrinsic::x86_sse_movmsk_ps: case Intrinsic::x86_sse2_movmsk_pd: case Intrinsic::x86_avx_movmsk_ps_256: case Intrinsic::x86_avx_movmsk_pd_256: case Intrinsic::x86_sse2_pmovmskb_128: case Intrinsic::x86_avx2_pmovmskb: {
        Atom x = one(args[0]);
        const unsigned k = lanes(x.type);
        const S i = "i" + str(width(x.type) * 8 / k), ints = wide(k, i);
        if (element(x.type)[0] == 'f') x = temp("bitcast", ints, {x});
        emit("mask", one(&I).r, {temp("icmp.slt", wide(k, "i1"), {x, K(ints, 0)})}); return true;
    }
    case Intrinsic::x86_avx_blendv_ps_256: case Intrinsic::x86_sse41_blendvps: case Intrinsic::x86_avx_blendv_pd_256: case Intrinsic::x86_sse41_blendvpd: case Intrinsic::x86_avx2_pblendvb: case Intrinsic::x86_sse41_pblendvb: {
        Atom x = one(args[2]);
        const unsigned k = lanes(x.type);
        const S ints = wide(k, "i" + str(width(x.type) * 8 / k));
        if (element(x.type)[0] == 'f') x = temp("bitcast", ints, {x});
        emit("select", one(&I).r, {temp("icmp.slt", wide(k, "i1"), {x, K(ints, 0)}), one(args[1]), one(args[0])}); return true;
    }
    // Lanes picked by an index of each lane, counted modulo the lanes there are.
    case Intrinsic::x86_avx512_permvar_sf_512: case Intrinsic::x86_avx512_permvar_si_512: case Intrinsic::x86_avx2_permps: case Intrinsic::x86_avx2_permd: case Intrinsic::x86_avx512_permvar_df_512: case Intrinsic::x86_avx512_permvar_di_512: case Intrinsic::x86_avx512_permvar_qi_512: case Intrinsic::x86_avx512_permvar_hi_512:
        emit("permute", one(&I).r, {one(args[0]), one(args[1])}); return true;
    case Intrinsic::x86_avx512_vpermi2var_ps_512: case Intrinsic::x86_avx512_vpermi2var_d_512: case Intrinsic::x86_avx512_vpermi2var_pd_512: case Intrinsic::x86_avx512_vpermi2var_q_512:
        emit("permute2", one(&I).r, {one(args[0]), one(args[2]), one(args[1])}); return true;
    case Intrinsic::lround: case Intrinsic::llround: { // as the C library on this processor: away from zero, and what does not fit becomes the smallest number
        Atom x = one(args[0]);
        if (name(I.getType()) != "i64" || isvec(x.type)) return false;
        emit("fptosi.x86", one(&I).r, {temp("round", x.type, {x})}); return true;
    }
    case Intrinsic::x86_avx512_mask_cvtpd2ps_512:
        return constantly(3) == 4 && masked(temp("fptrunc", name(I.getType()), {one(args[0])}), 1, 2);
    case Intrinsic::x86_sse2_min_sd: case Intrinsic::x86_sse2_max_sd: {
        const S v = name(I.getType()), t = element(v);
        const Atom a = temp("extract", t, {one(args[0]), K("i64", 0)}), b = temp("extract", t, {one(args[1]), K("i64", 0)});
        emit("insert", one(&I).r, {one(args[0]), temp("select", t, {temp(id == Intrinsic::x86_sse2_min_sd ? "fcmp.olt" : "fcmp.ogt", "i1", {a, b}), a, b}), K("i64", 0)}); return true;
    }
    // Shifts where a count too large gives 0.
    case Intrinsic::x86_avx2_psllv_d: case Intrinsic::x86_avx2_psllv_d_256: case Intrinsic::x86_avx512_psllv_d_512: case Intrinsic::x86_avx2_psrlv_d: case Intrinsic::x86_avx2_psrlv_d_256: case Intrinsic::x86_avx512_psrlv_d_512:
    case Intrinsic::x86_avx512_psrli_d_512: case Intrinsic::x86_avx512_pslli_d_512: {
        const S t = name(I.getType());
        const bool left = id == Intrinsic::x86_avx2_psllv_d || id == Intrinsic::x86_avx2_psllv_d_256 || id == Intrinsic::x86_avx512_psllv_d_512 || id == Intrinsic::x86_avx512_pslli_d_512;
        Atom by = one(args[1]);
        if (!isvec(by.type)) by = by.kind == 1 ? K(t, by.bits[0]) : temp("splat", t, {by});
        emit("select", one(&I).r, {temp("icmp.ult", wide(lanes(t), "i1"), {by, K(t, 32)}), temp(left ? "shl" : "lshr", t, {one(args[0]), by}), K(t, 0)}); return true;
    }
    case Intrinsic::x86_avx512_mask_compress: case Intrinsic::x86_avx512_mask_expand:
        if (!fine(3)) return false;
        emit(id == Intrinsic::x86_avx512_mask_compress ? "compress" : "expand", one(&I).r, {one(args[0]), one(args[2]), one(args[1])}); return true;
    case Intrinsic::masked_compressstore:
        if (name(args[0]->getType()).empty()) return false;
        emit("mstore.compress", -1, {one(args[1]), one(args[2]), one(args[0])}); return true;
    case Intrinsic::masked_expandload:
        if (name(I.getType()).empty()) return false;
        emit("mload.expand", one(&I).r, {one(args[0]), one(args[1]), one(args[2])}); return true;
    case Intrinsic::x86_ssse3_pshuf_b_128: case Intrinsic::x86_avx2_pshuf_b: case Intrinsic::x86_avx512_pshuf_b_512:
        emit("permute.bytes", one(&I).r, {one(args[0]), one(args[1])}); return true;
    case Intrinsic::x86_avx512_mask_scalef_ps_512:
        return constantly(4) == 4 && masked(temp("scalef", name(I.getType()), {one(args[0]), one(args[1])}), 2, 3);
    default: break;
    }
    // The processor's gathers: address + index * scale, and a mask in the signs or in bits.
    const StringRef called = I.getCalledFunction()->getName();
    if (called.starts_with("llvm.x86.avx2.gather.") || called.starts_with("llvm.x86.avx512.mask.gather.")) {
        const S t = name(I.getType()), v = name(args[2]->getType());
        if (t.empty() || lanes(t) != lanes(v)) return false;
        const S i = wide(lanes(t), "i64"), ps = wide(lanes(t), "p"), b1 = wide(lanes(t), "i1");
        Atom at = one(args[2]);
        if (element(v) != "i64") at = temp("sext", i, {at});
        at = temp("ptradd", ps, {temp("splat", ps, {one(args[1])}), temp("mul", i, {at, K(i, constantly(4))})});
        Atom on = one(args[3]);
        if (element(on.type) != "i1") {
            const S ints = wide(lanes(t), "i" + str(width(t) * 8 / lanes(t)));
            if (element(on.type)[0] == 'f') on = on.kind == 1 ? Atom{1, -1, ints, on.bits} : temp("bitcast", ints, {on});
            on = temp("icmp.slt", b1, {on, K(ints, 0)});
        }
        emit("gather", one(&I).r, {at, on, one(args[0])}, al(1));
        return true;
    }
    return false;
}

void Procedure::instruction(Instruction& I) {
    if (isa<PHINode>(I) || isa<AllocaInst>(I)) return;
    if (auto* g = dyn_cast<GetElementPtrInst>(&I)) return gep(*g);
    if (auto* l = dyn_cast<LoadInst>(&I)) {
        if (l->isSimple()) return memory(I, false, l->getPointerOperand(), l, l->getAlign().value());
        if (l->isAtomic() && !l->isVolatile() && !name(l->getType()).empty()) return emit("atomic.load", one(l).r, {one(l->getPointerOperand())}, order(l->getOrdering()));
        return service(I);
    }
    if (auto* s = dyn_cast<StoreInst>(&I)) {
        if (s->isSimple()) return memory(I, true, s->getPointerOperand(), s->getValueOperand(), s->getAlign().value());
        if (s->isAtomic() && !s->isVolatile() && !name(s->getValueOperand()->getType()).empty()) return emit("atomic.store", -1, {one(s->getPointerOperand()), one(s->getValueOperand())}, order(s->getOrdering()));
        return service(I);
    }
    if (auto* a = dyn_cast<AtomicRMWInst>(&I)) {
        static const std::map<AtomicRMWInst::BinOp, const char*> ops = {{AtomicRMWInst::Xchg, "xchg"}, {AtomicRMWInst::Add, "add"}, {AtomicRMWInst::Sub, "sub"}, {AtomicRMWInst::And, "and"}, {AtomicRMWInst::Or, "or"}, {AtomicRMWInst::Xor, "xor"}};
        auto op = ops.find(a->getOperation());
        if (op == ops.end() || a->getType()->isFloatingPointTy()) return service(I);
        return emit(S("atomic.") + op->second, one(a).r, {one(a->getPointerOperand()), one(a->getValOperand())}, order(a->getOrdering()));
    }
    if (auto* a = dyn_cast<AtomicCmpXchgInst>(&I)) {
        if (a->isVolatile() || name(a->getCompareOperand()->getType()).empty()) return service(I);
        auto out = get(a);
        emit("atomic.cmpxchg", out[0].r, {one(a->getPointerOperand()), one(a->getCompareOperand()), one(a->getNewValOperand())}, order(a->getMergedOrdering()));
        return emit("icmp.eq", out[1].r, {out[0], one(a->getCompareOperand())});
    }
    if (auto* f = dyn_cast<FenceInst>(&I)) return emit("fence", -1, {}, order(f->getOrdering()));
    if (auto* call = dyn_cast<CallInst>(&I)) {
        if (auto* ii = dyn_cast<IntrinsicInst>(call)) if (intrinsic(*ii)) return;
        auto* callee = call->getCalledFunction();
        if (callee && p.native.count(callee) && direct(call, callee)) {
            Group args;
            for (unsigned i = 0; i < call->arg_size(); ++i) {
                if (call->isByValArgument(i)) { // what is handed over by value lies in memory: the caller makes the copy
                    const U n = p.dl.getTypeAllocSize(call->getParamByValType(i));
                    const Atom room = frame(n, std::max<U>(16, call->getParamAlign(i).valueOrOne().value()));
                    emit("memcpy", -1, {room, one(call->getArgOperand(i)), K("i64", n)});
                    args.push_back(room);
                } else for (auto& a : get(call->getArgOperand(i))) args.push_back(a);
            }
            auto out = get(call);
            S more = ",\"name\":\"" + p.native.find(callee)->second.name + "\"";
            if (out.size() > 1) { more += ",\"dsts\":["; for (unsigned i = 0; i < out.size(); ++i) more += (i ? "," : "") + str(out[i].r); more += "]"; }
            return emit("call", out.size() == 1 ? out[0].r : -1, args, more);
        }
        return service(I);
    }
    if (auto* l = dyn_cast<ExtractValueInst>(&I)) {
        auto from = get(l->getAggregateOperand()); auto out = get(l);
        const auto n = index(l->getAggregateOperand()->getType(), l->getIndices());
        return copy(out, Group(from.begin() + n, from.begin() + n + out.size()));
    }
    if (auto* l = dyn_cast<InsertValueInst>(&I)) {
        auto to = get(l->getAggregateOperand()), in = get(l->getInsertedValueOperand());
        std::copy(in.begin(), in.end(), to.begin() + index(l->getAggregateOperand()->getType(), l->getIndices()));
        return copy(get(l), to);
    }
    auto lane = [&](Value* v) { Atom i = one(v); return i.type == "i64" ? i : i.kind == 1 ? K("i64", i.bits[0]) : temp("zext", "i64", {i}); };
    if (auto* l = dyn_cast<ExtractElementInst>(&I)) {
        auto from = get(l->getVectorOperand());
        if (from.size() == 1) return emit("extract", one(l).r, {from[0], lane(l->getIndexOperand())});
        if (auto* k = dyn_cast<ConstantInt>(l->getIndexOperand()); k && known(l->getType())) return copy(get(l), {from.at(k->getZExtValue())});
        return service(I);
    }
    if (auto* l = dyn_cast<InsertElementInst>(&I)) {
        auto to = get(l->getOperand(0));
        if (to.size() == 1) return emit("insert", one(l).r, {to[0], one(l->getOperand(1)), lane(l->getOperand(2))});
        if (auto* k = dyn_cast<ConstantInt>(l->getOperand(2)); k && known(l->getType())) { to.at(k->getZExtValue()) = one(l->getOperand(1)); return copy(get(l), to); }
        return service(I);
    }
    if (auto* l = dyn_cast<ShuffleVectorInst>(&I); l && known(l->getType())) {
        auto a = get(l->getOperand(0)), b = get(l->getOperand(1)), out = get(l);
        const auto mask = l->getShuffleMask();
        const int from = arity(l->getOperand(0)->getType());
        if (l->isZeroEltSplat() && a.size() == 1 && out.size() == 1) {
            auto* in = dyn_cast<InsertElementInst>(l->getOperand(0));
            const bool put0 = in && isa<ConstantInt>(in->getOperand(2)) && cast<ConstantInt>(in->getOperand(2))->isZero();
            return emit("splat", out[0].r, {put0 ? one(in->getOperand(1)) : temp("extract", element(a[0].type), {a[0], K("i64", 0)})});
        }
        if (a.size() == 1 && out.size() == 1) {
            S k; for (int i : mask) k += (k.empty() ? "" : ",") + std::to_string(i);
            return emit("shuffle", out[0].r, {a[0], b[0]}, ",\"mask\":[" + k + "]");
        }
        const S e = name(l->getType()->getScalarType());
        auto pick = [&](int i) -> Atom {
            if (i < 0) return K(e, 0);
            auto& g = i < from ? a : b;
            i %= from;
            return g.size() == 1 && from > 1 ? temp("extract", e, {g[0], K("i64", i)}) : g.at(i);
        };
        Group lanes;
        for (int i : mask) lanes.push_back(pick(i));
        if (out.size() == lanes.size()) return copy(out, lanes);
        Atom v = K(out[0].type, 0);
        for (unsigned i = 0; i < lanes.size(); ++i) if (mask[i] >= 0) v = temp("insert", out[0].type, {v, lanes[i], K("i64", i)});
        return emit("copy", out[0].r, {v});
    }
    if (isa<FreezeInst>(I)) return copy(get(&I), get(I.getOperand(0)));
    if (isa<SelectInst>(I)) {
        auto c = get(I.getOperand(0)); auto out = get(&I);
        if (c.size() == 1 || c.size() == out.size()) return each(I, "select", {I.getOperand(0), I.getOperand(1), I.getOperand(2)});
        return service(I);
    }
    if (auto* cmp = dyn_cast<CmpInst>(&I); cmp && known(cmp->getOperand(0)->getType())) {
        const auto pred = cmp->getPredicate();
        if (pred == CmpInst::FCMP_FALSE || pred == CmpInst::FCMP_TRUE) { Group g; for (auto& a : get(&I)) g.push_back(K(a.type, pred == CmpInst::FCMP_TRUE)); return copy(get(&I), g); }
        return each(I, S(I.getOpcodeName()) + "." + CmpInst::getPredicateName(pred).str(), {I.getOperand(0), I.getOperand(1)});
    }
    if (isa<BinaryOperator>(I) && known(I.getType())) return each(I, I.getOpcodeName(), {I.getOperand(0), I.getOperand(1)});
    if (I.getOpcode() == Instruction::FNeg && known(I.getType())) return each(I, "fneg", {I.getOperand(0)});
    // The lanes of a test as the bits of a number that no language has: only the wide number counts, see Narrow.
    if (isa<BitCastInst>(I) && odd(I.getType()) && all_of(I.users(), [](User* u) { return isa<ZExtInst>(u); }) && tests(I.getOperand(0)->getType())) return;
    if (auto* b = isa<ZExtInst>(I) ? dyn_cast<BitCastInst>(I.getOperand(0)) : nullptr; b && odd(b->getType()) && tests(b->getSrcTy()) && known(I.getType())) return each(I, "mask", {b->getOperand(0)});
    if (auto* cast = dyn_cast<CastInst>(&I); cast && known(cast->getSrcTy()) && known(cast->getDestTy()) && get(I.getOperand(0)).size() == get(&I).size()) {
        const auto e = I.getType()->getScalarType()->isIntegerTy() ? I.getType()->getScalarType()->getIntegerBitWidth() : 0;
        const bool narrow = (isa<FPToUIInst>(I) || isa<FPToSIInst>(I)) && (e == 8 || e == 16);
        const bool wraps = isa<FPToUIInst>(I) && (e == 32 || e == 64) && !I.getFunction()->getFnAttribute("target-features").getValueAsString().contains("+avx512f");
        if (narrow || wraps) {
            const auto from = get(I.getOperand(0)), to = get(&I);
            for (unsigned i = 0; i < to.size(); ++i) emit("copy", to[i].r, {whole(from[i], to[i].type)});
            return;
        }
        return each(I, I.getOpcodeName(), {I.getOperand(0)});
    }
    service(I);
}

S Procedure::edge(BasicBlock* from, BasicBlock* to) {
    S out = "{\"to\":" + str(ids.at(to)) + ",\"copies\":[";
    raw_string_ostream o(out);
    bool sep = false;
    for (auto& phi : to->phis()) {
        auto& r = get(&phi); auto& v = get(phi.getIncomingValueForBlock(from));
        for (unsigned i = 0; i < r.size(); ++i) {
            if (v[i].kind == 0 && r[i].r == v[i].r) continue;
            o << (sep ? "," : "") << '[' << r[i].r << ',';
            put(o, v[i]);
            o << ']', sep = true;
        }
    }
    o << "]}";
    return o.str();
}

void Procedure::block(BasicBlock& bb) {
    const auto id = ids.at(&bb);
    comma = false;
    if (id) os << ",{\"id\":" << id << ",\"ops\":[";
    for (auto& i : bb) if (!i.isTerminator()) instruction(i);
    auto* t = bb.getTerminator();
    if (auto* r = dyn_cast<ReturnInst>(t)) {
        Group g;
        if (auto* v = r->getReturnValue()) g = get(v);
        os << "],\"term\":{\"op\":\"ret\",\"args\":";
        put(os, g);
    } else if (auto* b = dyn_cast<BranchInst>(t); b && b->isUnconditional()) os << "],\"term\":{\"op\":\"br\",\"edge\":" << edge(&bb, b->getSuccessor(0));
    else if (b) {
        const Atom c = one(b->getCondition());
        os << "],\"term\":{\"op\":\"cbr\",\"cond\":";
        put(os, c);
        os << ",\"yes\":" << edge(&bb, b->getSuccessor(0)) << ",\"no\":" << edge(&bb, b->getSuccessor(1));
    } else if (auto* s = dyn_cast<SwitchInst>(t)) {
        const Atom c = one(s->getCondition());
        os << "],\"term\":{\"op\":\"switch\",\"cond\":";
        put(os, c);
        os << ",\"cases\":[";
        bool sep = false;
        for (auto& k : s->cases()) { os << (sep ? ",[\"" : "[\"") << k.getCaseValue()->getZExtValue() << "\"," << edge(&bb, k.getCaseSuccessor()) << "]"; sep = true; }
        os << "],\"default\":" << edge(&bb, s->getDefaultDest());
    } else if (isa<UnreachableInst>(t)) os << "],\"term\":{\"op\":\"unreachable\"";
    else fatal("an unknown end of a block", t);
    os << "}}";
}

void Procedure::write(Compressed& out) {
    for (auto& a : f.args()) slots[&a] = reserve(a.getType());
    for (auto& bb : f) {
        const unsigned id = ids.size();
        ids[&bb] = id;
        for (auto& i : bb) {
            if (auto* a = dyn_cast<AllocaInst>(&i)) {
                auto* len = dyn_cast<ConstantInt>(a->getArraySize());
                if (!len) fatal("room on the stack of a size that is not known", a);
                slots[a] = {frame(p.dl.getTypeAllocSize(a->getAllocatedType()) * len->getZExtValue(), a->getAlign().value())};
            } else slots[&i] = reserve(i.getType());
        }
    }
    for (auto& bb : f) block(bb);
    if (scratch >= 0) frames += (frames.empty() ? "" : ",") + S("{\"op\":\"frame\",\"dst\":") + str(scratch) + ",\"args\":[],\"bytes\":" + str(room) + ",\"align\":64}";
    first.flush(), os.flush();
    S head = "{\"name\":\"" + n.name + "\",\"export\":" + (n.door == n.name ? "true" : "false");
    if (f.hasFnAttribute(Attribute::NoInline)) head += ",\"noinline\":true";
    if (f.hasFnAttribute(Attribute::Cold)) head += ",\"cold\":true";
    if (f.getFnAttribute("target-features").getValueAsString().contains("+avx512f")) head += ",\"avx512\":true";
    head += ",\"original\":" + quote(f.getName()) + ",\"rets\":" + list(n.rets) + ",\"nargs\":" + str(n.args.size()) + ",\"types\":" + list(types) + ",\"blocks\":[{\"id\":0,\"ops\":[";
    const bool empty = body.empty() || body[0] == ']';
    head += frames;
    if (!setup.empty()) head += (frames.empty() ? "" : ",") + setup;
    if (!empty && (!frames.empty() || !setup.empty())) head += ",";
    out.write(head), out.write(body), out.write("]}\n");
}

// The way in from C++ for a function whose own signature has vectors or several results.
static S way(Program& p, Function* f, const Native& n) {
    const Door d = p.door(n.door, p.shape(f->getReturnType()), n.args);
    const unsigned skip = d.args.size() - n.args.size();
    Types types = d.args;
    S ops, args, dsts;
    auto add = [&](const S& s) { ops += (ops.empty() ? "" : ",") + s; };
    for (unsigned i = 0; i < n.args.size(); ++i) {
        unsigned r = i + skip;
        if (d.address[r]) { add("{\"op\":\"load\",\"dst\":" + str(types.size()) + ",\"args\":[[\"r\"," + str(r) + "]],\"align\":64}"); r = types.size(); types.push_back(n.args[i]); }
        args += (i ? ",[\"r\"," : "[\"r\",") + str(r) + "]";
    }
    const unsigned at = types.size();
    for (auto& t : n.rets) { dsts += (dsts.empty() ? "" : ",") + str(types.size()); types.push_back(t); }
    add("{\"op\":\"call\",\"dst\":" + (n.rets.size() == 1 ? str(at) : S("-1")) + ",\"args\":[" + args + "],\"name\":\"" + n.name + "\"" + (n.rets.size() > 1 ? ",\"dsts\":[" + dsts + "]" : "") + "}");
    S ret;
    if (d.size) for (unsigned i = 0; i < n.rets.size(); ++i) {
        add("{\"op\":\"ptradd\",\"dst\":" + str(types.size()) + ",\"args\":[[\"r\",0],[\"k\",\"i64\",\"" + str(d.result[i].offset) + "\"]]}");
        add("{\"op\":\"store\",\"dst\":-1,\"args\":[[\"r\"," + str(types.size()) + "],[\"r\"," + str(at + i) + "]],\"align\":" + str(Program::aligned(d.result[i])) + "}");
        types.push_back("p");
    } else if (n.rets.size()) ret = "[\"r\"," + str(at) + "]";
    return "{\"name\":\"" + n.door + "\",\"export\":true,\"original\":" + quote(f->getName()) + ",\"rets\":" + (d.ret == "v" ? "[]" : "[\"" + d.ret + "\"]") + ",\"nargs\":" + str(d.args.size()) + ",\"types\":" + list(types) +
        ",\"blocks\":[{\"id\":0,\"ops\":[" + ops + "],\"term\":{\"op\":\"ret\",\"args\":[" + ret + "]}}]}\n";
}

// std::to_string for numbers with a point takes its room on the stack at run time and hands on a va_list. Only these two stay in
// the bridge, the function itself does not.
static Function* formatter(Function* f) {
    if (!f->isVarArg() || !f->getName().starts_with("_ZN9__gnu_cxx12__to_xstringI")) return f;
    auto& ctx = f->getContext(); auto& m = *f->getParent();
    auto* ptr = PointerType::getUnqual(ctx);
    AllocaInst* buffer = nullptr;
    IntrinsicInst *start = nullptr, *finish = nullptr;
    for (auto& i : instructions(*f)) {
        if (auto* a = dyn_cast<AllocaInst>(&i); a && !isa<ConstantInt>(a->getArraySize())) buffer = a;
        if (auto* ii = dyn_cast<IntrinsicInst>(&i)) { if (ii->getIntrinsicID() == Intrinsic::vastart) start = ii; if (ii->getIntrinsicID() == Intrinsic::vaend) finish = ii; }
    }
    auto* state = start ? dyn_cast<AllocaInst>(start->getArgOperand(0)) : nullptr;
    if (!buffer || !finish || !state || f->arg_size() != 4 || buffer->getArraySize() != f->getArg(2)) fatal("std::to_string looks different now");
    std::vector<Type*> types;
    for (auto& a : f->args()) types.push_back(a.getType());
    types.push_back(ptr), types.push_back(ptr);
    auto* body = Function::Create(FunctionType::get(f->getReturnType(), types, false), Function::InternalLinkage, f->getName() + ".typed", m);
    body->copyAttributesFrom(f);
    body->setLinkage(Function::InternalLinkage), body->setComdat(nullptr);
    body->splice(body->end(), f);
    for (unsigned i = 0; i < 4; i++) f->getArg(i)->replaceAllUsesWith(body->getArg(i));
    IRBuilder<> b(BasicBlock::Create(ctx, "", f));
    auto* storage = b.CreateAlloca(state->getAllocatedType()); storage->setAlignment(state->getAlign());
    auto* bytes = b.CreateAlloca(buffer->getAllocatedType(), f->getArg(2)); bytes->setAlignment(buffer->getAlign());
    b.CreateCall(start->getCalledFunction(), {storage});
    b.CreateCall(body, {f->getArg(0), f->getArg(1), f->getArg(2), f->getArg(3), bytes, storage});
    b.CreateCall(finish->getCalledFunction(), {storage});
    b.CreateRetVoid();
    start->eraseFromParent(), finish->eraseFromParent();
    buffer->replaceAllUsesWith(body->getArg(4)), buffer->eraseFromParent();
    state->replaceAllUsesWith(body->getArg(5)), state->eraseFromParent();
    return body;
}

void Program::run() {
    if (!m.getModuleInlineAsm().empty()) {
        std::ofstream(dir + "module.s") << m.getModuleInlineAsm() << "\n.section .note.GNU-stack,\"\",@progbits\n";
        m.setModuleInlineAsm("");
    }
    std::vector<Function*> own;
    for (auto& f : m) if (!f.isDeclaration() && !f.hasFnAttribute("tries")) own.push_back(&f);
    for (auto& f : own) f = formatter(f);
    U number_ = 0;
    for (auto* f : own) {
        active = f;
        std::vector<InvokeInst*> inv;
        for (auto& bb : *f) if (auto* i = dyn_cast<InvokeInst>(bb.getTerminator())) inv.push_back(i);
        for (auto* i : inv) changeToCall(i); // see Catches: all other exceptions end the program
        removeUnreachableBlocks(*f);
        lanewise(*f);
        Native n;
        n.name = number("pxf", number_++);
        for (auto& a : f->args()) for (auto& q : shape(a.getType())) n.args.push_back(q.type);
        for (auto& q : shape(f->getReturnType())) n.rets.push_back(q.type);
        native.insert({f, n});
    }
    for (auto& [f, n] : native) {
        n.outside = !f->hasLocalLinkage() && !f->hasLinkOnceLinkage();
        for (auto* u : f->users()) { auto* call = dyn_cast<CallInst>(u); if (!call || !native.count(call->getFunction()) || !direct(call, f) || is_contained(call->args(), f)) n.outside = true; }
        bool plain = n.rets.size() <= 1;
        for (auto& t : n.args) plain &= !isvec(t);
        for (auto& t : n.rets) plain &= !isvec(t);
        if (n.outside) n.door = plain ? n.name : "pxe" + n.name.substr(3);
    }
    std::ofstream signatures(dir + "signatures.jsonl"), coverage(dir + "coverage.tsv"), parts(dir + "parts.tsv");
    coverage << "name\tblocks\tregisters\toperations\toriginal\n";
    parts << "start\tcount\toffset\tbytes\tdecoded\n";
    {
        Compressed out(dir + "functions.jsonl.zst");
        U begin = 0, at = 0, raw = 0, pos = 0;
        auto close = [&] { out.write("", true); const U end = out.out.tellp(); parts << begin << "\t" << at - begin << "\t" << pos << "\t" << end - pos << "\t" << raw << "\n"; pos = end, begin = at, raw = 0; };
        for (auto& [f, n] : native) {
            active = f;
            Procedure one(*this, *f);
            one.write(out);
            raw += one.body.size() + 4096, ++at;
            signatures << "{\"name\":\"" << n.name << "\",\"args\":" << list(n.args) << ",\"rets\":" << list(n.rets) << ",\"export\":" << (n.door == n.name ? "true" : "false") << ",\"ops\":" << one.count << "}\n";
            coverage << n.name << "\t" << f->size() << "\t" << one.types.size() << "\t" << one.count << "\t" << f->getName().str() << "\n";
            if (!n.door.empty() && n.door != n.name) {
                out.write(way(*this, f, n)), ++at;
                const Door d = door(n.door, shape(f->getReturnType()), n.args);
                signatures << "{\"name\":\"" << n.door << "\",\"args\":" << list(d.args) << ",\"rets\":" << (d.ret == "v" ? "[]" : "[\"" + d.ret + "\"]") << ",\"export\":true,\"ops\":" << 2 * d.args.size() << "}\n";
            }
            if (raw > 4 << 20) close();
        }
        if (at > begin) close();
    }
    active = nullptr;
    {
        std::vector<const Door*> all;
        for (auto& [k, d] : services) all.push_back(&d);
        for (auto& [k, d] : constants) all.push_back(&d);
        std::sort(all.begin(), all.end(), [](auto* a, auto* b) { return a->name < b->name; });
        std::ofstream imports(dir + "imports.jsonl"), table(dir + "services.tsv");
        table << "name\tcalls\tkind\tsource\n";
        for (auto* d : all) {
            imports << "{\"name\":\"" << d->name << "\",\"args\":" << list(d->args) << ",\"ret\":\"" << d->ret << "\"" << (d->symbol.empty() ? "" : ",\"symbol\":" + quote(d->symbol)) << "}\n";
            table << d->name << "\t" << used[d->name] << "\t" << what[d->name] << "\n";
        }
    }
    for (auto& [f, n] : native) { auto link = f->getLinkage(); auto vis = f->getVisibility(); auto* comdat = f->getComdat(); f->deleteBody(); f->setLinkage(link), f->setVisibility(vis), f->setComdat(comdat); }
    // No other language runs the destructors on the way of an exception, so none may come past a function of the stream: whoever looks
    // for its catch and arrives at a way into the stream ends the program, with the stack of the throw still there.
    if (m.getFunction("__gxx_personality_v0")) {
        Type *i32 = Type::getInt32Ty(c), *p = PointerType::getUnqual(c);
        barrier = Function::Create(FunctionType::get(i32, {i32, i32, Type::getInt64Ty(c), p, p}, false), GlobalValue::InternalLinkage, number("pxq", 99999), m);
        IRBuilder<> b(BasicBlock::Create(c, "", barrier));
        auto *on = BasicBlock::Create(c, "", barrier), *end = BasicBlock::Create(c, "", barrier);
        b.CreateCondBr(b.CreateIsNotNull(b.CreateAnd(barrier->getArg(1), 8)), on, end); // a thread that is asked to end is no exception
        b.SetInsertPoint(on), b.CreateRet(b.getInt32(8));
        b.SetInsertPoint(end), ending(b, barrier->getArg(3));
    }
    for (auto& [f, n] : native) { f->setPersonalityFn(nullptr); if (n.outside) wrapper(f, n); else if (f->use_empty()) f->eraseFromParent(); else fatal("still used: " + f->getName()); }
    {
        // Where the data lies: one table, and for what belongs to this unit alone also its own name.
        std::ofstream out(dir + "globals.jsonl");
        std::vector<Constant*> row;
        std::vector<S> about; // before any of them gets another name
        for (auto& [k, i] : globals) {
            auto* g = dyn_cast<GlobalVariable>(k);
            about.push_back(",\"name\":" + quote(k->getName()) + ",\"mark\":\"" + (g && g->hasInitializer() ? mark(*g, dl) : "") + "\"");
        }
        for (auto& [k, i] : globals) {
            row.push_back(k);
            S own;
            auto* g = dyn_cast<GlobalVariable>(k);
            if (g && g->hasLocalLinkage()) { own = number("pxd", i); g->setName(own); g->setLinkage(GlobalValue::ExternalLinkage); g->setVisibility(GlobalValue::HiddenVisibility); }
            out << "{\"index\":" << i << ",\"symbol\":" << quote(own) << ",\"bytes\":" << (g && g->getValueType()->isSized() ? U(dl.getTypeAllocSize(g->getValueType())) : 0) << ",\"constant\":" << (g && g->isConstant() ? "true" : "false") << about[i] << "}\n";
        }
        auto* type = ArrayType::get(PointerType::getUnqual(c), row.size());
        auto* t = new GlobalVariable(m, type, true, GlobalValue::ExternalLinkage, ConstantArray::get(type, row), "pxt" + base);
        t->setVisibility(GlobalValue::HiddenVisibility);
        auto* f = Function::Create(FunctionType::get(PointerType::getUnqual(c), false), GlobalValue::ExternalLinkage, "pxa" + base, m);
        IRBuilder<>(BasicBlock::Create(c, "", f)).CreateRet(t);
    }
    {
        // How far a thread's own data lies from the thread's address, so that nobody has to call for it.
        S text;
        for (auto& [n, g] : threads) {
            if (g->hasPrivateLinkage()) g->setLinkage(GlobalValue::InternalLinkage);
            text += ".globl " + n + "\n.hidden " + n + "\n" + n + ": .long \"" + g->getName().str() + "\"@tpoff\n";
        }
        if (!text.empty()) m.setModuleInlineAsm(".section .rodata\n.balign 4\n" + text + ".text\n");
    }
    if (verifyModule(m, &errs())) fatal("the bridge is not valid");
    std::error_code ec;
    raw_fd_ostream os(dir + "bridge.bc", ec, sys::fs::OF_None);
    WriteBitcodeToFile(m, os);
}

// Exceptions. A function that names what it catches (`catch (const std::bad_alloc&)`) expects it, as a store that finds its page full
// by the throw. In such a function small functions that could throw are put where they are called, and each call out to C++ goes
// through a function of the bridge that says what was thrown, by way of one place on the stack. What follows is plain code: the
// destructors, the choice of the catch and the catch itself. All other exceptions end the program, and so does one from a function
// that was too long for this.
struct Catches {
    Module& m; LLVMContext& c; S base;
    unsigned next = 0;
    std::map<const Function*, U> sizes;
    std::map<const Value*, int> kinds;
    std::set<Function*> copied;
    static constexpr U much = 1000, endless = 1 << 30;

    static bool throws(const CallBase& call) { auto* g = call.getCalledFunction(); return !call.doesNotThrow() && !(g && g->doesNotThrow()); }
    static bool names(const LandingPadInst& l) { for (unsigned k = 0; k < l.getNumClauses(); ++k) if (l.isCatch(k) && !isa<ConstantPointerNull>(l.getClause(k))) return true; return false; }
    static bool catches(const InvokeInst& i) { // and not only to end the program, as `noexcept` does
        auto& l = *i.getLandingPadInst();
        for (auto& o : *l.getParent()) if (auto* call = dyn_cast<CallInst>(&o)) if (auto* g = call->getCalledFunction(); g && g->getName() == "__clang_call_terminate") return false;
        for (unsigned k = 0; k < l.getNumClauses(); ++k) if (l.isCatch(k)) return true;
        return false;
    }
    int kind(const Value* type) { return kinds.try_emplace(type, int(kinds.size()) + 1).first->second; }
    // How much it is with all that it calls and that could throw.
    U size(const Function* f) {
        if (auto it = sizes.find(f); it != sizes.end()) return it->second;
        sizes[f] = endless; // it calls itself
        U n = 0;
        for (auto& i : instructions(*f)) {
            ++n;
            if (auto* call = dyn_cast<CallBase>(&i)) if (auto* g = call->getCalledFunction(); g && !g->isDeclaration() && throws(*call)) n += size(g);
        }
        return sizes[f] = std::min(n, endless);
    }
    static std::vector<InvokeInst*> calls(Function& f) {
        std::vector<InvokeInst*> v;
        for (auto& b : f) if (auto* i = dyn_cast<InvokeInst>(b.getTerminator())) if (throws(*i) && catches(*i)) v.push_back(i);
        return v;
    }
    void shorten(Function& f) {
        for (bool more = true; more;) {
            more = false;
            for (auto* i : calls(f)) {
                auto* g = i->getCalledFunction();
                if (!g || g->isDeclaration() || size(g) > much || g->getFnAttribute("target-features") != f.getFnAttribute("target-features")) continue;
                InlineFunctionInfo how;
                if (InlineFunction(*i, how).isSuccess()) { copied.insert(g), more = true; break; }
            }
        }
    }
    void outside(InvokeInst* i, Value* slot, StructType* thrown) {
        auto& f = *i->getFunction();
        std::vector<Value*> args(i->arg_begin(), i->arg_end());
        const bool pointer = !i->getCalledFunction();
        if (pointer) args.push_back(i->getCalledOperand());
        args.push_back(slot);
        std::vector<Type*> types;
        for (auto* a : args) types.push_back(a->getType());
        auto* w = Function::Create(FunctionType::get(i->getType(), types, false), GlobalValue::InternalLinkage, "pxq" + base + "_" + str(next++), m);
        w->setPersonalityFn(f.getPersonalityFn()), w->addFnAttr("tries");
        for (auto* a : {"target-features", "target-cpu", "tune-cpu", "min-legal-vector-width"}) if (f.hasFnAttribute(a)) w->addFnAttr(f.getFnAttribute(a));
        auto *start = BasicBlock::Create(c, "", w), *good = BasicBlock::Create(c, "", w), *bad = BasicBlock::Create(c, "", w);
        IRBuilder<> b(start);
        auto* to = w->getArg(w->arg_size() - 1);
        auto* call = cast<InvokeInst>(i->clone());
        call->dropUnknownNonDebugMetadata(), call->setDebugLoc(DebugLoc());
        for (unsigned k = 0; k < i->arg_size(); ++k) call->setArgOperand(k, w->getArg(k));
        if (pointer) call->setCalledOperand(w->getArg(i->arg_size()));
        call->setNormalDest(good), call->setUnwindDest(bad);
        b.Insert(call);
        b.SetInsertPoint(good);
        b.CreateStore(ConstantPointerNull::get(b.getPtrTy()), to);
        if (i->getType()->isVoidTy()) b.CreateRetVoid(); else b.CreateRet(call);
        b.SetInsertPoint(bad);
        auto* l = cast<LandingPadInst>(i->getLandingPadInst()->clone());
        l->setDebugLoc(DebugLoc());
        b.Insert(l);
        // The number of a type is another one in every function of C++. Here it is the same in the whole file.
        Value *own = b.CreateExtractValue(l, 1), *number = b.getInt32(0);
        for (unsigned k = 0; k < l->getNumClauses(); ++k) if (auto* type = l->getClause(k); l->isCatch(k) && !isa<ConstantPointerNull>(type))
            number = b.CreateSelect(b.CreateICmpEQ(own, b.CreateIntrinsic(Intrinsic::eh_typeid_for, {}, {type})), b.getInt32(kind(type)), number);
        b.CreateStore(b.CreateExtractValue(l, 0), to);
        b.CreateStore(number, b.CreateStructGEP(thrown, to, 1));
        if (i->getType()->isVoidTy()) b.CreateRetVoid(); else b.CreateRet(Constant::getNullValue(i->getType()));

        b.SetInsertPoint(i);
        auto* now = b.CreateCall(w, args);
        b.CreateCondBr(b.CreateIsNull(b.CreateLoad(b.getPtrTy(), slot)), i->getNormalDest(), i->getUnwindDest());
        i->replaceAllUsesWith(now);
        i->eraseFromParent();
    }
    void plain(Function& f) {
        shorten(f);
        IRBuilder<> b(&*f.getEntryBlock().getFirstInsertionPt());
        auto* thrown = StructType::get(b.getPtrTy(), b.getInt32Ty());
        auto* slot = b.CreateAlloca(thrown);
        std::set<BasicBlock*> arrivals;
        for (auto* i : calls(f)) {
            auto* g = i->getCalledFunction();
            if (i->isInlineAsm() || i->hasOperandBundles() || i->getFunctionType()->isVarArg() || (g && !g->isDeclaration())) continue;
            arrivals.insert(i->getUnwindDest());
            outside(i, slot, thrown);
        }
        std::vector<InvokeInst*> others;
        for (auto& o : f) if (auto* i = dyn_cast<InvokeInst>(o.getTerminator())) others.push_back(i);
        for (auto* i : others) changeToCall(i);
        for (auto* o : arrivals) {
            auto* l = o->getLandingPadInst();
            b.SetInsertPoint(l);
            Value* v = b.CreateInsertValue(PoisonValue::get(thrown), b.CreateLoad(b.getPtrTy(), slot), 0);
            l->replaceAllUsesWith(b.CreateInsertValue(v, b.CreateLoad(b.getInt32Ty(), b.CreateStructGEP(thrown, slot, 1)), 1));
            l->eraseFromParent();
        }
        removeUnreachableBlocks(f);
        std::vector<Instruction*> ends;
        for (auto& i : instructions(f)) if (isa<ResumeInst>(i) || (isa<IntrinsicInst>(i) && cast<IntrinsicInst>(i).getIntrinsicID() == Intrinsic::eh_typeid_for)) ends.push_back(&i);
        for (auto* i : ends) {
            b.SetInsertPoint(i);
            if (isa<ResumeInst>(i)) ending(b, b.CreateExtractValue(i->getOperand(0), 0));
            else i->replaceAllUsesWith(b.getInt32(kind(i->getOperand(0))));
            i->eraseFromParent();
        }
    }
    void run() {
        std::vector<Function*> all;
        for (auto& f : m) for (auto& b : f) if (auto* l = b.getLandingPadInst(); l && names(*l)) { all.push_back(&f); break; }
        for (auto* f : all) plain(*f);
        for (bool more = true; more;) {
            more = false;
            for (auto it = copied.begin(); it != copied.end();) if ((*it)->isDefTriviallyDead()) (*it)->eraseFromParent(), it = copied.erase(it), more = true; else ++it;
        }
        if (verifyModule(m, &errs())) fatal("the catches are not valid");
    }
};

// What was found true by way of a loop that turns out false counts no more.
static void unsure(std::map<Value*, bool>& sure) { for (auto it = sure.begin(); it != sure.end();) it = it->second ? sure.erase(it) : std::next(it); }

// Where LLVM takes parts out of a bundle of lanes, it often makes one whole number of 128 to 512 bits of it and shifts that.
// No language has such numbers. Here they become lanes of i32 again.
struct Wide {
    std::map<Value*, Value*> done;
    std::map<Value*, bool> sure;
    static unsigned parts(Type* t) { return t->isIntegerTy(128) ? 4 : t->isIntegerTy(256) ? 8 : t->isIntegerTy(512) ? 16 : 0; }
    static bool whole32(Value* v) { auto* k = dyn_cast<ConstantInt>(v); return k && k->getValue().ult(512) && k->getZExtValue() % 32 == 0; }
    bool can(Value* v) {
        if (auto it = sure.find(v); it != sure.end()) return it->second;
        sure[v] = true; // a loop of phis asks for itself
        bool ok = false;
        if (isa<ConstantInt>(v) || isa<UndefValue>(v)) ok = true;
        else if (auto* b = dyn_cast<BitCastInst>(v)) ok = b->getSrcTy()->isVectorTy();
        else if (auto* t = dyn_cast<TruncInst>(v)) ok = parts(t->getSrcTy()) && can(t->getOperand(0));
        else if (auto* l = dyn_cast<LoadInst>(v)) ok = l->isSimple();
        else if (auto* o = dyn_cast<BinaryOperator>(v)) {
            const auto c = o->getOpcode();
            if (c == Instruction::LShr || c == Instruction::Shl) ok = whole32(o->getOperand(1)) && can(o->getOperand(0));
            else if (c == Instruction::And || c == Instruction::Or || c == Instruction::Xor) ok = can(o->getOperand(0)) && can(o->getOperand(1));
        } else if (auto* f = dyn_cast<PHINode>(v)) { ok = true; for (auto& i : f->incoming_values()) ok = ok && can(i); }
        else if (auto* e = dyn_cast<ExtractElementInst>(v)) ok = isa<BitCastInst>(e->getVectorOperand()) && isa<ConstantInt>(e->getIndexOperand());
        if (!ok) unsure(sure);
        return sure[v] = ok;
    }
    Value* lanesOf(Value* v) {
        if (auto it = done.find(v); it != done.end()) return it->second;
        const unsigned n = parts(v->getType());
        auto* t = FixedVectorType::get(Type::getInt32Ty(v->getContext()), n);
        if (isa<UndefValue>(v)) return Constant::getNullValue(t);
        if (auto* k = dyn_cast<ConstantInt>(v)) {
            SmallVector<uint32_t> bits;
            for (unsigned i = 0; i < n; ++i) bits.push_back(uint32_t(k->getValue().extractBitsAsZExtValue(32, i * 32)));
            return ConstantDataVector::get(v->getContext(), bits);
        }
        auto* I = cast<Instruction>(v);
        if (auto* f = dyn_cast<PHINode>(I)) {
            auto* p = PHINode::Create(t, f->getNumIncomingValues(), "", f);
            done[v] = p;
            for (unsigned i = 0; i < f->getNumIncomingValues(); ++i) p->addIncoming(lanesOf(f->getIncomingValue(i)), f->getIncomingBlock(i));
            return p;
        }
        IRBuilder<> at(I);
        auto pick = [&](Value* x, int by, unsigned from) { // lane i is lane i + by, and 0 beyond either end
            SmallVector<int> m;
            for (int i = 0; i < int(n); ++i) m.push_back(i + by >= 0 && i + by < int(from) ? i + by : int(from));
            return at.CreateShuffleVector(x, Constant::getNullValue(x->getType()), m);
        };
        Value* r;
        if (isa<BitCastInst>(I)) r = at.CreateBitCast(I->getOperand(0), t);
        else if (isa<TruncInst>(I)) r = pick(lanesOf(I->getOperand(0)), 0, parts(I->getOperand(0)->getType()));
        else if (auto* l = dyn_cast<LoadInst>(I)) r = at.CreateAlignedLoad(t, l->getPointerOperand(), l->getAlign());
        else if (auto* e = dyn_cast<ExtractElementInst>(I)) {
            const unsigned all = n * cast<FixedVectorType>(e->getVectorOperandType())->getNumElements();
            auto* x = at.CreateBitCast(cast<BitCastInst>(e->getVectorOperand())->getOperand(0), FixedVectorType::get(at.getInt32Ty(), all));
            r = pick(x, int(cast<ConstantInt>(e->getIndexOperand())->getZExtValue() * n), all);
        }
        else if (I->getOpcode() == Instruction::LShr || I->getOpcode() == Instruction::Shl) {
            const int by = int(cast<ConstantInt>(I->getOperand(1))->getZExtValue() / 32);
            r = pick(lanesOf(I->getOperand(0)), I->getOpcode() == Instruction::LShr ? by : -by, n);
        } else r = at.CreateBinOp(cast<BinaryOperator>(I)->getOpcode(), lanesOf(I->getOperand(0)), lanesOf(I->getOperand(1)));
        return done[v] = r;
    }
    void run(Function& F) {
        std::vector<Instruction*> ends;
        for (auto& I : instructions(F)) {
            const unsigned n = I.getNumOperands() ? parts(I.getOperand(0)->getType()) : 0;
            if (n && !isa<Constant>(I.getOperand(0)) && ((isa<TruncInst>(I) && I.getType()->getIntegerBitWidth() <= 64) || (isa<BitCastInst>(I) && I.getType()->isVectorTy()) || (isa<StoreInst>(I) && cast<StoreInst>(I).isSimple())) && can(I.getOperand(0))) ends.push_back(&I);
        }
        std::vector<WeakVH> gone(ends.begin(), ends.end()); // a tracking one would follow to the new value
        for (auto* I : ends) {
            IRBuilder<> at(I);
            Value* x = lanesOf(I->getOperand(0));
            if (auto* o = dyn_cast<StoreInst>(I)) at.CreateAlignedStore(x, o->getPointerOperand(), o->getAlign());
            else if (isa<BitCastInst>(I)) I->replaceAllUsesWith(at.CreateBitCast(x, I->getType()));
            else {
                const unsigned w = I->getType()->getIntegerBitWidth();
                Value* r = w > 32 ? at.CreateBitCast(at.CreateShuffleVector(x, ArrayRef<int>{0, 1}), at.getInt64Ty()) : at.CreateExtractElement(x, uint64_t(0));
                I->replaceAllUsesWith(at.CreateTrunc(r, I->getType()));
            }
        }
        for (auto& end : gone) if (Value* v = end) {
            if (isa<StoreInst>(v)) cast<Instruction>(v)->eraseFromParent(); else RecursivelyDeleteTriviallyDeadInstructions(v);
        }
    }
};

// A test of 2 or 4 lanes gives LLVM a whole number of as many bits. No language has such numbers. Here they become i32 with zeros
// above: every way out of such a number takes the wide one instead.
struct Narrow {
    std::map<Value*, Value*> done;
    std::map<Value*, bool> sure;
    bool can(Value* v) {
        if (auto it = sure.find(v); it != sure.end()) return it->second;
        sure[v] = true; // a loop of phis asks for itself
        bool ok = false;
        if (isa<ConstantInt>(v) || isa<UndefValue>(v)) ok = true;
        else if (auto* b = dyn_cast<BitCastInst>(v)) ok = tests(b->getSrcTy());
        else if (auto* t = dyn_cast<TruncInst>(v)) ok = !name(t->getSrcTy()).empty() || (odd(t->getSrcTy()) && can(t->getOperand(0)));
        else if (auto* z = dyn_cast<ZExtInst>(v)) ok = z->getSrcTy()->isIntegerTy(1) || can(z->getOperand(0));
        else if (auto* o = dyn_cast<BinaryOperator>(v)) ok = !is_contained({Instruction::AShr, Instruction::SDiv, Instruction::SRem}, o->getOpcode()) && can(o->getOperand(0)) && can(o->getOperand(1));
        else if (auto* s = dyn_cast<SelectInst>(v)) ok = can(s->getTrueValue()) && can(s->getFalseValue());
        else if (auto* f = dyn_cast<PHINode>(v)) { ok = true; for (auto& i : f->incoming_values()) ok = ok && can(i); }
        if (!ok) unsure(sure);
        return sure[v] = ok;
    }
    Value* whole(Value* v) {
        if (auto it = done.find(v); it != done.end()) return it->second;
        auto* t = Type::getInt32Ty(v->getContext());
        if (isa<UndefValue>(v)) return ConstantInt::get(t, 0);
        if (auto* k = dyn_cast<ConstantInt>(v)) return ConstantInt::get(t, k->getZExtValue());
        auto* I = cast<Instruction>(v);
        const uint64_t bits = maskTrailingOnes<uint64_t>(v->getType()->getIntegerBitWidth());
        if (auto* f = dyn_cast<PHINode>(I)) {
            auto* p = PHINode::Create(t, f->getNumIncomingValues(), "", f);
            done[v] = p;
            for (unsigned i = 0; i < f->getNumIncomingValues(); ++i) p->addIncoming(whole(f->getIncomingValue(i)), f->getIncomingBlock(i));
            return p;
        }
        IRBuilder<> at(I->getNextNode());
        Value* r;
        if (isa<BitCastInst>(I)) r = at.CreateZExt(I, t); // the stream writes this pair as one mask
        else if (isa<TruncInst>(I)) r = at.CreateAnd(odd(I->getOperand(0)->getType()) ? whole(I->getOperand(0)) : at.CreateZExtOrTrunc(I->getOperand(0), t), bits);
        else if (isa<ZExtInst>(I)) r = odd(I->getOperand(0)->getType()) ? whole(I->getOperand(0)) : at.CreateZExt(I->getOperand(0), t);
        else if (auto* s = dyn_cast<SelectInst>(I)) r = at.CreateSelect(s->getCondition(), whole(s->getTrueValue()), whole(s->getFalseValue()));
        else r = at.CreateAnd(at.CreateBinOp(cast<BinaryOperator>(I)->getOpcode(), whole(I->getOperand(0)), whole(I->getOperand(1))), bits);
        return done[v] = r;
    }
    void run(Function& F) {
        std::vector<Instruction*> ends;
        for (auto& I : instructions(F)) {
            auto* x = I.getNumOperands() ? I.getOperand(0) : nullptr;
            if (!x || !odd(x->getType()) || isa<Constant>(x)) continue;
            auto* c = dyn_cast<ICmpInst>(&I);
            const bool out = c ? !c->isSigned() && can(c->getOperand(1)) : (isa<ZExtInst>(I) || isa<TruncInst>(I) || isa<UIToFPInst>(I)) && !name(I.getType()).empty() && !(isa<ZExtInst>(I) && isa<BitCastInst>(x));
            if (out && can(x)) ends.push_back(&I);
        }
        std::vector<WeakVH> gone(ends.begin(), ends.end());
        for (auto* I : ends) {
            Value* x = whole(I->getOperand(0));
            Value* y = isa<ICmpInst>(I) ? whole(I->getOperand(1)) : nullptr;
            IRBuilder<> at(I);
            I->replaceAllUsesWith(y ? at.CreateICmp(cast<ICmpInst>(I)->getPredicate(), x, y) : isa<UIToFPInst>(I) ? at.CreateUIToFP(x, I->getType()) : at.CreateZExtOrTrunc(x, I->getType()));
        }
        for (auto& end : gone) if (Value* v = end) RecursivelyDeleteTriviallyDeadInstructions(v);
    }
};

int main(int argc, char** argv) {
    if (argc != 5) return errs() << "stream input.bc OUT BASE ELSEWHERE\n", 2;
    LLVMContext ctx;
    SMDiagnostic e;
    auto m = parseIRFile(argv[1], e, ctx);
    if (!m) return e.print(argv[0], errs()), 2;
    if (auto ec = sys::fs::create_directories(argv[2])) fatal(ec.message());
    if (m->getDataLayout().isBigEndian() || m->getDataLayout().getPointerSize() != 8) fatal("not a 64-bit machine");
    std::ifstream elsewhere(argv[4]);
    for (S name; std::getline(elsewhere, name);) if (auto* f = m->getFunction(name)) f->deleteBody(), f->setComdat(nullptr); // another file of the unit has the one that counts
    Catches{*m, ctx, argv[3]}.run();
    for (auto& F : *m) Wide().run(F), Narrow().run(F);
    Program(*m, argv[2], argv[3]).run();
}
