// Outline an entry-block setjmp into a live native guard and a translated continuation.
// The module given to stream still owns the entire suffix, including both branches.
#include "llvm/Bitcode/BitcodeWriter.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Verifier.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/SourceMgr.h"
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>
using namespace llvm;

[[noreturn]] static void reject(const Twine &s) {
  errs() << "jump-guard: " << s << "\n";
  std::exit(2);
}
static void save(Module &m, const char *path) {
  if (verifyModule(m,&errs())) reject("module verification failed");
  std::error_code ec;
  raw_fd_ostream os(path,ec,sys::fs::CD_CreateNew);
  if(ec) reject(ec.message());
  WriteBitcodeToFile(m,os);
  os.close();
  if (os.has_error()) reject(os.error().message());
}

static void splitGuard(CallInst *j, Module &glue, std::string name) {
  Function *owner = j->getFunction();
  Module &m = *owner->getParent();
  auto &ctx = m.getContext();
  BasicBlock *entry = j->getParent();
  auto *original = j->getCalledFunction();
  if (!original || !original->isDeclaration() ||
      (original->getName()!="_setjmp" && original->getName()!="setjmp") ||
      original->isVarArg() || original->arg_size()!=1 ||
      !j->getType()->isIntegerTy(32) || !j->getArgOperand(0)->getType()->isPointerTy() ||
      j->getCallingConv()!=CallingConv::C || j->hasOperandBundles())
    reject("unrecognized returns_twice call in " + owner->getName());
  if(entry!=&owner->getEntryBlock() || owner->isVarArg() || owner->getSubprogram())
    reject("requires entry-block setjmp in a nonvariadic function without debug locations");
  if(m.getNamedValue(name) || glue.getNamedValue(name)) reject("guard name already exists");
  for(auto &bb:*owner) if(bb.hasAddressTaken()) reject("address-taken block");
  auto *result=owner->getReturnType();
  if(!result->isVoidTy() && !result->isIntegerTy() && !result->isPointerTy() && !result->isFloatingPointTy())
    reject("unsupported result type");
  auto *suffix=entry->splitBasicBlock(j->getNextNode(),"resume");
  std::vector<Value*> values;
  std::vector<Type*> fields;
  auto capture=[&](Value *v) {
    for(auto *user:v->users()) {
      auto *i=dyn_cast<Instruction>(user);
      if(!i || i->getParent()==entry) continue;
      if(!v->getType()->isSized()) reject("unsized live-in");
      values.push_back(v);
      fields.push_back(v->getType());
      return;
    }
  };
  for(auto &a:owner->args()) capture(&a);
  for(auto &i:*entry) if(&i!=j) capture(&i);
  auto *ptr=PointerType::getUnqual(ctx);
  auto *i32=Type::getInt32Ty(ctx);
  auto *cap=StructType::get(ctx,fields);
  auto *logicTy=FunctionType::get(result,{ptr,i32},false);
  auto *logic=Function::Create(logicTy,Function::InternalLinkage,name+".logic",m);
  if(owner->hasPersonalityFn()) logic->setPersonalityFn(owner->getPersonalityFn());
  auto *start=BasicBlock::Create(ctx,"reload",logic);
  logic->splice(logic->end(),owner,std::next(owner->begin()),owner->end());
  entry->getTerminator()->eraseFromParent();
  for(auto &p:suffix->phis()) p.replaceIncomingBlockWith(entry,start);
  IRBuilder<> into(j),out(start);
  Value *frame=ConstantPointerNull::get(ptr);
  if(!values.empty()) {
    IRBuilder<> alloc(&*entry->getFirstInsertionPt());
    frame=alloc.CreateAlloca(cap,nullptr,"livein");
  }
  for(unsigned k=0;k<values.size();++k) {
    auto *v=values[k];
    into.CreateStore(v,into.CreateStructGEP(cap,frame,k));
    auto *reload=out.CreateLoad(fields[k],out.CreateStructGEP(cap,logic->getArg(0),k));
    v->replaceUsesWithIf(reload,[&](Use &u) {
      auto *i=dyn_cast<Instruction>(u.getUser());
      return i && i->getFunction()==logic;
    });
  }
  out.CreateBr(suffix);
  auto *guardTy=FunctionType::get(result,{ptr,ptr,ptr},false);
  auto *declaration=Function::Create(guardTy,Function::ExternalLinkage,name,m);
  declaration->setVisibility(GlobalValue::HiddenVisibility);
  auto *call=into.CreateCall(declaration,{j->getArgOperand(0),logic,frame});
  call->setTailCallKind(CallInst::TCK_NoTail);
  if(result->isVoidTy()) into.CreateRetVoid(); else into.CreateRet(call);
  j->replaceAllUsesWith(logic->getArg(1));
  j->eraseFromParent();
  auto *guard=Function::Create(guardTy,Function::ExternalLinkage,name,glue);
  guard->setVisibility(GlobalValue::HiddenVisibility);
  guard->addFnAttr(Attribute::NoInline);
  auto *sys=cast<Function>(glue.getOrInsertFunction(original->getName(),original->getFunctionType()).getCallee());
  sys->addFnAttr(Attribute::ReturnsTwice);
  IRBuilder<> body(BasicBlock::Create(ctx,"active",guard));
  auto *status=body.CreateCall(sys,{guard->getArg(0)});
  status->addFnAttr(Attribute::ReturnsTwice);
  auto *resume=body.CreateCall(logicTy,guard->getArg(1),{guard->getArg(2),status});
  resume->setTailCallKind(CallInst::TCK_NoTail);
  if(result->isVoidTy()) body.CreateRetVoid(); else body.CreateRet(resume);
  errs()<<owner->getName()<<" -> "<<name<<" captured="<<fields.size()<<"\n";
}

int main(int argc,char **argv) {
  bool audit=argc==3 && StringRef(argv[1])=="--audit";
  if(!audit && argc!=5) reject("usage: jump-guard --audit input.ll | input.ll base-number program.bc guard.bc");
  std::string base=audit?"0":argv[2];
  if(base.empty() || base.find_first_not_of("0123456789")!=std::string::npos) reject("invalid base");
  LLVMContext ctx;
  SMDiagnostic diag;
  auto m=parseIRFile(argv[audit?2:1],diag,ctx);
  if(!m){diag.print(argv[0],errs());return 2;}
  if(verifyModule(*m,&errs())) reject("invalid input module");
  Module glue("native-jump-guards",ctx);
  glue.setDataLayout(m->getDataLayout());
  glue.setTargetTriple(m->getTargetTriple());
  std::vector<CallInst*> calls;
  for(auto &f:*m) {
    bool found=false;
    for(auto &bb:f) for(auto &i:bb) if(auto *c=dyn_cast<CallBase>(&i)) {
      auto *g=c->getCalledFunction();
      auto name=g?g->getName():StringRef();
      if(c->hasFnAttr(Attribute::ReturnsTwice) || name.contains("setjmp") || name=="vfork") {
        if(found || !isa<CallInst>(c)) reject("complex returns_twice control flow in "+f.getName());
        calls.push_back(cast<CallInst>(c));
        found=true;
      }
    }
  }
  if(audit) {
    if(!calls.empty()) reject("returns_twice needs a continuation before stream translation");
    return 0;
  }
  if(calls.empty()) reject("no returns_twice site");
  unsigned count=0;
  for(auto *j:calls) splitGuard(j,glue,"pxg"+base+"_"+std::to_string(count++));
  if(verifyModule(*m,&errs()) || verifyModule(glue,&errs())) reject("invalid generated module");
  save(*m,argv[3]);save(glue,argv[4]);
}
