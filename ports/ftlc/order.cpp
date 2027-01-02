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
// And each float that becomes an unsigned number: file, begin, end, and what goes round it.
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
    ASTContext& c; SourceManager& sm; Effects effects; std::set<std::pair<unsigned, unsigned>> seen, wrapped; unsigned missed = 0;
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

    bool VisitCallExpr(CallExpr* e) {
        if (!calls) return true;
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
        const FunctionDecl* f = e->getDirectCallee();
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
