// order calls FOLDER UNIT -- FLAGS   finds the calls in a unit whose result depends on which argument is worked out first, and the names below.
// order names FOLDER UNIT -- FLAGS   only the names, for what g++ builds.
//
// C++ leaves that open. Clang, which builds the towns and the cables, goes from left to right, and FTLC from right to left. A town throws its
// dice in the arguments of its calls, so in FTLC other houses would stand there. order.py writes such a call so that its order is fixed.
// Prints one line of JSON for each call: file, begin, end, whether its result must be copied, and of each argument begin, end,
// whether it must be worked out in its place, whether it is a plain value, and the type to give it if it is only a list in braces.
//
// And the members of a class inside another that has an enumerator of the same name. C++ means the member. FTLC takes the enumerator and says
// nothing: StoneView::ground was Garden's Layer::ground, and so the number 1. For a member function it takes any data of that name. One line for
// each use: file, begin, end, and the text that says it.
//
// And each call of a function that the unit only declares, each stream that it reads from and what each thread of a cable runs: the same, for the
// notes of place.hpp.
//
// And each float that becomes an unsigned number: file, begin, end, and what goes round it.
//
// And each vector of 32 bytes that a function takes by value. FTLC takes it apart into four registers at the call, and the function writes it
// down in eight pieces and reads it whole, for which the processor waits: 63 instructions for two of them, where a reference takes 15. So it
// becomes a reference, of which the function makes its own copy first. Not where small.py has the function written into its caller.
//
// And each zero of a vector that is not written down, or only as {}: `I x; if (a) x = b;` or `I x{};` in a loop. To FTLC that is a plain 0, and
// it may write it into a register before the loop that holds another vector: in the light of the clouds the share of a neighbouring cell. A 0
// from Intel's own function is always right, see zero in same.hpp. It costs nothing where nobody reads it. A variable without a value is right
// C++ as long as it gets one in time, but FTLC takes a 0 for it, too.
#include "clang/AST/ASTConsumer.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/FrontendAction.h"
#include "clang/Lex/Lexer.h"
#include "clang/Tooling/CompilationDatabase.h"
#include "clang/Tooling/Tooling.h"
#include <map>
#include <set>
using namespace clang;

static std::string folder;
static bool calls;

// Whether working something out changes what lies outside of it.
struct Effects {
    std::map<const FunctionDecl*, bool> known;

    struct Look : RecursiveASTVisitor<Look> {
        Effects& all; const Decl* home; bool found = false; std::set<const ValueDecl*> changed;
        Look(Effects& a, const Decl* h) : all(a), home(h) {}
        bool shouldVisitImplicitCode() const { return false; }
        // A variable of the function that is looked at: what happens to it stays inside.
        bool own(const Expr* e) const {
            for (e = e ? e->IgnoreParenImpCasts() : nullptr; e;) {
                if (auto* m = dyn_cast<MemberExpr>(e)) { if (m->isArrow()) return false; e = m->getBase()->IgnoreParenImpCasts(); }
                else if (auto* s = dyn_cast<ArraySubscriptExpr>(e)) e = s->getBase()->IgnoreParenImpCasts();
                else if (auto* o = dyn_cast<CXXOperatorCallExpr>(e)) { if (o->getOperator() != OO_Subscript) return false; e = o->getArg(0)->IgnoreParenImpCasts(); }
                else if (auto* m = dyn_cast<CXXMemberCallExpr>(e)) e = m->getImplicitObjectArgument()->IgnoreParenImpCasts();
                else break;
            }
            if (!e) return false;
            if (isa<MaterializeTemporaryExpr, CXXConstructExpr, CXXTemporaryObjectExpr, CXXBindTemporaryExpr>(e)) return true;
            auto* r = dyn_cast<DeclRefExpr>(e); auto* v = r ? dyn_cast<VarDecl>(r->getDecl()) : nullptr;
            if (!v || !home || v->isStaticLocal() || v->hasGlobalStorage() || v->getType()->isReferenceType()) return false;
            for (const DeclContext* c = v->getDeclContext(); c; c = c->getParent()) if (Decl::castFromDeclContext(c) == home) return true;
            return false;
        }
        void change(const Expr* e) {
            if (own(e)) return;
            found = true;
            for (e = e ? e->IgnoreParenImpCasts() : nullptr; e;) {
                if (auto* m = dyn_cast<MemberExpr>(e)) { if (!isa<CXXThisExpr>(m->getBase()->IgnoreParenImpCasts())) e = m->getBase()->IgnoreParenImpCasts(); else { changed.insert(m->getMemberDecl()); return; } }
                else if (auto* s = dyn_cast<ArraySubscriptExpr>(e)) e = s->getBase()->IgnoreParenImpCasts();
                else { if (auto* r = dyn_cast<DeclRefExpr>(e)) changed.insert(r->getDecl()); return; }
            }
        }
        bool VisitUnaryOperator(UnaryOperator* u) { if (u->isIncrementDecrementOp()) change(u->getSubExpr()); return true; }
        bool VisitBinaryOperator(BinaryOperator* b) { if (b->isAssignmentOp()) change(b->getLHS()); return true; }
        bool TraverseLambdaExpr(LambdaExpr* l) { for (Expr* e : l->capture_inits()) if (e) TraverseStmt(e); return true; } // making one does nothing yet
        bool VisitCallExpr(CallExpr* c) {
            const FunctionDecl* f = c->getDirectCallee();
            if (!f) {
                const Expr* e = c->getCallee()->IgnoreParenImpCasts();
                if (auto* u = dyn_cast<UnresolvedLookupExpr>(e)) { // in a template
                    bool any = false;
                    for (const NamedDecl* d : u->decls()) if (auto* g = dyn_cast<FunctionDecl>(d->getUnderlyingDecl()->getAsFunction() ? d->getUnderlyingDecl()->getAsFunction() : nullptr)) any |= all.changes(g);
                    if (any) found = true;
                } else if (auto* m = dyn_cast<CXXDependentScopeMemberExpr>(e)) { if (!quiet(m->getMember().getAsString())) found = true; }
                else if (auto* m = dyn_cast<UnresolvedMemberExpr>(e)) { bool any = false; for (const NamedDecl* d : m->decls()) if (const FunctionDecl* g = d->getUnderlyingDecl()->getAsFunction()) any |= all.changes(g); if (any) found = true; }
                else if (!isa<UnresolvedLookupExpr>(e)) found = true;
                return true;
            }
            if (auto* m = dyn_cast<CXXMethodDecl>(f); m && !m->isStatic()) {
                const Expr* on = nullptr;
                if (auto* mc = dyn_cast<CXXMemberCallExpr>(c)) on = mc->getImplicitObjectArgument();
                else if (isa<CXXOperatorCallExpr>(c) && c->getNumArgs()) on = c->getArg(0);
                if (m->getParent()->isLambda()) { if (all.changes(f)) found = true; return true; }
                if (all.changes(f)) change(on);
                return true;
            }
            if (all.changes(f)) found = true;
            return true;
        }
        static bool quiet(const std::string& n) {
            static const std::set<std::string> names{"begin", "end", "size", "empty", "data", "front", "back", "find", "count", "at", "get", "c_str", "str", "length", "unit", "value", "first", "second", "load", "cross", "dot"};
            return names.count(n);
        }
    };

    bool changes(const FunctionDecl* f) {
        if (auto it = known.find(f->getCanonicalDecl()); it != known.end()) return it->second;
        bool& mine = known[f->getCanonicalDecl()]; mine = false; // one that calls itself
        const FunctionDecl* body = nullptr;
        if (f->isInStdNamespace() || f->getBuiltinID()) {
            static const std::set<std::string> loud{"push_back", "emplace_back", "pop_back", "insert", "erase", "clear", "resize", "swap", "assign", "emplace", "exchange", "fetch_add", "store", "reset", "append", "try_emplace", "operator="};
            return known[f->getCanonicalDecl()] = loud.count(f->getNameAsString());
        }
        if (const FunctionDecl* from = f->getTemplateInstantiationPattern()) f = from;
        if (!f->hasBody(body)) {
            auto* m = dyn_cast<CXXMethodDecl>(f);
            const bool plain = f->isExternC() && f->getReturnType()->isFloatingType(); // the C library's functions
            return known[f->getCanonicalDecl()] = !(plain || f->isDefaulted() || m && (m->isConst() || isa<CXXConstructorDecl>(m)));
        }
        Look look(*this, body); look.TraverseStmt(body->getBody());
        return known[f->getCanonicalDecl()] = look.found;
    }
};

struct Find : RecursiveASTVisitor<Find> {
    ASTContext& c; SourceManager& sm; Effects effects; std::set<std::pair<unsigned, unsigned>> seen, wrapped; unsigned missed = 0, classes = 0;
    explicit Find(ASTContext& a) : c(a), sm(a.getSourceManager()) {}

    struct Reads : RecursiveASTVisitor<Reads> {
        std::set<const ValueDecl*> read;
        bool VisitImplicitCastExpr(ImplicitCastExpr* e) {
            if (e->getCastKind() != CK_LValueToRValue) return true;
            const Expr* s = e->getSubExpr()->IgnoreParenImpCasts();
            while (auto* m = dyn_cast<MemberExpr>(s)) { read.insert(m->getMemberDecl()); s = m->getBase()->IgnoreParenImpCasts(); }
            if (auto* r = dyn_cast<DeclRefExpr>(s)) read.insert(r->getDecl());
            return true;
        }
    };

    // in.read(...) of a stream becomes ftl_place::stream(in).read(...), see place.hpp.
    bool VisitCXXMemberCallExpr(CXXMemberCallExpr* e) {
        const CXXMethodDecl* m = e->getMethodDecl();
        if (!m || m->getNameAsString() != "read" || m->getParent()->getNameAsString() != "basic_istream") return true;
        auto* callee = dyn_cast<MemberExpr>(e->getCallee()->IgnoreParens());
        if (callee->isArrow()) miss(e, "a stream read through a pointer"); else wrap(callee->getBase(), "ftl_place::stream");
        return true;
    }
    void wrap(const Expr* e, const char* with) {
        const CharSourceRange whole = Lexer::makeFileCharRange(CharSourceRange::getTokenRange(e->getSourceRange()), sm, c.getLangOpts());
        if (whole.isInvalid()) { miss(e, "a macro, around what belongs into another"); return; }
        const FileEntry* file = sm.getFileEntryForID(sm.getFileID(whole.getBegin()));
        const unsigned b = sm.getFileOffset(whole.getBegin()), n = sm.getFileOffset(whole.getEnd());
        if (!file || !StringRef(file->tryGetRealPathName()).starts_with(folder) || !wrapped.insert({file->getUID() * 0x10000000u + b, n}).second) return;
        llvm::outs() << "{\"file\":\"" << file->tryGetRealPathName() << "\",\"begin\":" << b << ",\"end\":" << n << ",\"wrap\":\"" << with << "\"}\n";
    }
    bool TraverseCXXRecordDecl(CXXRecordDecl* r) { ++classes; const bool on = RecursiveASTVisitor::TraverseCXXRecordDecl(r); --classes; return on; }
    bool VisitCallExpr(CallExpr* e) {
        // f(...) that this unit only declares is another part's: ftl_away(f(...)), see place.hpp. Not inside of a class: of one that two parts have,
        // FTLC wants the same text in both. And a thread of a cable belongs to the cable.
        const FunctionDecl* f = e->getDirectCallee();
        if (!calls) {
            if (!classes && f && !f->isDefined() && !f->hasAttr<WeakAttr>() && !f->getTemplateInstantiationPattern() && !f->getBuiltinID() && !sm.isInSystemHeader(f->getLocation()) && !isa<CXXMethodDecl>(f)) wrap(e, "ftl_away");
            return true;
        }
        if (auto* m = dyn_cast_or_null<CXXMethodDecl>(f); m && e->getNumArgs() && m->getNameAsString() == "emplace_back")
            if (auto* list = dyn_cast<ClassTemplateSpecializationDecl>(m->getParent()))
                if (auto* of = list->getTemplateArgs()[0].getAsType()->getAsCXXRecordDecl(); of && of->getQualifiedNameAsString() == "std::thread") wrap(e->getArg(0), "ftl_place::same");
        unsigned first = 0;
        if (auto* o = dyn_cast<CXXOperatorCallExpr>(e)) { if (o->getOperator() != OO_Call) return true; first = 1; }
        if (e->getNumArgs() < first + 2) return true;
        struct Arg { const Expr* e; bool acts; std::set<const ValueDecl*> changed, read; };
        std::vector<Arg> args; int acts = 0;
        for (unsigned i = first; i < e->getNumArgs(); ++i) {
            const Expr* a = e->getArg(i); if (isa<CXXDefaultArgExpr>(a)) break;
            Effects::Look look(effects, nullptr); look.TraverseStmt(const_cast<Expr*>(a)); Reads r; r.TraverseStmt(const_cast<Expr*>(a));
            args.push_back({a, look.found, look.changed, r.read}); acts += look.found;
        }
        if (!acts) return true;
        bool clash = acts > 1;
        for (auto& a : args) if (!a.acts) for (auto& b : args) for (auto* v : b.changed) if (a.read.count(v)) { a.acts = true; clash = true; }
        if (!clash) return true;
        const auto place = [&](SourceRange r, unsigned& b, unsigned& n) {
            const CharSourceRange whole = Lexer::makeFileCharRange(CharSourceRange::getTokenRange(r), sm, c.getLangOpts()); // M_PI at its end is no harm
            if (whole.isInvalid()) return false;
            b = sm.getFileOffset(whole.getBegin()); n = sm.getFileOffset(whole.getEnd()); return n > b; };
        const FileEntry* file = sm.getFileEntryForID(sm.getFileID(sm.getExpansionLoc(e->getBeginLoc())));
        if (!file || !StringRef(file->tryGetRealPathName()).starts_with(folder)) return true;
        unsigned b, n;
        const FunctionProtoType* type = nullptr;
        if (f) type = f->getType()->getAs<FunctionProtoType>();
        std::string line;
        if (!place(e->getSourceRange(), b, n)) { miss(e, "in a macro"); return true; }
        if (!seen.insert({file->getUID() * 0x10000000u + b, n}).second) return true;
        bool ofStd = f && f->isInStdNamespace() && f->getReturnType()->isReferenceType(); // std::max of two temporaries refers to one of them
        if (auto* u = dyn_cast<UnresolvedLookupExpr>(e->getCallee()->IgnoreParenImpCasts())) for (const NamedDecl* d : u->decls()) ofStd |= d->isInStdNamespace();
        line = "{\"file\":\"" + file->tryGetRealPathName().str() + "\",\"begin\":" + std::to_string(b) + ",\"end\":" + std::to_string(n) + ",\"copy\":" + (ofStd ? "true" : "false") + ",\"args\":[";
        PrintingPolicy print(c.getLangOpts()); print.FullyQualifiedName = true; print.SuppressTagKeyword = true; print.SuppressUnwrittenScope = true;
        for (size_t i = 0; i < args.size(); ++i) {
            if (!place(args[i].e->getSourceRange(), b, n)) { if (args[i].acts) { miss(e, "an argument in a macro"); return true; } b = n = 0; }
            std::string list;
            if (args[i].acts && sm.getCharacterData(args[i].e->getBeginLoc())[0] == '{') {
                QualType t; if (type && i < type->getNumParams()) t = type->getParamType(i).getNonReferenceType().getUnqualifiedType(); else if (!isa<InitListExpr>(args[i].e)) t = args[i].e->getType();
                if (t.isNull() || t->isDependentType()) { miss(e, "a list in braces for a type that is not known"); return true; }
                list = t.getAsString(print);
            }
            line += std::string(i ? "," : "") + "[" + std::to_string(b) + "," + std::to_string(n) + "," + (args[i].acts ? "1" : "0") + "," + (args[i].e->isPRValue() ? "1" : "0") + ",\"" + list + "\"]";
        }
        llvm::outs() << line << "]}\n";
        return true;
    }
    static bool taken(const CXXRecordDecl* r, DeclarationName n, bool function) {
        if (!(r = r->getDefinition())) return false;
        for (const NamedDecl* d : r->lookup(n)) if (isa<EnumConstantDecl>(d) || function && isa<ValueDecl>(d) && !isa<FunctionDecl>(d)) return true;
        for (auto& b : r->bases()) if (auto* p = b.getType()->getAsCXXRecordDecl()) if (taken(p, n, function)) return true;
        return false;
    }
    void member(const Expr* e, const ValueDecl* d, SourceLocation at) {
        const DeclContext* home = d->getDeclContext();
        while (home && home->isRecord() && cast<RecordDecl>(home)->isAnonymousStructOrUnion()) home = home->getParent();
        auto* own = dyn_cast_or_null<CXXRecordDecl>(home);
        if (!own || !d->getDeclName().isIdentifier()) return;
        bool hidden = false;
        for (const DeclContext* p = own->getParent(); p; p = p->getParent()) if (auto* r = dyn_cast<CXXRecordDecl>(p)) hidden |= taken(r, d->getDeclName(), isa<CXXMethodDecl>(d));
        if (!hidden) return;
        const CharSourceRange whole = Lexer::makeFileCharRange(CharSourceRange::getTokenRange(at, at), sm, c.getLangOpts());
        if (whole.isInvalid()) { miss(e, "the name of a member in a macro, that a class around its own has too"); return; }
        const FileEntry* file = sm.getFileEntryForID(sm.getFileID(whole.getBegin()));
        const unsigned b = sm.getFileOffset(whole.getBegin()), n = sm.getFileOffset(whole.getEnd());
        if (!file || !StringRef(file->tryGetRealPathName()).starts_with(folder) || !seen.insert({file->getUID() * 0x10000000u + b, n}).second) return;
        llvm::outs() << "{\"file\":\"" << file->tryGetRealPathName() << "\",\"begin\":" << b << ",\"end\":" << n << ",\"text\":\"" << (isa<FieldDecl>(d) || isa<CXXMethodDecl>(d) && cast<CXXMethodDecl>(d)->isInstance() ? std::string("this->") : own->getNameAsString() + "::") << d->getName() << "\"}\n";
    }
    bool VisitMemberExpr(MemberExpr* m) {
        const Expr* on = m->getBase();
        while (auto* a = dyn_cast<MemberExpr>(on)) { auto* f = dyn_cast<FieldDecl>(a->getMemberDecl()); if (!f || !f->isAnonymousStructOrUnion()) break; on = a->getBase(); }
        if (on->isImplicitCXXThis() && (isa<FieldDecl>(m->getMemberDecl()) || isa<CXXMethodDecl>(m->getMemberDecl()))) member(m, m->getMemberDecl(), m->getMemberLoc());
        return true;
    }
    bool VisitDeclRefExpr(DeclRefExpr* r) {
        auto* v = dyn_cast<VarDecl>(r->getDecl()); auto* f = dyn_cast<CXXMethodDecl>(r->getDecl());
        if ((v && v->isStaticDataMember() || f && f->isStatic()) && !r->hasQualifier()) member(r, r->getDecl(), r->getLocation());
        return true;
    }
    // A float that becomes an unsigned number. See Whole in same.hpp.
    bool VisitCastExpr(CastExpr* e) {
        if (calls || e->getCastKind() != CK_FloatingToIntegral || !e->getType()->isUnsignedIntegerType() || c.getTypeSize(e->getType()) < 32) return true;
        const Expr* x = e->getSubExpr();
        if (Expr::EvalResult r; !x->isValueDependent() && x->EvaluateAsRValue(r, c)) return true;
        const CharSourceRange whole = Lexer::makeFileCharRange(CharSourceRange::getTokenRange(x->getSourceRange()), sm, c.getLangOpts());
        if (whole.isInvalid()) { miss(e, "a float that becomes unsigned in a macro"); return true; }
        const FileEntry* file = sm.getFileEntryForID(sm.getFileID(whole.getBegin()));
        const unsigned b = sm.getFileOffset(whole.getBegin()), n = sm.getFileOffset(whole.getEnd());
        if (file && StringRef(file->tryGetRealPathName()).starts_with(folder) && wrapped.insert({file->getUID() * 0x10000000u + b, n}).second)
            llvm::outs() << "{\"file\":\"" << file->tryGetRealPathName() << "\",\"begin\":" << b << ",\"end\":" << n << ",\"wrap\":\"FTL_WHOLE\"}\n";
        return true;
    }
    void edit(const FileEntry* file, unsigned b, unsigned e, const std::string& text) {
        llvm::outs() << "{\"file\":\"" << file->tryGetRealPathName() << "\",\"begin\":" << b << ",\"end\":" << e << ",\"text\":\"" << text << "\"}\n";
    }
    // The file, if it is one of ours and the place is not in a macro. The system's own macros, such as _MM_TRANSPOSE4_PS, need no care.
    const FileEntry* ours(SourceLocation l, const char* what) {
        const auto in = [&](SourceLocation at) { const FileEntry* f = sm.getFileEntryForID(sm.getFileID(at)); return f && StringRef(f->tryGetRealPathName()).starts_with(folder) ? f : nullptr; };
        if (!l.isMacroID()) return in(l);
        if (in(sm.getSpellingLoc(l)) && in(sm.getExpansionLoc(l))) { ++missed; llvm::errs() << l.printToString(sm) << ": " << what << " in a macro\n"; }
        return nullptr;
    }
    static bool anyType(QualType t) { return isa<TemplateTypeParmType, DependentNameType>(t.getCanonicalType()); }
    static bool plain(QualType t) { return t->isArithmeticType() || t->isEnumeralType(); }
    // The scene's F and V, one or three vectors. One without a value gets a 0, which costs nothing in a register; an array of them stays empty.
    bool lanes(const CXXRecordDecl* r) {
        if (c.getTypeAlign(c.getRecordType(r)) != 512 || c.getTypeSize(c.getRecordType(r)) > 3 * 512) return false;
        for (const CXXConstructorDecl* m : r->ctors()) if (m->getNumParams() == 1 && m->getParamDecl(0)->getType()->isSpecificBuiltinType(BuiltinType::Float)) return true;
        return false;
    }
    // What gives the vectors in a struct their 0, by name; what the struct sets up itself stays.
    std::string zeros(const CXXRecordDecl* r) {
        std::string all;
        if (!r->getNumBases()) for (const FieldDecl* f : r->fields()) {
            if (f->hasInClassInitializer() || f->getName().empty()) continue;
            const QualType t = f->getType().getCanonicalType(); std::string one;
            if (t->isVectorType()) one = "ftl_same::Zero()";
            else if (t->isConstantArrayType()) one = listed(t);
            else if (auto* in = t->getAsCXXRecordDecl(); in && !t->isDependentType() && in->isAggregate()) one = zeros(in);
            if (!one.empty() && r->isInStdNamespace()) return "{" + one + "}"; // std::array: FTLC's library may call its member by another name
            if (!one.empty()) all += (all.empty() ? "." : ",.") + f->getNameAsString() + "=" + one;
        }
        return all.empty() ? all : "{" + all + "}";
    }
    // What stands for {} where the type is no vector itself but holds some
    std::string listed(QualType t) {
        t = t.getCanonicalType();
        if (auto* a = c.getAsConstantArrayType(t)) {
            const unsigned n = a->getSize().getZExtValue();
            const std::string one = n > 16 ? "" : a->getElementType()->isVectorType() ? "ftl_same::Zero()" : listed(a->getElementType());
            std::string all;
            for (unsigned i = 0; i < n && !one.empty(); ++i) all += (i ? "," : "{") + one;
            return all.empty() ? all : all + "}";
        }
        auto* r = t->isDependentType() ? nullptr : t->getAsCXXRecordDecl();
        return r && (r = r->getDefinition()) && r->isAggregate() ? zeros(r) : std::string();
    }
    void empty(const InitListExpr* l, const std::string& text) {
        if (auto* written = l->getSyntacticForm()) l = written;
        if (text.empty() || l->getNumInits() || l->getLBraceLoc().isInvalid()) return;
        auto* file = ours(l->getLBraceLoc(), "a vector of zeros");
        if (!file || !ours(l->getRBraceLoc(), "a vector of zeros")) return;
        const unsigned b = sm.getFileOffset(l->getLBraceLoc()), n = sm.getFileOffset(l->getRBraceLoc()) + 1;
        if (seen.insert({file->getUID() * 0x10000000u + b, n}).second) edit(file, b, n, text);
    }
    // Every {}. Where the type stands before it, the rules below come first: the visitor goes from the outside in.
    bool VisitInitListExpr(InitListExpr* l) {
        const InitListExpr* full = l->isSemanticForm() ? l : l->getSemanticForm(); // it knows the type; what is written is visited alone
        if (full) empty(l, full->getType()->isVectorType() ? "ftl_same::Zero()" : listed(full->getType()));
        return true;
    }
    bool VisitFieldDecl(FieldDecl* f) {
        if (f->getInClassInitStyle() == ICIS_ListInit && f->getInClassInitializer() && f->getType()->isVectorType())
            if (auto* l = dyn_cast<InitListExpr>(f->getInClassInitializer()->IgnoreImplicit())) empty(l, "=ftl_same::Zero()");
        return true;
    }
    bool VisitVarDecl(VarDecl* v) {
        if (isa<ParmVarDecl>(v) || !v->hasLocalStorage() || v->isImplicit() || v->isCXXForRangeDecl() || v->isExceptionVariable() || v->isConstexpr() || v->getType().isVolatileQualified() || v->getName().empty()) return true;
        const QualType t = v->getType().getCanonicalType(); const std::string name = v->getNameAsString(), zero = "ftl_same::zero<decltype(" + name + ")>()";
        const Expr* e = v->getInit() ? v->getInit()->IgnoreImplicit() : nullptr;
        if (auto* l = dyn_cast_or_null<InitListExpr>(e)) { // {}
            if (t->isVectorType() || anyType(t)) empty(l, (v->getInitStyle() == VarDecl::ListInit ? "=" : "") + zero);
            return true;
        }
        if (e) { auto* made = dyn_cast<CXXConstructExpr>(e); if (!made || made->getNumArgs() || made->getParenOrBraceRange().isValid()) return true; }
        std::string text;
        if (plain(t)) text = "{}";
        else if (t->isVectorType() || anyType(t)) text = "=" + zero;
        else {
            auto* r = t->getAsCXXRecordDecl();
            if (!r || t->isDependentType() || !(r = r->getDefinition()) || c.getTypeSize(t) > 8 * 1024) return true;
            if (lanes(r)) text = "(0.f)";
            else if (r->isAggregate()) text = zeros(r);
            else if (r->hasTrivialDefaultConstructor() && r->isTriviallyCopyable() && c.getTypeAlign(t) >= 128) text = "=" + zero;
            if (text.empty()) return true;
        }
        if (sm.isMacroBodyExpansion(v->getLocation()) && (plain(t) || t->isVectorType() || anyType(t))) { // one text for every type that the macro is used with
            const SourceLocation at = sm.getSpellingLoc(v->getLocation());
            const FileEntry* file = ours(at, "");
            const unsigned b = sm.getFileOffset(at) + name.size();
            if (file && StringRef(sm.getCharacterData(at), name.size()) == name && seen.insert({file->getUID() * 0x10000000u + b, 1}).second) edit(file, b, b, "=ftl_same::Zero()");
            if (file) return true;
        }
        if (auto* file = ours(v->getLocation(), "a variable without a value")) {
            const unsigned b = sm.getFileOffset(v->getLocation()) + name.size();
            if (seen.insert({file->getUID() * 0x10000000u + b, 1}).second) edit(file, b, b, text);
        }
        return true;
    }
    // T{} and T()
    void none(SourceLocation type, SourceLocation open, SourceLocation close) {
        if (open.isInvalid() || close.isInvalid()) return;
        auto* file = ours(type, "a vector of zeros");
        if (!file || !ours(open, "a vector of zeros") || !ours(close, "a vector of zeros")) return;
        const unsigned b = sm.getFileOffset(type), o = sm.getFileOffset(open), n = sm.getFileOffset(close) + 1;
        if (!seen.insert({file->getUID() * 0x10000000u + o, n}).second) return;
        edit(file, b, b, "ftl_same::zero<"); edit(file, o, n, ">()");
    }
    bool VisitCXXFunctionalCastExpr(CXXFunctionalCastExpr* e) {
        auto* l = dyn_cast<InitListExpr>(e->getSubExpr()->IgnoreImplicit());
        if (l && !l->getNumInits() && e->getType()->isVectorType()) none(e->getBeginLoc(), l->getLBraceLoc(), l->getRBraceLoc());
        if (l && l->getNumInits() > 1 && (bits(e->getType()) == 512 || bits(e->getType()) == 256)) { // the same number in every place
            const unsigned n = bits(e->getType()) / c.getTypeSize(e->getType()->castAs<VectorType>()->getElementType());
            const auto text = [&](const Expr* x) { return Lexer::getSourceText(CharSourceRange::getTokenRange(x->IgnoreImpCasts()->getSourceRange()), sm, c.getLangOpts()).str(); };
            const std::string first = text(l->getInit(0));
            bool same = l->getNumInits() == n && !isa<InitListExpr>(l->getInit(0)->IgnoreImpCasts());
            for (const Expr* x : l->inits()) same &= text(x) == first && isa<DeclRefExpr, FloatingLiteral, IntegerLiteral, UnaryOperator>(x->IgnoreParenImpCasts()) && !x->HasSideEffects(c);
            const SourceLocation type = e->getBeginLoc(), open = l->getLBraceLoc(), close = l->getRBraceLoc();
            if (same && !type.isMacroID() && !close.isMacroID()) if (auto* file = ours(type, "a full vector")) {
                const unsigned b = sm.getFileOffset(type), o = sm.getFileOffset(open), end = sm.getFileOffset(close) + 1;
                if (seen.insert({file->getUID() * 0x10000000u + o, end}).second) { edit(file, b, b, "ftl_same::full<"); edit(file, o, end, ">(" + first + ")"); }
            }
        }
        return true;
    }
    bool VisitCXXScalarValueInitExpr(CXXScalarValueInitExpr* e) {
        if (e->getType()->isVectorType() && e->getTypeSourceInfo()) none(e->getBeginLoc(), Lexer::getLocForEndOfToken(e->getTypeSourceInfo()->getTypeLoc().getEndLoc(), 0, sm, c.getLangOpts()), e->getRParenLoc());
        return true;
    }
    bool VisitCXXUnresolvedConstructExpr(CXXUnresolvedConstructExpr* e) {
        if (!anyType(e->getTypeAsWritten())) return true;
        if (!e->getNumArgs()) none(e->getBeginLoc(), e->getLParenLoc(), e->getRParenLoc());
        else if (auto* l = dyn_cast<InitListExpr>(e->getArg(0)); l && e->getNumArgs() == 1 && !l->getNumInits()) none(e->getBeginLoc(), l->getLBraceLoc(), l->getRBraceLoc());
        return true;
    }
    // One of GNU's vectors, not of Intel's: those have names of their own.
    unsigned bits(QualType t) {
        for (QualType s = t.getNonReferenceType(); ; ) {
            if (auto* named = s->getAs<TypedefType>(); named && named->getDecl()->getName().starts_with("__m")) return 0;
            const QualType next = s.getSingleStepDesugaredType(c);
            if (next == s) return !s->isDependentType() && s->isVectorType() ? c.getTypeSize(s) : 0;
            s = next;
        }
    }
    // `a<b`, see choose.hpp: only the sign is written anew, as one of the same rank.
    void compared(const Expr* a, const Expr* b, BinaryOperatorKind op, SourceLocation at) {
        const auto fits = [&](const Expr* e) { return bits(e->getType()) == 512 || e->isTypeDependent() || e->getType()->isArithmeticType(); };
        if ((bits(a->getType()) != 512 && bits(b->getType()) != 512) || !fits(a) || !fits(b) || at.isMacroID()) return;
        const char *sign, *name;
        switch (op) {
        case BO_LT: sign = "<"; name = "less"; break; case BO_GT: sign = ">"; name = "more"; break; case BO_LE: sign = "<="; name = "upto"; break;
        case BO_GE: sign = ">="; name = "from"; break; case BO_EQ: sign = "=="; name = "even"; break; case BO_NE: sign = "!="; name = "odd"; break; default: return;
        }
        auto* file = ours(at, "a comparison of vectors"); if (!file) return;
        const std::string s = sign, back = s == "<" ? ">" : s == "<=" ? ">=" : s == ">" ? "<" : s == ">=" ? "<=" : s;
        const unsigned b0 = sm.getFileOffset(at);
        if (seen.insert({file->getUID() * 0x10000000u + b0, 3}).second) edit(file, b0, b0 + s.size(), " " + s + "ftl_same::" + name + back + " ");
    }
    bool VisitBinaryOperator(BinaryOperator* b) { if (b->isComparisonOp()) compared(b->getLHS(), b->getRHS(), b->getOpcode(), b->getOperatorLoc()); return true; }
    bool VisitCXXOperatorCallExpr(CXXOperatorCallExpr* e) { // in a template
        if (e->isComparisonOp() && e->getNumArgs() == 2 && e->getOperator() != OO_Spaceship) compared(e->getArg(0), e->getArg(1), BinaryOperator::getOverloadedOpcode(e->getOperator()), e->getOperatorLoc());
        return true;
    }
    // `a<b?a:b` of two vectors with names
    bool VisitConditionalOperator(ConditionalOperator* e) {
        auto* q = dyn_cast<BinaryOperator>(e->getCond()->IgnoreParenImpCasts());
        if (!q || (q->getOpcode() != BO_LT && q->getOpcode() != BO_GT) || e->getBeginLoc().isMacroID() || e->getEndLoc().isMacroID()) return true;
        const auto name = [&](const Expr* x) -> std::string {
            x = x->IgnoreParenImpCasts(); const Expr* of = x;
            while (auto* m = dyn_cast<MemberExpr>(of)) of = m->getBase()->IgnoreParenImpCasts();
            if (!isa<DeclRefExpr, CXXThisExpr>(of) || (bits(x->getType()) != 512 && bits(x->getType()) != 256)) return "";
            return Lexer::getSourceText(CharSourceRange::getTokenRange(x->getSourceRange()), sm, c.getLangOpts()).str(); };
        const std::string x = name(q->getLHS()), y = name(q->getRHS()), yes = name(e->getTrueExpr()), no = name(e->getFalseExpr());
        if (x.empty() || y.empty() || !((yes == x && no == y) || (yes == y && no == x)) || !c.hasSameUnqualifiedType(q->getLHS()->getType(), q->getRHS()->getType())) return true;
        auto* file = ours(e->getBeginLoc(), "a choice of vectors"); if (!file) return true;
        const unsigned b0 = sm.getFileOffset(e->getBeginLoc()), n = sm.getFileOffset(Lexer::getLocForEndOfToken(e->getEndLoc(), 0, sm, c.getLangOpts()));
        if (seen.insert({file->getUID() * 0x10000000u + b0, n}).second) edit(file, b0, n, std::string((q->getOpcode() == BO_LT) == (yes == x) ? "ftl_same::least(" : "ftl_same::most(") + yes + "," + no + ")");
        return true;
    }
    static bool halves(QualType t, ASTContext& c) {
        if (t->isDependentType() || t->isReferenceType() || t->isIncompleteType() || c.getTypeSize(t) != 256) return false;
        for (t = t.getCanonicalType(); !t->isVectorType();) {
            auto* r = t->getAsCXXRecordDecl();
            if (!r || r->field_empty()) return false;
            t = r->field_begin()->getType().getCanonicalType();
        }
        return true;
    }
    bool VisitFunctionDecl(FunctionDecl* f) {
        if (f->isImplicit() || f->isDefaulted() || f->isDeleted() || isa<CXXConstructorDecl>(f)) return true;
        unsigned seenAs = 0;
        for (const FunctionDecl* g : f->redecls()) { ++seenAs; if (g->hasAttr<AlwaysInlineAttr>()) return true; }
        const auto at = [&](SourceLocation l) { return sm.getFileOffset(l); };
        const Stmt* body = f->doesThisDeclarationHaveABody() ? f->getBody() : nullptr;
        if (body && (!isa<CompoundStmt>(body) || body->getBeginLoc().isMacroID() || body->getEndLoc().isMacroID())) return true;
        if (body && seenAs == 1 && at(body->getEndLoc()) - at(body->getBeginLoc()) <= 401) return true; // MOST in small.py
        const FileEntry* file = sm.getFileEntryForID(sm.getFileID(f->getLocation()));
        if (!file || !StringRef(file->tryGetRealPathName()).starts_with(folder)) return true;
        const auto edit = [&](unsigned b, unsigned e, const std::string& text) {
            llvm::outs() << "{\"file\":\"" << file->tryGetRealPathName() << "\",\"begin\":" << b << ",\"end\":" << e << ",\"text\":\"" << text << "\"}\n"; };
        std::string copies;
        for (const ParmVarDecl* p : f->parameters()) {
            if (!halves(p->getType(), c)) continue;
            const SourceLocation b = p->getBeginLoc(), type = p->getTypeSpecEndLoc();
            if (b.isMacroID() || type.isMacroID() || p->getLocation().isMacroID()) { ++missed; llvm::errs() << b.printToString(sm) << ": a vector by value in a macro\n"; continue; }
            if (!seen.insert({file->getUID() * 0x10000000u + at(b), 0}).second) return true;
            const bool fixed = p->getType().isConstQualified(); const std::string name = p->getNameAsString();
            if (!fixed) edit(at(b), at(b), "const ");
            if (name.empty()) { const unsigned e = at(Lexer::getLocForEndOfToken(type, 0, sm, c.getLangOpts())); edit(e, e, "&"); continue; }
            edit(at(p->getLocation()), at(p->getLocation()) + name.size(), (body ? "&ftl_" : "&") + name);
            copies += (fixed ? "const auto " : "auto ") + name + "=ftl_" + name + ";";
        }
        if (body && !copies.empty()) edit(at(body->getBeginLoc()), at(body->getBeginLoc()) + 1, "{" + copies);
        return true;
    }
    void miss(const Expr* e, const char* why) { ++missed; llvm::errs() << e->getBeginLoc().printToString(sm) << ": " << why << "\n"; }
};

struct Action : ASTFrontendAction {
    struct Consumer : ASTConsumer { void HandleTranslationUnit(ASTContext& c) override { Find f(c); f.TraverseDecl(c.getTranslationUnitDecl()); } };
    std::unique_ptr<ASTConsumer> CreateASTConsumer(CompilerInstance&, StringRef) override { return std::make_unique<Consumer>(); }
};

int main(int argc, const char** argv) {
    calls = std::string(argv[1]) == "calls"; folder = argv[2];
    std::vector<std::string> flags(argv + 5, argv + argc);
    tooling::FixedCompilationDatabase how(".", flags);
    tooling::ClangTool tool(how, {argv[3]});
    return tool.run(tooling::newFrontendActionFactory<Action>().get());
}
