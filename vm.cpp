#include "vm.h"
#include "scminit.h"
#include "scmcompiler.h"
#include "scmmath.h"
#include "scmbasic.h"
#include "scmport.h"
#include "scmstring.h"
#include "scmvector.h"
#include "scmtable.h"
#include "scmcode.h"
#include "scmdebug.h"
#include <cctype>
#include <cstddef>
#include <cstdio>
#include <cstring>

using namespace Scheme;

#define PC_RET -2   /* special code in execute0 */

namespace Scheme {

/* Text of the memory error, interned once in GlobalVM::init so that raising
   it never allocates. */
static const char* const MEMERRMSG = "not enough memory";

void Print0(FILE* file, const char* fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  vfprintf(file, fmt, ap);
  va_end(ap);
}

void Print(const char* fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  vfprintf(stderr, fmt, ap);
  va_end(ap);
}

ValueT SCM::invokecall(VM* vm, ValueT* proc, ValueT** argv, int argc)
{
  CallFrame* frm = vm->newfrm(NULL, NULL, 0, 2 + argc);
  ValueT* base = frm->base;
  ClosurePtr closure = G(vm)->newclosure(1);
  setclosure(base, closure);
  *(base + 1) = *proc;
  for (int i = 0; i < argc; i++)
    *(base + 2 + i) = *argv[i];
  *(base + 2 + argc) = Svoidref;
  LambdaPtr lambda = closure->lambda = Sr0(vm, LambdaObj);
  int pc = lambda->pushcode(vm, code_tailcallapp(1, argc));
  lambda->saveline(vm, pc, -1, -1);
  frm->setpc(lambda->getcodestart());
  vm->execute(frm);
  return G(vm)->ac0;
}

static const char* scm_errv(VM* vm, const char* fmt, va_list ap)
{
  char buf[SCM_ERRBUF_SIZE] = {0};
  vsnprintf(buf, sizeof(buf), fmt, ap);

  CallFrame* frm = vm->curfrm;
  if (frm != NULL && isclosure(frm->base))
  {
    LambdaPtr top = closureref(frm->base)->lambda;
    if (top != NULL && top->source != NULL)
      fprintf(stderr, "%s  at %s:%d\n", buf, top->source->str, top->getline(frm->getpc()));
    else
      fprintf(stderr, "%s\n", buf);
  }
  else
  fprintf(stderr, "%s\n", buf);
  SCMDebug::printframe(vm);

  GlobalVM* g = G(vm);
  StrObj* s = g->ninstrintern(buf, (int)strlen(buf));
  setstr(&g->ac0, s);
  return strref(&g->ac0)->str;
}

static const char* scm_errf(VM* vm, const char* fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  const char* err = scm_errv(vm, fmt, ap);
  va_end(ap);
  return err;
}

#define throwscm(vm, fmt, ap)                   \
  { va_start(ap, fmt);                          \
    const char* err = scm_errv(vm, fmt, ap);    \
    va_end(ap);                                 \
    throw err; }

void Assert(VM* vm, bool cond, const char* fmt, ...)
{
  if (cond) return;
  va_list ap;
  throwscm(vm, fmt, ap);
}

void Assert(GlobalVM* g, bool cond, const char* fmt, ...)
{
  if (cond) return;
  va_list ap;
  throwscm(g->mainstk(), fmt, ap);
}

void AssertVT(VM* vm, bool cond, ValueT* vt, const char* fmt, ...)
{
  if (cond) return;
  (void)vt;
  va_list ap;
  throwscm(vm, fmt, ap);
}

void AssertVT2(VM* vm, bool cond, ValueT* vt, ValueT* vt2, const char* fmt, ...)
{
  if (cond) return;
  (void)vt;
  (void)vt2;
  va_list ap;
  throwscm(vm, fmt, ap);
}

void AssertArg(VM* vm, bool cond, const char* op, ValueT* vt, const char* fmt, ...)
{
  if (cond) return;
  (void)vt;
  char buf[SCM_ERRBUF_SIZE] = {0};
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  throw scm_errf(vm, "%s: %s", op, buf);
}

void AssertArgPair(VM* vm, ValueT* p, const char* op)
{
  if (ispair(p)) return;
  (void)p;
  throw scm_errf(vm, "%s: not a pair", op);
}

void Error(VM* vm, const char* fmt, ...)
{
  va_list ap;
  throwscm(vm, fmt, ap);
}

void ErrorVT(VM* vm, ValueT* vt, const char* fmt, ...)
{
  (void)vt;
  va_list ap;
  throwscm(vm, fmt, ap);
}

void Serror(const char* fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  vfprintf(stderr, fmt, ap);
  va_end(ap);
}

void Serrorvt(VM* vm, ValueT* vt, const char* fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  vfprintf(stderr, fmt, ap);
  va_end(ap);
  vm->printvalue0(vt, true);
}

static const char* lexerrorv(Lexer* lex, int line, const char* fmt, va_list ap)
{
  char buf[SCM_ERRBUF_SIZE] = {0};
  vsnprintf(buf, sizeof(buf), fmt, ap);
  VM* vm = lex->getvm();
  const char* src = lex->getsource() != NULL ? lex->getsource() : vm->gettopsource();
  return scm_errf(vm, "%s %s:%d", buf, src, line);
}

#define throwlex(lex, line, fmt, ap)                  \
{ va_start(ap, fmt);                                \
  const char* err = lexerrorv(lex, line, fmt, ap);    \
  va_end(ap);                                       \
  throw err; }

static void lexerror(Lexer* lex, int line, const char* fmt, ...)
{
  va_list ap;
  throwlex(lex, line, fmt, ap);
}

static void lexassert(Lexer* lex, bool cond, int line, const char* fmt, ...)
{
  if (cond) return;
  va_list ap;
  throwlex(lex, line, fmt, ap);
}

} /* namespace Scheme */

ValueT ValueT::undefined(VT_UNDEFINED);
ValueT ValueT::eofref(VT_EOF);

ValueT ValueT::voidref(VT_VOID);

ValueT ValueT::nullref(VT_NULL);
ValueT ValueT::trueref(VT_TRUE);
ValueT ValueT::falseref(VT_FALSE);

ValueT ValueT::linknext;
ValueT ValueT::linkreturn;
ArrayObj ArrayObj::empty;

void RefObject::finz(VM* vm)
{
//  if (marked & (1 << WEAKTAG))
//    vm->rmWeak(this);
  int size = this->getsize();
  this->~RefObject();
  vm->free(this, size);
}

void UserDataObj::visit(VM* vm)
{
  Check(metatable);
  Check(uservalue);
}

void UserDataObj::finz(VM* vm)
{
  if (dtor)
    dtor(ptr);
  RefObject::finz(vm);
}

void PairObj::finz(VM* vm)
{
  //Cache(vm)->addref(this)
  /* Free directly.  Parking pairs on the cache leaves their bytes out of the
     allocation debt, so a full cycle cannot lower the next threshold and the
     heap grows geometrically. */
  RefObject::finz(vm);
}

void PairObj::visit(VM* vm)
{
  Check(scar);
  Check(scdr);
}

#define SweepListNext(gclist, objgroup, gc, delpost)  \
{ RefPtr* lst = &(gclist);                            \
  while (*lst != NULL) {                              \
    if ((*lst)->isconst () ||                         \
        (*lst)->isgcmark(objgroup->curbit()))         \
      lst = &(*lst)->gcnxt;                           \
    else {                                            \
      RefPtr item = *lst; *lst = (*lst)->gcnxt;       \
      (gc)->toDel(item);  delpost ;                   \
    }}                                                \
}

RefPtr RefObjGroup::recobj(RefPtr ref)
{
  addref(ref, curIdx);
  ref->gcmark(bitmask[curIdx]);

  /* The object carries the bit of the current set, and every cycle starts by
     swapping the sets, so a collection started here would judge it in the other
     set against the other bit and free it at once, while the caller is still
     filling it in.  Root it through a StkVar for the duration of that one cycle
     and it -- and everything it already points to -- survives. */
  SGC* gc = g->getgc();
  if (gc->needgc())
  {
    VM* vm = g->mainstk();
    Sgcvar1(vm, keep);
    setref(keep, ref);
    gc->fullgc();
  }
  return ref;
}

void RefObjGroup::fullsweep()
{
  SweepListNext(gclst[curIdx], g->getobjgroup(), g->getgc(), );
  RefPtr* lst = &gclst[othIdx];
  while (*lst != NULL)
  {
    RefPtr item = *lst;
    *lst = (*lst)->gcnxt;
    g->getgc()->toDelOrMark(item);
  }
}

void RefObjGroup::releaseall()
{
  SGC* gc = g->getgc();
  for (int i = 0; i < 2; i++)
  {
    RefPtr item = gclst[i];
    while (item != NULL)
    {
      RefPtr nx = item->gcnxt;  /* save next before finz() frees the object itself */
      gc->toDel(item);
      item = nx;
    }
    gclst[i] = NULL;
  }
  gc->clearDel();
}

bool RefObjGroup::stepsweep()
{
  for(int i = 0; i < 10 && gclst[othIdx] != NULL; i++)
  {
    RefPtr item = gclst[othIdx];
    gclst[othIdx] = gclst[othIdx]->gcnxt;
    g->getgc()->toDelOrMark(item);
  }
  return gclst[othIdx] != NULL;
}

void IntArray::suffixset(int i, int v)
{
  if (i >= vec.size)
    vec_ensure(int, vm, &vec, vec_fill1(-1));
  set(i, v);
}

IntArray::~IntArray()
{
  vec_finz(int, vm, &vec);
}

ArrayObj::ArrayObj(VM* vm, int c)
{
  if (c > 0)
    vec_init(ValueT, vm, &array, c, vec_fill2(ValueT()));
  array.n = c;
}

void ArrayObj::shrink(VM* vm)
{
  vec_shrink(ValueT, vm, &array);
}

int ArrayObj::add(VM* vm, ValueT* ele)
{
  vec_add2(ValueT, vm, array, ele);
  return array.n-1;
}

void ArrayObj::visit(VM* vm)
{
  VEC_FOR(i, &array)
    Check(array.getptr(i));
}

void ArrayObj::finz(VM* vm)
{
  vec_finz(ValueT, vm, &array);
  /* Release the object block itself: without this every swept ArrayObj
     left its own 40 bytes behind (a leak even when the elements are freed). */
  RefObject::finz(vm);
}

void ValuesObj::visit(VM* vm)
{
  Check(data);
}

StkVar::StkVar(GlobalVM* v):vm(v->mainstk())
{
  init(vm);
}

void StkVar::init(VM* v)
{
  prev = NULL;
  next = NULL;
  this->prev = v->sv;
  if (v->sv) v->sv->next = this;
  v->sv = this;
}

StkVar::StkVar(VM* v):vm(v)
{
  init(v);
}

StkVar::~StkVar()
{
  StkVar* next = this->next, *prev = this->prev;
  if (next) next->prev = prev;
  if (prev) prev->next = next;
  if (vm->sv == this) vm->sv = prev;
}

void DynamicEnv::visit(VM* vm)
{
  Check(curiport);
  Check(curoport);
}

void CallFrame::visit(VM* vm)
{
  Check(prev);
  Check(seg);
  Check(force);
  Check(dynwind);
  for (ValueT* b = base; b < top; b++)
    Check(b);
  env.visit(vm);
}

CallFrame* CallFrame::copy(VM* vm)
{
  CallFrame* newfrm = Sr0(vm, CallFrame);
  newfrm->pc = pc;
  newfrm->oldpc = oldpc;
  newfrm->tailcall = tailcall;
  newfrm->seg = seg;
  newfrm->prev = prev;
  newfrm->start = start;
  newfrm->base = base;
  newfrm->top = top;
  newfrm->unwind = unwind;
  newfrm->force = force;
  newfrm->dynwind = dynwind;
  newfrm->env = env;
  return newfrm;
}

void VM::stepmark()
{
  fullmark();
}

void VM::visit(VM* vm)
{
  fullmark();
}

void VM::fullmark()
{
  VM* vm = this;
  StkVar *ptr = sv;
  while (ptr)
  {
    Check(ptr->val);
    ptr = ptr->prev;
  }
  Check(curfrm);
  Check(dywind);
  Check(&hookfn);
}

VM::VM(GlobalVM* v):g(v),sv(NULL),dywind(NULL)
{
  curfrm = NULL;
  state = CO_OK;
  callerstk = NULL;
  retreg = NULL;
  tail = false;
}

void VM::setvoid(ValueT* s, ValueT* e)
{
  for (ValueT* n = s; n <= e; n++)
    *n = Svoidref;
}

StrObj* VM::strintern(int len)
{
  return g->strintern(len);
}

StrObj* VM::strintern(int len, char c)
{
  return g->strintern(len, c);
}

void VM::loadfile(const char* fname)
{
  g->loadfile(fname);
}

ValueT VM::evalstr(const char* str)
{
  return g->evalstr(str);
}

/* A compile error is raised before any frame is pushed, so gettoplambda()
   cannot see the lambda under construction.  Publish it for the duration of
   the compile and put the previous one back on the way out, exceptions
   included. */
struct CompilingGuard {
  GlobalVM* g;
  ValueT prev;
  CompilingGuard(GlobalVM* gs, ValueT* lam): g(gs) {
    prev = g->compiling;
    g->compiling = *lam;
  }
  ~CompilingGuard() { g->compiling = prev; }
};

ValueT VM::compile(const char* str, const char* sourcename, ValueT* env)
{
  VM* vm = this;
  ReserveStack _reservestk_(vm);
  Assert(vm, env == NULL || ishashtable(env), "compile: env is not a hash-table");
  AnnoScope _annoscope_(vm);
  const char* label = sourcename ? sourcename : str;
  Sgcvar1(vm, source);
  setstr(source, strintern(label, (int)strlen(label)));

  ReaderS reader(str);
  Lexer lex(vm, &reader);
  lex.setsource(label);
  Sgcvar1(vm, expr);
  setundefined(expr);
  lex.readOne(expr);
  Assert(vm, !isundefined(expr), "compile: illegal source");

  Sgcvar2(vm, lambdavt, closurevt);
  LambdaPtr lambda = NULL;
  setlambda(lambdavt, lambda = Sr0(vm, LambdaObj));
  lambda->source = strref(source);
  CompilingGuard _compiling_(g, lambdavt);
  SCompiler compiler(vm, lambda, NULL, hashtableref(env ? env : g->getgenvref()));
  compiler.compileseqpre(expr);
  compiler.compile(1, expr, Sreturn, true);

  ClosurePtr closure = g->newclosure(1);
  setclosure(closurevt, closure);
  closure->lambda = lambda;
  closure->outers[0] = env ? env : g->getgenvref();

  return *closurevt;
}

ValueT VM::compile(ValueT* expr, ValueT* env)
{
  VM* vm = this;
  ReserveStack _reservestk_(vm);
  Assert(vm, env == NULL || ishashtable(env), "compile: env is not a hash-table");
  AnnoScope _annoscope_(vm);
  Sgcvar1(vm, source);
  setstr(source, strintern("<eval>", 6));

  Sgcvar3(vm, exprvt, lambdavt, closurevt);
  SCM::annotate(vm, exprvt, expr, 0);
  LambdaPtr lambda = NULL;
  setlambda(lambdavt, lambda = Sr0(vm, LambdaObj));
  lambda->source = strref(source);
  lambda->defline = 0;
  CompilingGuard _compiling_(g, lambdavt);
  SCompiler compiler(vm, lambda, NULL, hashtableref(env ? env : g->getgenvref()));
  /* Same two steps the loader uses on a top level form: the pre-pass registers
     the macro definitions of a begin body, then the form is compiled.  It only
     walks a list, so a datum like a bare symbol goes straight to compile. */
  if (ispair(annotatevt(exprvt)))
    compiler.compileseqpre(exprvt);
  compiler.compile(1, exprvt, Sreturn, true);

  ClosurePtr closure = g->newclosure(1);
  setclosure(closurevt, closure);
  closure->lambda = lambda;
  closure->outers[0] = env ? env : g->getgenvref();

  return *closurevt;
}

NumBigObj* VM::newnumbig(int n, char c)
{
  return g->newnumbig(n, c);
}

bool VM::dolex(Lexer* lex, StrPtr source)
{
  return g->dolex(lex, source);
}

void* VM::shrinkvec(void* ptr, int *psize, int fn, int esize)
{
  return g->shrinkvec(ptr, psize, fn, esize);
}

void* VM::growvec(void* ptr, int *psize, int ne, int esize, int limit, const char* what)
{
  return g->growvec(ptr, psize, ne, esize, limit, what);
}

void VM::free(void* ptr, size_t size)
{
  g->free(ptr, size);
}

void VM::getuniquesym(SymPtr sym, ValueT* out)
{
  g->getuniquesym(sym, out);
}

const char* VM::gettopsource()
{
  return g->gettopsource();
}

Interns* VM::getintern()
{
  return g->getintern();
}

StrObj* VM::strintern(const char* str, int len)
{
  return g->strintern(str, len);
}

void* VM::alloc(size_t size)
{
  return g->alloc(size);
}

void* VM::realloc(void* ptr, size_t osize, size_t nsize)
{
  return g->realloc(ptr, osize, nsize);
}

void CallFrame::reinit()
{
  pc = -1;
  oldpc = -1;
  tailcall = false;
  poolnext = NULL;
  seg = NULL;
  prev = NULL;
  start = NULL;
  base = NULL;
  top = NULL;
  unwind = NULL;
  force = NULL;
  dynwind = NULL;
  env = DynamicEnv();
}

CallFrame* VM::rtnfrm(CallFrame* frm)
{
  if (frm->unwind)
  {
    frm->unwind(this, frm);
    frm->unwind = NULL;
  }
  /* Take prev first: reinit() clears it, and callrtnfrm still compares the
     returned address with vm->c0 afterwards. */
  CallFrame* prev = frm->prev;
  curfrm = prev;
  /* A frame captured by a continuation is still the target of cont->frm, so
     it must describe the same call after it returns; the pool would reuse it
     for a different one.  Frames with no prev are chain roots (the chunk body
     of a VM or coroutine) and stay reachable through c0. */
  if (prev != NULL && (frm->seg == NULL || frm->seg->frozen == 0))
    G(this)->putframe(frm);
  return prev;
}

CallFrame* VM::newfrm(CallFrame* frm, ValueT* base, int argnum, int arity)
{
  VM* vm = this;
  StackSegment* seg = frm != NULL ? frm->seg : NULL;
  /* The frame is a root through curfrm, and its ctor starts with an empty trace
     range.  Keep it empty: newsegment() below may run a cycle, and visit()
     walks [base, top), which is not a legal range until the segment is known. */
  CallFrame* newfrm = G(vm)->getframe();
  if (newfrm == NULL)
    newfrm = Sr0(vm, CallFrame);
  curfrm = newfrm;
  newfrm->prev = frm;
  newfrm->seg = seg;
  if (frm) newfrm->env = frm->env;
  if (frm == NULL || seg->frozen > 0 || base + 1 + arity >= seg->end())
  {
    seg = G(vm)->newsegment(arity + 2);
    newfrm->seg = seg;
    newfrm->base = newfrm->start = seg->first();
    for (int i = 0; i <= argnum; i++)
      *(newfrm->base + i) = frm != NULL ? *(base + i) : Svoidref;
  }
  else
    newfrm->base = newfrm->start = base;
  newfrm->top = newfrm->base + 1 + arity;
  Assert(vm, newfrm->top < seg->end(), "alloc stack seg error in newfrm, arity: %d too big", arity);
  return newfrm;
}

ReserveStack::ReserveStack(VM* v)
  : vm(v), oldfrm(v), olddw(v)
{
  curfrm = vm->curfrm;
  dywind = vm->dywind;
  if (curfrm)
  {
    setref(&oldfrm.val, curfrm);
    vm->curfrm = NULL;
  }
  if (dywind)
  {
    setref(&olddw.val, dywind);
    vm->dywind = NULL;
  }
}

ReserveStack::~ReserveStack()
{
  vm->curfrm = curfrm;
  vm->dywind = dywind;
}

void CacheGroup::addref(PairPtr ref)
{
  ref->car(Snullref);
  ref->cdr(Snullref);
  ref->link(pairs);
  pairs = ref;
}

PairPtr CacheGroup::getonepair()
{
  PairPtr item = pairs;
  if (pairs != NULL)
    pairs = (PairPtr)pairs->gcnxt;
  return item;
}

void CacheGroup::fullsweep()
{
  VM* vm = g->mainstk();
  while (pairs != NULL)
  {
    PairPtr p = pairs;
    pairs = (PairPtr)pairs->gcnxt;
    p->RefObject::finz(vm);
  }
}

void SGC::toDel(RefPtr ref)
{
  /* Undo cross-object effects while the whole sweep batch is still intact;
     clearDel() only frees the collected chains afterwards. */
  ref->detach(g->mainstk());
  ref->link(toDelLst);
  toDelLst = ref;
}

void SGC::startstep()
{
  VM* vm = g->mainstk();
  Assert(vm, state == GCSNone, "internal error %d", state);
  Assert(vm, graylst == NULL, "internal error graylst not null");
  state = GCSNone + 1;
  //Stk(g)->startstep();
  g->getintern()->startstep();
  ftouchptr = &SGC::addgraylst;
}

bool SGC::markgray()
{
  VM* vm = g->mainstk();
  for (int i = 0; i < 10; i++)
  {
    if (graylst == NULL) return false;
    RefPtr ref = graylst;
    graylst = ref->gclist;
    ref->gclist = NULL;
    ref->visit(vm);
  }
  return true;
}

void SGC::addgraylst(RefPtr ref)
{
  /* Head-insert; the link lives in the object itself, so marking never
     allocates.  'trace' has already set the mark bit, which guarantees an
     object enters the list at most once per cycle. */
  ref->gclist = graylst;
  graylst = ref;
}

void SGC::singlestep()
{
  VM* vm = g->mainstk();
  switch(state) {
  case GCSMarkStk:
    vm->stepmark();
    vm->stepmark();
    state = state + 1;
    break;
  case GCSMarkReg:
    state = state + 1;
    break;
  case GCSMarkFrame:
    g->stepmarkframes();
    state = state + 1;
    break;
  case GCSMarkGray:
    if (!markgray())
      state = state + 1;
    break;
  case GCSSweepObjGroup:
    if (!g->getobjgroup()->stepsweep())
      state = state + 1;
    break;
  case GCSSweepInterns:
    if (!g->getintern()->stepsweep())
      state = state + 1;
    break;
  case GCSSweepEnd:
    g->getintern()->checkResize();
    state = state + 1;
    break;
  case GCSEnd:
    state = GCSNone;
    break;
  default:
    Error(vm, "unknown state %d", state);
    break;
  }
}

void SGC::touchchild(RefPtr ptr)
{
  ptr->visit(g->mainstk());
}

void SGC::fullgc()
{
  VM* vm = g->mainstk();
  /* A full cycle drops every cache first, so nothing cached is reachable
     while this round marks. */
  g->flushcaches();
  /* Move the live set to the other set, so this cycle judges every object
     that already existed.  Without the swap the current set is swept against
     the very bit each object was created with and nothing can ever die. */
  g->getobjgroup()->swapobjset();
  /* bitmask[] holds the group bits (setgcmask in the ctor); the swap only
     flips the index, so this round marks with the bit the other round did
     not use and there is no stale mark to clear. */
  /* Push children onto the gray list instead of recursing: a long list would
     otherwise overflow the C stack while marking.  ftouchptr must be ready
     before the first root is traced. */
  ftouchptr = &SGC::addgraylst;
  Check(g->iport);
  Check(g->oport);
  g->fullmark();
  g->regfullmark();
  while (graylst != NULL)
    markgray();
  g->getcachegroup()->fullsweep();
  g->getobjgroup()->fullsweep();
  g->getintern()->fullsweep();
  clearDel();
  g->sweepannotations(vm);
  ftouchptr = &SGC::addgraylst;
  state = GCSNone;
  setthreshold();
}

void SGC::clearDel()
{
  VM* vm = g->mainstk();
  while (toDelLst != NULL)
  {
    RefPtr item = toDelLst;
    toDelLst = toDelLst->gcnxt;
    item->finz(vm);
  }
}

void SGC::stepfullgc()
{
  startstep();
  while (state != GCSNone)
    singlestep();
}

void SGC::trace(RefPtr ptr)
{
  if (ptr && !ptr->isgcmark(g->getobjgroup()->curbit()))
  {
    ptr->gcmark(g->getobjgroup()->curbit());
    (this->*ftouchptr)(ptr);
  }
}

void SGC::toDelOrMark(RefPtr ref)
{
  if (ref->isgcmark(g->getobjgroup()->curbit()))
    g->getobjgroup()->addrefcur(ref);
  else
    this->toDel(ref);
}

void SGC::checkBarrier(RefPtr ptr)
{
  if (state != GCSNone && ptr->isgcmark(g->getobjgroup()->curbit()))
    trace(ptr);
}


const int Interns::INIT_LEN = 128;
bool Interns::stepsweep()
{
  int i = bidx;
  if (i < blistlen)
  {
    bidx++;
    if (bucketlist[i] != NULL)
    {
      RefPtr bklst = bucketlist[i];
      SweepListNext(bklst, g->getobjgroup(), g->getgc(), bcount--);
      bucketlist[i] = (SymPtr)bklst;  /* the macro rewrote the head through bklst */
    }

    return true;
  }

  return false;
}

void Interns::fullsweep()
{
  for (int i = 0; i < blistlen; i++)
  {
    RefPtr bklst = bucketlist[i];
    SweepListNext(bklst, g->getobjgroup(), g->getgc(), bcount--);
    bucketlist[i] = (SymPtr)bklst;  /* the macro rewrote the head through bklst */
  }
}

void Interns::rehash(int oldl, int newl)
{
  for (int i = 0; i < oldl; i++)
  {
    RefPtr b = bucketlist[i], bnext = NULL;
    bucketlist[i] = NULL;

    for (; b != NULL; b = bnext)
    {
      bnext = b->gcnxt;

      int idx = ((SymPtr)b)->hash % newl;
      b->gcnxt = bucketlist[idx];
      bucketlist[idx] = (SymPtr)b;
    }
  }
}

void Interns::checkResize()
{
  if (bcount >= blistlen)
  {
    int newl = blistlen * 2;
    while (bcount >= blistlen) newl *= 2;
    bucketlist = (SymPtr*)g->realloc(bucketlist, blistlen, sizeof(SymPtr) * newl);
    rehash(blistlen, newl);
    blistlen = newl;
  }
  else if (bcount < blistlen / 4 && blistlen > INIT_LEN)
  {
    int newl = blistlen / 2;
    while (bcount < newl / 4) newl /= 2;
    newl = std::max(newl, INIT_LEN);
    rehash(blistlen, newl);
    bucketlist = (SymPtr*)g->realloc(bucketlist, blistlen, sizeof(SymPtr) * newl);
    blistlen = newl;
  }
}

static void symputbufchar(Lbuffer* buf, char c)
{
#ifdef SCHEME_STD_R4RS
  buf->put(toupper(c));
#else
  buf->put(c);
#endif
}

SymPtr Interns::internsym(const char* str, ValueT* out)
{
  SymPtr sym = internsym(str);
  setsym(out, sym);
  return sym;
}

SymPtr Interns::internsym(const char* str, int n)
{
  buf.count = 0;
  for (int i = 0; i < n; i++)
    symputbufchar(&buf, str[i]);
  return intern(buf.buf, n);
}

SymPtr Interns::intern(const char* str, int n)
{
  uint h = SCM::hash(str, n, g->seed);
  int idx = h % blistlen;
  SymPtr b = bucketlist[idx];
  while (b != NULL)
  {
    if (b->len == n && memcmp(Ssstr(b), str, n * sizeof(char)) == 0)
    {
      b->gcmark(g->getobjgroup()->curbit());
      return b;
    }
    b = (SymPtr)b->gcnxt;
  }
  SymPtr sym = g->newstr(str, n, h);
  sym->gcnxt = bucketlist[idx];
  b = bucketlist[idx] = sym;
  b->gcmark(g->getobjgroup()->curbit());
  bcount++;
  return sym;
}

void Interns::init()
{
  bucketlist = (SymPtr*)g->alloc(sizeof(SymPtr) * INIT_LEN);
  blistlen = INIT_LEN;
  bcount = 0;
}

Interns::Interns(GlobalVM* v)
  : g(v), buf(v->mainstk()), bidx(0), bucketlist(0), blistlen(0), bcount(0)
{
}

Interns::~Interns()
{
  if (bucketlist)
    g->free(bucketlist, sizeof(SymPtr) * blistlen);
  bucketlist = NULL;
  blistlen = 0;
}

#define BIND_CONST_TO_VT(kstr, kvt) {           \
 SymPtr sym = Intern(vm)->internsym(kstr);      \
 sym->markconst();                              \
 GEnv(vm)->set(vm, sym, kvt);                   \
}

#define initreserve2(VT, SYM) {                 \
 SymPtr sym = Intern(vm)->internsym(SYM);       \
 sym->markconst();                              \
 setsym(&G(vm)-> VT, sym);                     \
}


void SCM::tokwform(VM* vm, ValueT* kw, ValueT* v, int line, bool anno)
{
  if (anno)
  {
    int line2 = annotateline(v);
    setpair(v, SCM::cons(vm, v, Snullref));
    SCM::toAnnotation(vm, v, line2);
  }
  else
    setpair(v, SCM::cons(vm, v, Snullref));
  Sgcvar1(vm, v2);
  *v2 = kw;
  if (anno)
    SCM::toAnnotation(vm, v2, line);
  setpair(v, SCM::cons(vm, v2, v));
  if (anno)
    SCM::toAnnotation(vm, v, line);
}

AnnoScope::AnnoScope(VM* v): vm(v), prev(G(v)->annoscope), liveHead(NULL)
{
  G(vm)->annoscope = this;
}

AnnoScope::~AnnoScope()
{
  for (AnnotationObj* a = liveHead; a != NULL; a = a->scopeNext)
    a->detach(vm);
  while (liveHead != NULL)
  {
    AnnotationObj* a = liveHead;
    liveHead = a->scopeNext;
    a->finz(vm);
  }
  G(vm)->annoscope = prev;
}

AnnotationObj* AnnoScope::alloc(VM* v)
{
  AnnotationObj* a = Snew0(v, AnnotationObj);
  a->scopeNext = liveHead;
  liveHead = a;
  a->gcmark(G(v)->getobjgroup()->curbit());
  return a;
}

void AnnoScope::sweep(VM* v)
{
  byte bit = G(v)->getobjgroup()->curbit();
  AnnotationObj* dead = NULL;
  AnnotationObj** pp = &liveHead;
  while (*pp != NULL)
  {
    AnnotationObj* a = *pp;
    if (a->isgcmark(bit))
      pp = &a->scopeNext;
    else
    {
      *pp = a->scopeNext;
      a->detach(v);
      a->scopeNext = dead;
      dead = a;
    }
  }
  while (dead != NULL)
  {
    AnnotationObj* a = dead;
    dead = a->scopeNext;
    a->finz(v);
  }
}

AnnotationObj* GlobalVM::newannotation(VM* vm)
{
  Assert(vm, annoscope != NULL, "internal error: annotation outside compile scope");
  return annoscope->alloc(vm);
}

void GlobalVM::sweepannotations(VM* vm)
{
  for (AnnoScope* s = annoscope; s != NULL; s = s->prev)
    s->sweep(vm);
}

void SCM::toAnnotation(VM* vm, ValueT* v, int line)
{
  AnnotationObj* rec = G(vm)->newannotation(vm);
  rec->vt = v;
  rec->line = line;
  setannotate(v, rec);
}

void SCM::annotate(VM* vm, ValueT* out, ValueT* in, int line)
{
  Sgcvar1(vm, carvt);
  ValueT* dst = out;
  ValueT* src = in;
  if (isannotate(src))
    src = annotatevt(src);
  if (!ispair(src))
  {
    *dst = *src;
    toAnnotation(vm, dst, line);
    return;
  }
  while (ispair(src))
  {
    annotate(vm, carvt, Scar(src), line);
    PairPtr cell = cons(vm, carvt, Snullref);
    setpair(dst, cell);
    toAnnotation(vm, dst, line);
    dst = &cell->scdr;
    src = Scdr(src);
  }
  if (!isnull(src))
    annotate(vm, dst, src, line);
}

uint SCM::hash(const char* s, int l, int seed)
{
  int h = seed ^ l;
  for (; l > 0; l--)
    h ^= ((h<<5) + (h>>2) + (byte)(s[l - 1]));
  return h;
}

void SCM::assert(bool flag, const char* info, const char* fmt, ...)
{
  if (!flag)
  {
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    throw info;
  }
}

const char* SCM::costatename(VM* vm, VM* stk)
{
  if (stk->state == CO_SUSPENDED)
    return "suspended";
  if (stk->state == CO_DEAD)
    return "dead";
  if (stk == vm)
    return "running";
  if (stk->curfrm != NULL)
    return "normal";
  return "suspended";
}

bool SCM::strcaseeql(const char* str1, int len1, const char* str2)
{
  if (len1 != strlen(str2))
    return false;
  for (int i = 0; i < len1; i++)
    if (std::tolower(str1[i]) != tolower(str2[i]))
      return false;
  return true;
}

bool SCM::eqp(ValueT* p1, ValueT* p2)
{
  if (p1 == p2) return true;
  if (vttype(p1) != vttype(p2)) return false;
  if (isnumber(p1)) return SCMMath::numequalp(p1, p2);
  if (ischar(p1)) return vtchar(p1) == vtchar(p2);
  if (isboolean(p1) || isnull(p1)) return true;
  if (islightuserdata(p1)) return lightuserdataptr(p1) == lightuserdataptr(p2);
  if (isref(p1)) return refp(p1) == refp(p2);
  return false;
}

bool SCM::eqvp(ValueT* p1, ValueT* p2)
{
  return eqp(p1, p2);
}

bool SCM::equalp(ValueT* p1, ValueT* p2)
{
  if (p1 == p2) return true;
  if (vttype(p1) != vttype(p2)) return false;
  if (isref(p1) && refp(p1) == refp(p2)) return true;
  if (islightuserdata(p1)) return lightuserdataptr(p1) == lightuserdataptr(p2);
  if (ischar(p1)) return vtchar(p1) == vtchar(p2);
  if (isboolean(p1) || isnull(p1)) return true;
  if (isnumber(p1)) return SCMMath::numequalp(p1, p2);
  if (issym(p1)) return symref(p1)->equalp(symref(p2));
  if (isstr(p1)) return strref(p1)->equalp(strref(p2));
  if (isbytevector(p1)) return bytevectorref(p1)->equalp(bytevectorref(p2));
  if (ispair(p1))
  {
    ValueT* p1p = p1, *p2p = p2;
    for (;!isnull(p1p) && !isnull(p2p);
         p1p = Scdr(p1p), p2p = Scdr(p2p))
    {
      if (vttype(p1p) != vttype(p2p))
        return false;
      if (ispair(p1p))
      {
        if (!equalp(Scar(p1p), Scar(p2p)))
          return false;
      }
      else
        return equalp(p1p, p2p);  /* dotted tail: compare and finish */
      }
    return isnull(p1p) && isnull(p2p);
  }
  if (isarray(p1))
  {
    ArrayObj* p1v = arrayref(p1), *p2v = arrayref(p2);
    if (p1v->array.n != p2v->array.n)
      return false;
    int count = p1v->array.n;
    for (int i = 0; i < count; i++)
      if (!equalp(p1v->get(i), p2v->get(i)))
        return false;
    return true;
  }
  return false;
}

bool SCM::listp(ValueT* a)
{
  return thlength(a) >= 0;
}

int SCM::length(VM* vm, ValueT* a, const char* prompt)
{
  int len = 0;
  PAIR_FOR(p, a)
  {
    AssertVT(vm, ispair(p), a, prompt?prompt:"not a pair");
    len++;
  }
  return len;
}

ValueT* SCM::listlastlen(ValueT* a, int* len)
{
  *len = 0;
  PAIR_FOR(p, a)
  {
    *len = *len+1;
    if (isnull(Scdr(p)))
      return Scar(p);
  }
  return NULL;
}

ValueT* SCM::listlast(ValueT* a)
{
  PAIR_FOR(p, a)
    if (isnull(Scdr(p)))
      return Scar(p);
  return NULL;
}

int SCM::length(ValueT* a)
{
  int len = 0;
  PAIR_FOR(p, a)
    len++;
  return len;
}

int SCM::thlength(ValueT* p)
{
  int len = 0;
  ValueT* tortoise = p, * hare = p;
  do {
    if (isnull(hare))
      return len;
    if (!ispair(hare))
      return -1;
    hare = Scdr(hare);
    len++;
    if (isnull(hare))
      return len;
    if (!ispair(hare))
      return -1;
    hare = Scdr(hare);
    len++;
    tortoise = Scdr(tortoise);
  } while(tortoise != hare);
  return -1;
}

void SCM::list2vector(VM* vm, ValueT* lst, ValueT* out)
{
  int i = thlength(lst);
  if (i < 0)
    Serrorvt(vm, lst, "list?: not a list");
  ArrayObj* arr = NULL;
  if (i != 0)
    setarray(out, arr = Sr2(vm, ArrayObj, vm, i));
  else
    setarray(out, arr = Sr0(vm, ArrayObj));
  int j = 0;
  PAIR_FOR(p, lst)
    arr->set(j++, Scar(p));
}

void SCM::copystripanno(VM* vm, ValueT* out, ValueT* annos)
{
  AssertVT(vm, isnull(annos) || isannotate(annos), annos,
           "internal error, not annotate %d", vttype(annos));
  if (isnull(annos))
  {
    setnull(out);
    return;
  }
  ValueT* annovt = annotatevt(annos);
  if (ispair(annovt))
  {
    setpair(out, SCM::cons(vm, Snullref, Snullref));
    copystripanno(vm, Scar(out), Scar(annovt));
    copystripanno(vm, Scdr(out), Scdr(annovt));
  }
  else if (isarray(annovt))
  {
    ArrayObj* arr = arrayref(annovt), * arrout;
    VecT<ValueT>* array = &arr->array;
    setarray(out, arrout = Sr2(vm, ArrayObj, vm, array->n));
    VEC_FOR(i, array)
      copystripanno(vm, arrout->array.getptr(i), array->getptr(i));
  }
  else
    *out = annovt;
}

ValueT* SCM::copylist(VM* vm, ValueT* out, ValueT* a)
{
  PAIR_FOR (ap, a)
  {
    if (ispair(ap))
    {
      setpair(out, SCM::cons(vm, Scar(ap), Snullref));
      out = Scdr(out);
    }
    else
    {
      *out = ap;
      break;
    }
  }
  return out;
}

void SCM::vector2cons(VM* vm, ValueT* out, ArrayObj* arr)
{
  *out = Snullref;
  int count = arr->array.n;
  if (count > 0)
  {
    for (int i = count-1; i>=0; i--)
      setpair(out, cons(vm, arr->get(i), out));
  }
}

PairPtr SCM::cons(VM* vm, ValueT* h, ValueT* t)
{
  PairPtr pair = Cache(vm)->getonepair();
  if (pair == NULL)
    return Sr2(vm, PairObj, h, t);
  else
  {
    pair->car(h);
    pair->cdr(t);
    return (PairPtr)ObjGroup(vm)->recobj(pair);
  }
}

/* packvalues: pack a result list into a single-slot value — no data stack
   involved, so it cannot overflow any frame top. The ValuesObj references
   the list as-is: order kept, no copy. */
ValueT SCM::packvalues(VM* vm, ValueT* lst)
{
  if (isnull(lst))
    return Snullref;
  if (isnull(Scdr(lst)))
    return Scar(lst);
  ValuesObj* obj = Sr0(vm, ValuesObj);
  obj->data = lst;
  ValueT out;
  setvaluesobj(&out, obj);
  return out;
}

ValueT* SCM::lastappend(VM* vm, ValueT* h, ValueT* t)
{
  AssertVT(vm, ispair(h), h, "append: contract violation, list?");
  *Scdr(h) = t;
  if (isnull(t))
    return h;
  if (!ispair(t))
    return t;
  PAIR_FOR(p, t)
    if (isnull(Scdr(p)))
    {
      h = p;
      break;
    }
  return h;
}

ValueT* SCM::append(VM* vm, ValueT* h, ValueT* t)
{
  if (isnull(h))
  {
    *h = t;
    return h;
  }
  else
  {
    AssertVT(vm, ispair(h), h, "append: contract violation, list?");
    PAIR_FOR(ph, h)
      if (!ispair(Scdr(ph)))
      {
        h = ph;
        break;
      }
    return lastappend(vm, h, t);
  }
}

PairPtr SCM::list(VM* vm, ValueT* a)
{
  return cons(vm, a, Snullref);
}

void SCM::reverselist(VM* vm, ValueT* lst)
{
  if (isnull(lst)) return;
  AssertVT(vm, SCM::listp(lst), lst, "reverse: not a list");
  ValueT b = lst;
  ValueT a = Scdr(lst);
  pairref(&b)->cdr(Snullref);
  ValueT tmp;
  for (; !isnull(&a); b = a, a = tmp)
  {
    tmp = Scdr(&a);
    pairref(&a)->cdr(&b);
  }
  *lst = b;
}

PairPtr SCM::list(VM* vm, ValueT* a, ValueT* b)
{
  Sgcvar1(vm, pbv);
  setpair(pbv, list(vm, b));
  return cons(vm, a, pbv);
}

PairPtr SCM::list(VM* vm, ValueT* a, ValueT* b, ValueT* c)
{
  Sgcvar1(vm, pbv);
  setpair(pbv, list(vm, b, c));
  return cons(vm, a, pbv);
}

PairPtr SCM::list(VM* vm, ValueT* a, ValueT* b, ValueT* c, ValueT* d)
{
  Sgcvar1(vm, pbv);
  setpair(pbv, list(vm, b, c, d));
  return cons(vm, a, pbv);
}

NumBigObj* SCM::numbigdiv(VM* vm, NumBigObj* a, NumBigObj* b)
{
  NumBigDivRes res = SCMMath::numbigdivabs(vm, a, b);
  res.quot->sign = (a->sign == b->sign) ? 1 : -1;
  return res.quot;
}

NumBigObj* SCM::numbigmod(VM* vm, NumBigObj* a, NumBigObj* b)
{
  NumBigDivRes res = SCMMath::numbigdivabs(vm, a, b);
  res.rem->sign = a->sign;
  return res.rem;
}

scm_uint SCM::div128by64(scm_uint u_hi, scm_uint u_lo, scm_uint divisor, scm_uint* quot_lo)
{
  scm_uint rem = u_hi;
  scm_uint q = 0;
  scm_uint part1 = (rem << INT_BITS_HALF) | (u_lo >> INT_BITS_HALF);
  scm_uint q1 = part1 / divisor;
  rem = part1 % divisor;
  scm_uint part0 = (rem << INT_BITS_HALF) | (u_lo & UINT_MASK_LOW);
  scm_uint q0 = part0 / divisor;
  rem = part0 % divisor;
  *quot_lo = (q1 << 32) | q0;
  return rem;
}

void NumBigObj::tostr(VM* vm, Lbuffer* buf)
{
  buf->reset();
  if (iszero()) { buf->put('0'); return; }
  Sgcvar1(vm, tmpvt);
  NumBigObj* tmp = copy(vm);
  setnumbig(tmpvt, tmp);
  while (!tmp->iszero())
  {
    scm_uint rem = 0;
    for (int i = tmp->len - 1; i >= 0; --i)
    {
      scm_uint cur_limb = tmp->data[i];
      scm_uint new_limb_quot = 0;
      rem = SCM::div128by64(rem, cur_limb, UINT_BASE, &new_limb_quot);
      tmp->data[i] = new_limb_quot;
    }
    tmp->normalize();
    bool is_last_chunk = tmp->iszero();
    for (int k = 0; k < UINT_BASE_LEN; ++k)
    {
      buf->put('0' + (rem % 10));
      rem /= 10;
      if (is_last_chunk && rem == 0)
        break;
    }
  }
  if (sign < 0) buf->put('-');
  buf->reverse();
}

int NumBigObj::bitlength()
{
  if (len == 1 && data[0] == 0) return 0;
  int top_idx = len - 1;
  scm_uint top_limb = data[top_idx];
  scm_int bits = top_idx * INT_BITS;
  while (top_limb > 0)
  {
    bits++;
    top_limb >>= 1;
  }
  return bits;
}

NumBigObj* NumBigObj::addabs(VM* vm, NumBigObj* other)
{
  NumBigObj* res = vm->newnumbig(len+1, 1);
  scm_uint carry = 0;
  for (int i = 0; i < len; ++i)
  {
    scm_uint ua = data[i];
    scm_uint ub = (i < other->len) ? other->data[i] : 0;
    scm_uint sum = ua + ub + carry;
    carry = (sum < ua) || (sum == ua && carry > 0) ? 1 : 0;
    res->data[i] = sum;
  }
  if (carry)
    res->data[len] = carry;
  return res->normalize();
}

NumBigObj* NumBigObj::add(VM* vm, NumBigObj* other)
{
  if (iszero()) return other->copy(vm);
  if (other->iszero()) return this;
  if (sign == other->sign) {
    NumBigObj* r = addabs(vm, other);
    r->sign = sign;
    return r;
  }
  int c = cmpabs(other);
  if (c >= 0) {
    NumBigObj* r = subabs(vm, other);
    r->sign = sign;
    return r;
  }
  else {
    NumBigObj* r = other->subabs(vm, this);
    r->sign = other->sign;
    return r;
  }
}

NumBigObj* NumBigObj::subabs(VM* vm, NumBigObj* other)
{
  NumBigObj* res = vm->newnumbig(len, 1);
  scm_uint borrow = 0;
  for (int i = 0; i < len; ++i)
  {
    scm_uint ua = data[i];
    scm_uint ub = (i < other->len) ? other->data[i] : 0;
    scm_uint diff = ua - ub - borrow;
    borrow = (ua < ub) || (ua == ub && borrow > 0) ? 1 : 0;
    res->data[i] = diff;
  }
  return res->normalize();
}

NumBigObj* NumBigObj::mulabs(VM* vm, NumBigObj* other)
{
  if (iszero() || other->iszero()) return Sbigzero;
  int res_len = len + other->len;
  NumBigObj* res = vm->newnumbig(res_len, 1);
  for (int i = 0; i < len; ++i)
  {
    scm_uint ua = data[i];
    if (ua == 0) continue;
    scm_uint ua_lo = ua & UINT_MASK_LOW;
    scm_uint ua_hi = ua >> 32;
    scm_uint carry = 0;
    for (int j = 0; j < other->len; ++j)
    {
      scm_uint ub = other->data[j];
      scm_uint ub_lo = ub & UINT_MASK_LOW;
      scm_uint ub_hi = ub >> 32;
      scm_uint p0 = ua_lo * ub_lo; // 0-63
      scm_uint p1 = ua_lo * ub_hi; // 32-95
      scm_uint p2 = ua_hi * ub_lo; // 32-95
      scm_uint p3 = ua_hi * ub_hi; // 64-127
      scm_uint p1_p2 = p1 + p2;
      scm_uint p1_p2_carry = (p1_p2 < p1) ? 1 : 0;
      scm_uint p_low = p0 + (p1_p2 << 32);
      scm_uint p_high = p3 + (p1_p2 >> 32) + (p1_p2_carry << 32);
      if (p_low < p0) p_high += 1;
      scm_uint current_dest = res->data[i + j];
      p_low += current_dest;
      if (p_low < current_dest) p_high += 1;
      p_low += carry;
      if (p_low < carry) p_high += 1;
      res->data[i + j] = p_low;
      carry = p_high;
    }
    scm_int k = i + other->len;
    while (carry > 0 && k < res_len)
    {
      scm_uint cur = res->data[k];
      scm_uint sum = cur + carry;
      res->data[k] = sum;
      carry = (sum < cur) ? 1 : 0;
      k++;
    }
  }
  return res->normalize();
}

NumBigObj* NumBigObj::mul(VM* vm, NumBigObj* other)
{
  if (iszero() || other->iszero()) return Sbigzero;
  NumBigObj* res = mulabs(vm, other);
  res->sign = (sign == other->sign) ? 1 : -1;
  return res;
}

NumBigObj NumBigObj::zero(1, 1);

class ResetNumBigSign {
public:
  ResetNumBigSign(NumBigObj* n):num(n) {}
  ~ResetNumBigSign() { num->sign = -num->sign; }
  NumBigObj* num;
};

NumBigObj* NumBigObj::sub(VM* vm, NumBigObj* other)
{
  other->sign = -other->sign;
  ResetNumBigSign guard(other);
  return add(vm, other);
}

NumBigObj* NumBigObj::copy(VM* vm)
{
  NumBigObj* tmp = vm->newnumbig(len, sign);
  for (int i = 0; i < len; ++i) tmp->data[i] = data[i];
  return tmp;
}

void VM::stepmarkframes()
{
  //getgc()->checkTrace(frames);
}

void VM::regfullmark()
{
  //getgc()->checkTrace(frames);
}

void VM::checkgc()
{
  if (g->getgc()->getstate() == GCSNone)
  {
    g->getobjgroup()->swapobjset();
    g->getgc()->startstep();
    g->getgc()->singlestep();
  }
  else
    g->getgc()->singlestep();
}

static ValueT scmcallcproc(VM* vm, NativeProcObj* np, ValueT* args,
    ValueTArgs* cursor)
{
  if (np->argcursor)
  {
    ValueTArgs empty;
    if (cursor == NULL)
    {
      empty.flat = NULL;
      empty.flatn = 0;
      empty.tail = NULL;
      cursor = &empty;
    }
    switch(np->argnum) {
    case 1: return (*np->cf.cv0)(vm, cursor);
    case 2: return (*np->cf.cv1)(vm, args, cursor);
    case 3: return (*np->cf.cv2)(vm, args, args+1, cursor);
    case 4: return (*np->cf.cv3)(vm, args, args+1, args+2, cursor);
    case 5: return (*np->cf.cv4)(vm, args, args+1, args+2, args+3, cursor);
    case 6: return (*np->cf.cv5)(vm, args, args+1, args+2, args+3, args+4, cursor);
    case 7: return (*np->cf.cv6)(vm, args, args+1, args+2, args+3, args+4, args+5, cursor);
    case 8: return (*np->cf.cv7)(vm, args, args+1, args+2, args+3, args+4, args+5, args+6, cursor);
    case 9: return (*np->cf.cv8)(vm, args, args+1, args+2, args+3, args+4, args+5, args+6, args+7, cursor);
    case 10: return (*np->cf.cv9)(vm, args, args+1, args+2, args+3, args+4, args+5, args+6, args+7, args+8, cursor);
    default:
      Error(vm, "error happened too many ffi arguments %s", Ssstr(np->var));
      return Svoidref;
    }
  }
  switch(np->argnum) {
  case 0: return (*np->cf.cp0)(vm);
  case 1: return (*np->cf.cp1)(vm, args);
  case 2: return (*np->cf.cp2)(vm, args, args+1);
  case 3: return (*np->cf.cp3)(vm, args, args+1, args+2);
  case 4: return (*np->cf.cp4)(vm, args, args+1, args+2, args+3);
  case 5: return (*np->cf.cp5)(vm, args, args+1, args+2, args+3, args+4);
  case 6: return (*np->cf.cp6)(vm, args, args+1, args+2, args+3, args+4, args+5);
  case 7: return (*np->cf.cp7)(vm, args, args+1, args+2, args+3, args+4, args+5, args+6);
  case 8: return (*np->cf.cp8)(vm, args, args+1, args+2, args+3, args+4, args+5, args+6, args+7);
  case 9: return (*np->cf.cp9)(vm, args, args+1, args+2, args+3, args+4, args+5, args+6, args+7, args+8);
  case 10: return (*np->cf.cp10)(vm, args, args+1, args+2, args+3, args+4, args+5, args+6, args+7, args+8, args+9);
  default:
    Error(vm, "error happened too many ffi arguments %s", Ssstr(np->var));
    return Svoidref;
  }
}

void VM::printccode(FILE *f, LambdaPtr lambda)
{
  if (lambda->vars)
  {
    if (lambda->vars->local.n > 0)
    {
      fprintf(f, "%-7s", "Local:");
      VEC_FOR(j, &lambda->vars->local)
        fprintf(f, "[%d,%s%s] ", (j+1), Ssstr(lambda->vars->local[j].sym), lambda->vars->local[j].capture?"*":"");
      fprintf(f, "\n");
    }
    if (lambda->vars->bvar.n > 0)
    {
      fprintf(f, "%-7s", "Out:");
      VEC_FOR(j, &lambda->vars->bvar)
      {
        BoxVar* bv = lambda->vars->bvar.getptr(j);
        fprintf(f, "[%s,%d,%s] ", Ssstr(bv->name), bv->idx, bv->islocal?"true":"false");
      }
      fprintf(f, "\n");
    }
  }
  if (lambda->ks.size > 0)
  {
    fprintf(f, "%-7s", "Const:");
    VEC_FOR(j, &lambda->ks)
    {
      fprintf(f, "[%d,", j);
      OutputPortFileObj ofile;
      ofile.file = f;
      printvalue0(&ofile, lambda->ks.getptr(j), true);
      fprintf(f, "] ");
    }
    fprintf(f, "\n");
  }
  printccode0(f, lambda, -1);
}

#define CODE_FMT "%-20s"
#define PrintCode(CODE) fprintf(f, CODE_FMT, #CODE)
#define OFFSET_FMT "%-3d"
#define BLANK_FMT "    "
#define PrintOffset(A) fprintf(f, OFFSET_FMT "" BLANK_FMT "" BLANK_FMT, A)
#define PrintOffset2(A, B) fprintf(f, OFFSET_FMT " " OFFSET_FMT "" BLANK_FMT, A, B)
#define PrintOffset3(A, B, C) fprintf(f, OFFSET_FMT " " OFFSET_FMT " " OFFSET_FMT, A, B, C)

void VM::printccode0(FILE *f, LambdaPtr lambda, int pc)
{
  for (int n = lambda->getcodestart(); n >= 0; n--)
  {
    if (pc == n)
      fprintf(f, "[PC]");
    fprintf(f, "[%d\t]", n);
    Instruction i = lambda->fetchcode()->get(n);
    byte op = GET_OP(i);
    switch(op) {
    case OP_CONSEXT: {
      int A, B, C; getcode_cons2(i, A, B, C);
      PrintCode(CONSEXT);
      PrintOffset3(A, B, C);
      fprintf(f, "\t; set %d as (cons %d %d)", A, B, C);
      break;
    }
    case OP_CONS: {
      int A; getcode_cons(i, A);
      PrintCode(CONS);
      PrintOffset(A);
      fprintf(f, "\t\t; set %d as (cons %d %d)", A, A, A+1);
      break;
    }
    case OP_LIST: {
      int A; getcode_list(i, A);
      PrintCode(LIST);
      PrintOffset(A);
      fprintf(f, "\t; set %d as (list %d)", A, A);
      break;
    }
    case OP_LISTK: {
      int A, B; getcode_listk(i, A, B);
      PrintCode(LISTK);
      PrintOffset(A);
      PrintOffset(B);
      fprintf(f, "\t; set %d as ", A);
      fprintf(f, "(list ");
      OutputPortFileObj ofile;
      ofile.file = f;
      printvalue0(&ofile, G(this)->kconst[B], true);
      fprintf(f, " %d)", A);
      break;
    }
    case OP_LIST2VEC: {
      int A; getcode_list2vec(i, A);
      PrintCode(LIST2VECTOR);
      PrintOffset(A);
      fprintf(f, "\t; set %d as (list->vector %d)", A, A);
      break;
    }
    case OP_APPEND: {
      int A; getcode_append(i, A);
      PrintCode(APPEND);
      PrintOffset(A);
      fprintf(f, "\t; set %d as (append %d %d)", A, A, A+1);
      break;
    }
    case OP_APPEND0: {
      int A; getcode_append0(i, A);
      PrintCode(APPEND0);
      PrintOffset(A);
      fprintf(f, "\t; set %d as (append %d)", A, A);
      break;
    }
    case OP_APPENDEXT: {
      int A, B, C; getcode_append2(i, A, B, C);
      PrintCode(APPENDEXT);
      PrintOffset(A);
      PrintOffset(B);
      PrintOffset(C);
      fprintf(f, "\t; set %d as (append %d %d)", A, B, C);
      break;
    }
    case OP_ASSIGN: {
      int target, from;getcode_assign(i, target, from);
      PrintCode(ASSIGN);
      PrintOffset2(target, from);
      fprintf(f, "\t; set %d as ", target);
      OutputPortFileObj ofile;
      ofile.file = f;
      printvalue0(&ofile, lambda->getk(from), true);
      break;
    }
    case OP_TAILCALLAPP: {
      int k, len;getcode_tailcallapp(i, k, len);
      PrintCode(TAILCALLAPP);
      PrintOffset2(k, len);
      fprintf(f, "\t; tail call %d upto len %d", k, len);
      break;
    }
    case OP_CALLAPP: {
      int k, len;getcode_callapp(i, k, len);
      PrintCode(CALLAPP);
      PrintOffset2(k, len);
      fprintf(f, "\t; set %d as the result of calling %d upto len %d", k, k, len);
      break;
    }
    case OP_RETURN: {
      PrintCode(RETURN);
      break;
    }
    case OP_JUMPLABEL: {
      int target;getcode_jmplabel(i, target);
      PrintCode(JUMPLABEL);
      PrintOffset(target);
      break;
    }
    case OP_REFOUT0: {
      int target, from;getcode_refout0(i, target, from);
      ValueT* k = lambda->getk(from);
      SymPtr sym = symref(k);
      PrintCode(REFOUT0);
      PrintOffset2(target, from);
      fprintf(f, "\t; set %d as %s", target, Ssstr(sym));
      break;
    }
    case OP_REFLOCAL: {
      int target, from;getcode_reflocal(i, target, from);
      SymPtr var = lambda->vars->reflocal(from);
      PrintCode(REFLOCAL);
      PrintOffset2(target, from);
      fprintf(f, "\t; set %d as %s", target, Ssstr(var));
      break;
    }
    case OP_REFBVAR: {
      int target, from;getcode_refbvar(i, target, from);
      BoxVar* bv = lambda->vars->refbvar(from);
      PrintCode(REFBVAR);
      PrintOffset2(target, from);
      fprintf(f, "\t; set %d as %s", target, Ssstr(bv->name));
      break;
    }
    case OP_DEFOUT0: {
      int target, from;getcode_defout0(i, target, from);
      ValueT* k = lambda->getk(target);
      SymPtr sym = symref(k);
      PrintCode(DEFOUT0);
      PrintOffset2(target, from);
      fprintf(f, "\t; %s", Ssstr(sym));
      break;
    }
    case OP_DEFLOCAL: {
      int target, from;getcode_deflocal(i, target, from);
      SymPtr var = lambda->vars->reflocal(target-1);
      PrintCode(DEFLOCAL);
      PrintOffset2(target, from);
      fprintf(f, "\t; def %s(%d) from %d", Ssstr(var), target, from);
      break;
    }
    case OP_SETLOCAL: {
      int target, from;getcode_setlocal(i, target, from);
      PrintCode(SETLOCAL);
      PrintOffset2(target, from);
      SymPtr var = lambda->vars->reflocal(target);
      fprintf(f, "\t; set %s(%d) from %d", Ssstr(var), target, from);
      break;
    }
    case OP_SETBOX: {
      int target, from;getcode_setbox(i, target, from);
      PrintCode(SETBOX);
      PrintOffset2(target, from);
      SymPtr var = lambda->vars->reflocal(target);
      fprintf(f, "\t; set box %s(%d) from %d", Ssstr(var), target, from);
      break;
    }
    case OP_REFBOX: {
      int target, from;getcode_refbox(i, target, from);
      PrintCode(REFBOX);
      PrintOffset2(target, from);
      SymPtr var = lambda->vars->reflocal(from);
      fprintf(f, "\t; ref box %s(%d) to %d", Ssstr(var), from, target);
      break;
    }
    case OP_SETBVAR: {
      int target, from;getcode_setbvar(i, target, from);
      BoxVar* bv = lambda->vars->refbvar(target);
      PrintCode(SETBVAR);
      PrintOffset2(target, from);
      fprintf(f, "\t; set %s from %d", Ssstr(bv->name), from);
      break;
    }
    case OP_SETOUT0: {
      int target, from;getcode_setout0(i, target, from);
      ValueT* k = lambda->getk(target);
      SymPtr sym = symref(k);
      PrintCode(SETOUT0);
      PrintOffset2(target, from);
      fprintf(f, "\t; set %s from %d", Ssstr(sym), from);
      break;
    }
    case OP_IFFALSEJUMP: {
      int A, B;getcode_iffalsejmp(i, A, B);
      PrintCode(IFFALSEJUMP);
      PrintOffset2(A, B);
      fprintf(f, "\t; if %d == #f then jumpto %d", B, A);
      break;
    }
    case OP_LAMBDA: {
      int target, k;getcode_lambda(i, target, k);
      PrintCode(LAMBDA);
      PrintOffset2(target, k);
      fprintf(f, "\t; set %d as a closure from lambda %d", target, k);
      break;
    }
    case OP_PROMISE: {
      int target;getcode_promise(i, target);
      PrintCode(PROMISE);
      PrintOffset(target);
      fprintf(f, "\t; set %d as a promise from closure %d", target, target);
      break;
    }
    default: Error(this, "unknown op %d", op);
    }
    fprintf(f, "\n");
  }
}

#define pcnext() --pc
#define stkvt(offset) (base+(offset))

enum CallAct {
  CALLACT_NONE,
  CALLACT_DONE,
  CALLACT_ENTER,
  CALLACT_RESUME_CC,
  CALLACT_RESUME_TAIL,
  CALLACT_YIELD_CC,
  CALLACT_TAILRET,
  CALLACT_CC_TAILRET
};

struct CallAppState {
  CallAppState():dywind(NULL), istail(false), curiport(NULL), curoport(NULL),
                 force(false), callcc(false), unwind(NULL), fromapply(false),
                 argvready(false) {
    argv.flat = NULL;
    argv.flatn = 0;
    argv.tail = NULL;
  }
  bool callcc;
  UnWindFrame unwind;
  bool fromapply;
  bool force;
  DynamicWindObj* dywind;
  bool istail;
  InputPortObj* curiport;
  OutputPortObj* curoport;
  bool argvready;
  ValueTArgs argv;
};

/* Argument-view helpers over ValueTArgs.  An apply-sourced view describes a
   flat prefix followed by a proper-list tail; consumers read it through
   scm_args_next and never materialize the whole argument list. */
static void args_init(ValueTArgs* args, ValueT* flat, int flatn, ValueT* tail)
{
  args->flat = flat;
  args->flatn = flatn;
  args->tail = tail;
}

/* Number of arguments in a view: flat prefix plus the tail list length. */
static int args_count(VM* vm, const ValueTArgs* args)
{
  int n = args->flatn;
  if (args->tail == NULL)
    return n;
  int tailn = SCM::thlength(args->tail);
  Assert(vm, tailn >= 0, "internal error, argument tail is not a proper list");
  return n + tailn;
}

/* Argument view for a complex native: the apply/recall view if one was
   installed, otherwise the plain call-site slots (base+1 .. base+len). */
static void callargs(VM* vm, ValueT* base, int len, CallAppState* state,
    ValueTArgs* args)
{
  (void)vm;
  if (state->argvready)
  {
    *args = state->argv;
    state->argvready = false;
  }
  else
    args_init(args, base + 1, len, NULL);
}

/* Consume the remaining flat prefix and tail into one list.  The tail is
   reused as the suffix (zero cons for a sole apply tail); only the remaining
   flat prefix is consed in front of it. */
static ValueT args_packrest(VM* vm, ValueTArgs* args)
{
  int flatn = args->flatn;
  Sgcvar1(vm, rest);
  *rest = (args->tail != NULL) ? *args->tail : Snullref;
  for (int i = flatn - 1; i >= 0; i--)
    setpair(rest, SCM::cons(vm, args->flat + i, rest));
  args->flat += flatn;
  args->flatn = 0;
  args->tail = NULL;
  return *rest;
}

/* View form of packvals: 0 values -> null, 1 -> bare value, >=2 -> ValuesObj. */
static ValueT args_packvalues(VM* vm, ValueTArgs* args)
{
  int n = args_count(vm, args);
  if (n == 0)
    return Snullref;
  if (n == 1)
    return *scm_args_next(vm, args);
  Sgcvar1(vm, lst);
  *lst = args_packrest(vm, args);
  return SCM::packvalues(vm, lst);
}

/* Bind fixed/rest slots from an apply-sourced argument view, keeping the
   former expandarity wording.  fname is the procedure name for diagnostics;
   closures pass an empty string (their former text had no name prefix). */
static void bindargs(VM* vm, ValueT* base, int argnum, bool argrest,
                     const char* fname, ValueTArgs* args)
{
  if (argrest)
  {
    int fixed = argnum - 1;
    for (int i = 0; i < fixed; i++)
    {
      ValueT* v = scm_args_next(vm, args);
      if (v == NULL)
        Error(vm, "%s: arity mismatch, provide %d, need at least %d", fname, i + 1, fixed);
      base[1 + i] = *v;
    }
    base[argnum] = args_packrest(vm, args);
  }
  else
  {
    for (int i = 0; i < argnum; i++)
    {
      ValueT* v = scm_args_next(vm, args);
      if (v == NULL)
        Error(vm, "%s: arity mismatch, provide %d, need %d", fname, i + 1, argnum);
      base[1 + i] = *v;
    }
    ValueT* extra = scm_args_next(vm, args);
    Assert(vm, extra == NULL, "%s: arity mismatch, provide more then need %d", fname, argnum);
  }
}

static void shrinkarity(VM* vm, ValueT* base, int len, int argnum)
{
  if (len >= argnum)
  {
    setpair(stkvt(len), SCM::cons(vm, stkvt(len), Snullref));
    for (int i = len-1; i >= argnum; i--)
      setpair(stkvt(i), SCM::cons(vm, stkvt(i), stkvt(i+1)));
  }
  else
    setnull(stkvt(argnum));
}

static void expandarity(VM* vm, ValueT* base, int argnum, bool argrest, const char* fname)
{
  int len = 1;
  Sgcvar1(vm, arity);
  *arity = stkvt(len);
  if (argrest)
  {
    for (int i = len; i < argnum; i++, arity = Scdr(arity))
    {
      Assert(vm, ispair(arity), "%s: arity mismatch, provide %d, need at least %d",
             fname, i, argnum-1);
      *stkvt(i) = Scar(arity);
    }
    *stkvt(argnum) = arity;
  }
  else
  {
    for (int i = len; i <= argnum; i++, arity = Scdr(arity))
    {
      Assert(vm, ispair(arity), "%s: arity mismatch, provide %d, need %d",
             fname, i, argnum);
      *stkvt(i) = Scar(arity);
    }
    Assert(vm, isnull(arity), "%s: arity mismatch, provide more then need %d",
           fname, argnum);
  }
}

static void ensurearity(VM* vm, ValueT* base, int len, int argnum, bool argrest, const char* fname, bool fromapply)
{
  if (fromapply)
    expandarity(vm, base, argnum, argrest, fname);
  else
  {
    if (argrest)
    {
      Assert(vm, len >= argnum - 1, "%s: arity mismatch, provide %d need at least %d", fname, len, argnum - 1);
      shrinkarity(vm, base, len, argnum);
    }
    else
      Assert(vm, len == argnum, "%s: arity mismatch, provide %d need %d", fname, len, argnum);
  }
}

static ValueT* singlevalue(VM* vm, ValueT* value, const char* who)
{
  if (isvaluesobj(value))
  {
    ValueT* vals = &valuesobjref(value)->data;
    if (ispair(vals) && isnull(Scdr(vals)))
      return Scar(vals);
    Error(vm, "%s: expected one value, got %d", who, SCM::length(vm, vals));
  }
  return value;
}

/* Turn the tail of an apply view into the actual argument suffix of the
   target call.  `src` holds a proper list of `n` apply arguments whose last
   element must itself be a list L; the result placed in `*dst` is the list
   of the first n-1 elements followed by the elements of L (reusing L when
   n == 1). */
static void applyprefixtail(VM* vm, ValueT* src, int n, ValueT* dst)
{
  Assert(vm, n >= 1, "internal error, empty apply tail");
  ValueT* lastp = src;
  for (int i = 0; i < n - 1; i++)
  {
    Assert(vm, ispair(lastp), "internal error, apply tail too short");
    lastp = Scdr(lastp);
  }
  Assert(vm, ispair(lastp), "internal error, apply tail too short");
  ValueT* Lcell = Scar(lastp);
  AssertVT(vm, SCM::listp(Lcell), Lcell, "apply: contract violation list?");
  if (n == 1)
  {
    *dst = *Lcell;
    return;
  }
  Sgcvar2(vm, rev, result);
  *rev = Snullref;
  ValueT* p = src;
  for (int i = 0; i < n - 1; i++)
  {
    Assert(vm, ispair(p), "internal error, apply tail too short");
    setpair(rev, SCM::cons(vm, Scar(p), rev));
    p = Scdr(p);
  }
  *result = *Lcell;
  p = rev;
  while (ispair(p))
  {
    setpair(result, SCM::cons(vm, Scar(p), result));
    p = Scdr(p);
  }
  *dst = *result;
}

static void shrinkapplyarity(VM* vm, ValueT* base, int* olen)
{
  int len = *olen;
  Assert(vm, len >= 2, "apply: arity mismatch, provide %d need at least 2", len);
  VM* stk = vm;
  ValueT* lastarg = stkvt(len);
  AssertVT(vm, SCM::listp(lastarg), lastarg, "apply: contract violation list?");
  for (int i = len-1; i >= 2; i--)
    setpair(stkvt(i), SCM::cons(vm, stkvt(i), stkvt(i+1)));
  *stkvt(0) = stkvt(1);
  *stkvt(1) = stkvt(2);
  stk->setvoid(stkvt(2), stkvt(len));
  *olen = 1;
}

static void flatshrinkapplyarity(VM* vm, ValueT* base, ValueT* arg)
{
  // flatten
  int arglen = SCM::length(vm, arg);
  Assert(vm, arglen >= 2, "apply: arity mismatch, provide %d need at least 2", arglen);
  Sgcvar2(vm, arrarg, out);
  ArrayObj* arr = NULL;
  setarray(arrarg, arr = Sr2(vm, ArrayObj, vm, arglen));
  int i = 0;
  PAIR_FOR(p, arg)
    arr->set(i++, Scar(p));
  // shrink
  ValueT* lastarg = arr->get(i-1);
  AssertVT(vm, SCM::listp(lastarg), lastarg, "apply: contract violation list?");
  for (int j = arglen-2; j >= 1; j--)
  {
    ValueT* ki = arr->get(j), *ki1 = arr->get(j+1);
    setpair(ki, SCM::cons(vm, ki, ki1));
  }
  *stkvt(0) = arr->get(0);
  *stkvt(1) = arr->get(1);
}

static CallFrame* cowfrm(VM* vm, CallFrame* src)
{
  Sgcvar1(vm, hold);
  CallFrame* dst = src->copy(vm);
  setref(hold, dst);
  if (src->seg->frozen > 0)
  {
    int n = (int) (src->top - src->base);
    dst->seg = G(vm)->newsegment(n + 1);
    ValueT* nbase = dst->seg->first();
    dst->base = nbase;
    dst->top = nbase + n;
    for (int i = 0; i < n; i++)
      *(nbase + i) = *(src->base + i);
  }
  return dst;
}

static void checkcallcc(VM* vm, CallFrame** frm, ValueT** procp, int* olen, CallAppState* callstate)
{
  CallFrame* oldfrm = *frm;
  static const char* METHOD = "call-with-current-continuation";
  int len = *olen;
  ValueT* base = *procp;
  ValueT* cc = stkvt(1);
  if (callstate->fromapply)
  {
    AssertVT(vm, ispair(cc), cc, "%s: internal error in apply", METHOD);
    AssertVT(vm, isnull(Scdr(cc)), cc, "%s: internal only needs one parameter", METHOD);
    *cc = Scar(cc);
    callstate->fromapply = false;
  }
  else
  {
    ValueTArgs args;
    callargs(vm, base, len, callstate, &args);
    int argn = args_count(vm, &args);
    Assert(vm, argn == 1, "%s: needs only 1 argument", METHOD);
    cc = scm_args_next(vm, &args);
  }
  bool argrest = false;
  if (isclosure(cc))
  {
    ClosurePtr ccc = closureref(cc);
    Assert(vm, ccc->lambda->argnum == 1 || (ccc->lambda->argnum == 2 && ccc->lambda->argrest),
           "%s: closure object parameter wrong", METHOD);
    argrest = ccc->lambda->argrest;
  }
  else if (isnativeproc(cc))
  {
    NativeProcObj* ccproc = nativeprocref(cc);
    Assert(vm, ccproc->argnum == 1 || (ccproc->argnum == 2 && ccproc->argrest),
           "%s: closure object parameter wrong", METHOD);
    argrest = ccproc->argrest;
  }
  else
    Error(vm, "%s: needs closure object", METHOD);
  *stkvt(0) = cc;
  ContinuationObj* newcont = Sr3(vm, ContinuationObj, oldfrm, base, callstate->istail);
  newcont->dywind = vm->dywind;
  newcont->dystage = vm->dywind ? (int)vm->dywind->state : 0;
  setcontinuation(stkvt(1), newcont);
  if (argrest) *stkvt(2) = Snullref;
  callstate->callcc = true;
  *olen = 1;
  vm->curfrm = *frm = cowfrm(vm, oldfrm);
  *procp = (*frm)->base + (base - oldfrm->base);
}

struct CallFileInfo {
  CallFileInfo(): state(NULL), argnum(0) {}
  CallAppState* state;
  ValueT proc;
  ValueT file;
  int argnum;
};

static void closecuriport(VM* vm, CallFrame* frm)
{
  if (isiport(frm->base + 1))
  {
    iportref(frm->base + 1)->close();
    frm->env.curiport = isiport(frm->base + 2) ? iportref(frm->base + 2) : NULL;
  }
  else
  {
    Assert(vm, frm->env.curiport != NULL, "internal error, curiport lost");
    frm->env.curiport->close();
  }
}

static void closecuroport(VM* vm, CallFrame* frm)
{
  if (isoport(frm->base + 1))
  {
    oportref(frm->base + 1)->close();
    frm->env.curoport = isoport(frm->base + 2) ? oportref(frm->base + 2) : NULL;
  }
  else
  {
    Assert(vm, frm->env.curoport != NULL, "internal error, curoport lost");
    frm->env.curoport->close();
  }
}

static void callwithfile(VM* vm, ValueT* base, int len, CallFileInfo* info, const char* METHOD)
{
  CallAppState* callstate = info->state;

  ValueT* cw = stkvt(1);
  ValueT* proc = NULL, *file = NULL;
  if (callstate->fromapply)
  {
    AssertVT(vm, ispair(cw), cw, "%s: internal error in apply", METHOD);
    file = Scar(cw);
    cw = Scdr(cw);
    AssertVT(vm, ispair(cw), cw, "%s: needs 2 arguments", METHOD);
    proc = Scar(cw);
    AssertVT(vm, isnull(Scdr(cw)), cw, "%s: two much arguments other than 2", METHOD);
    info->file = *file;
    info->proc = *proc;
    callstate->fromapply = false;
  }
  else
  {
    ValueTArgs args;
    callargs(vm, base, len, callstate, &args);
    int argn = args_count(vm, &args);
    Assert(vm, argn == 2, "%s: needs 2 arguments, not %d", METHOD, argn);
    file = scm_args_next(vm, &args);
    proc = scm_args_next(vm, &args);
    info->file = *file;
    info->proc = *proc;
  }
  file = &info->file;
  proc = &info->proc;
  AssertVT(vm, isstr(file), file, "%s: not a string", METHOD);
  if (isnativeproc(proc))
  {
    NativeProcObj* ccproc = nativeprocref(proc);
    Assert(vm, ccproc->argnum == -1 ||
           ccproc->argnum == info->argnum ||
           (ccproc->argnum == info->argnum+1 && ccproc->argrest),
           "%s: closure object parameter wrong", METHOD);
  }
  else if (isclosure(proc))
  {
    ClosurePtr ccc = closureref(proc);
    Assert(vm, ccc->lambda->argnum == info->argnum || (ccc->lambda->argnum == info->argnum+1 && ccc->lambda->argrest),
           "%s: closure object parameter wrong", METHOD);
  }
  else
    AssertVT(vm, iscontinuation(proc), proc, "%s: not a closure", METHOD);
}

static void withinputfromfile(VM* vm, CallFrame* frm, ValueT* base, int* olen, CallAppState* callstate)
{
  const static char* METHOD = "with-input-from-file";

  CallFileInfo info;
  info.state = callstate;
  info.argnum = 0;
  callwithfile(vm, base, *olen, &info, METHOD);
  Sgcvar2(vm, proc, file);
  *proc = info.proc;
  *file = info.file;
  StrPtr fn = strref(file);
  const char* filename = Ssstr(fn);
  FILE* fhandle = fopen(filename, "r");
  if (fhandle == NULL)
  {
    Print("%s: error read file %s", METHOD, filename);
    throw "ReadError: failed to read file";
  }
  *stkvt(0) = *proc;
  InputPortObj* iport = NULL;
  setiport(stkvt(1), iport = Sr0(vm, InputPortObj));
  iport->file = fhandle;
  iport->fname = fn;
  callstate->unwind = &closecuriport;
  callstate->curiport = iport;
  if (!isclosure(proc))
  {
    if (frm->env.curiport)
      setiport(stkvt(2), frm->env.curiport);
    frm->env.curiport = iport;
  }
  *olen = 0;
}

static void withoutputtofile(VM* vm, CallFrame* frm, ValueT* base, int* olen, CallAppState* callstate)
{
  const static char* METHOD = "with-output-to-file";

  CallFileInfo info;
  info.state = callstate;
  info.argnum = 0;
  callwithfile(vm, base, *olen, &info, METHOD);
  Sgcvar2(vm, proc, file);
  *proc = info.proc;
  *file = info.file;
  StrPtr fn = strref(file);
  const char* filename = Ssstr(fn);
  FILE* fhandle = fopen(filename, "w");
  if (fhandle == NULL)
  {
    Print("%s: error create file %s", METHOD, filename);
    throw "Error: failed to create file";
  }
  *stkvt(0) = *proc;
  OutputPortFileObj* oport = NULL;
  setoport(stkvt(1), oport = Sr0(vm, OutputPortFileObj));
  oport->file = fhandle;
  oport->fname = fn;
  callstate->unwind = &closecuroport;
  callstate->curoport = oport;
  if (!isclosure(proc))
  {
    if (frm->env.curoport)
      setoport(stkvt(2), frm->env.curoport);
    frm->env.curoport = oport;
  }
  *olen = 0;
}

static PromiseObj* newpromise(VM* vm, ClosureObj* clo)
{
  PromiseObj* promise = Sr0(vm, PromiseObj);
  Sgcvar1(vm, tmp);
  setpromise(tmp, promise);
  PromiseCellObj* promcell = promise->cell = Sr0(vm, PromiseCellObj);
  promcell->clo = clo;
  promcell->state = PROMISE_LAZY;
  return promise;
}

static bool callforce(VM* vm, CallFrame* frm, ValueT* base, int* olen, CallAppState* state)
{
  int len = *olen;
  const static char* METHOD = "force";

  ValueT* cw = stkvt(1);
  ValueT* proc = NULL;
  if (state->fromapply)
  {
    AssertVT(vm, ispair(cw), cw, "%s: internal error in apply", METHOD);
    proc = Scar(cw);
    AssertVT(vm, isnull(Scdr(cw)), cw, "%s: two much arguments", METHOD);
    *stkvt(1) = *proc;
    state->fromapply = false;
  }
  else
  {
    ValueTArgs args;
    callargs(vm, base, len, state, &args);
    int argn = args_count(vm, &args);
    Assert(vm, argn == 1, "%s: needs 1 arguments, not %d", METHOD, argn);
    proc = scm_args_next(vm, &args);
  }
  *olen = 0;
  if (ispromise(proc))
  {
    PromiseObj* prom = promiseref(proc);
    Assert(vm, prom->cell != NULL, "internal error, promise's cell is null");
    if (prom->cell->state == PROMISE_EAGER)
    {
      *stkvt(0) = prom->cell->val;
      return false;
    }
    else
    {
      state->force = true;
      *stkvt(1) = *proc;
      setclosure(stkvt(0), prom->cell->clo);
      return true;
    }
  }
  else
  {
    *stkvt(0) = proc;
    return false;
  }
}

static void checkdywindlambda(VM* vm, ValueT* proc, const char* what)
{
  if (isnativeproc(proc))
  {
    NativeProcObj* ccproc = nativeprocref(proc);
    Assert(vm, ccproc->argnum == 0 || (ccproc->argnum == 1 && ccproc->argrest),
           "%s: need a closure obj", what);
  }
  else if (isclosure(proc))
  {
    ClosurePtr ccc = closureref(proc);
    Assert(vm, ccc->lambda->argnum == 0 || (ccc->lambda->argnum == 1 && ccc->lambda->argrest),
           "%s: need a closure obj", what);
  }
  else
    ErrorVT(vm, proc, "%s, need a closure obj", what);
}

static void calldynamicwind(VM* vm, CallFrame* frm, ValueT* base, int* olen, CallAppState* state)
{
  int len = *olen;
  const static char* METHOD = "dynamic-wind";

  ValueT* cw = stkvt(1);
  ValueT* before = NULL, *body = NULL, *after = NULL;
  if (state->fromapply)
  {
    AssertVT(vm, ispair(cw), cw, "%s: internal error in apply", METHOD);
    before = Scar(cw);
    cw = Scdr(cw);
    AssertVT(vm, ispair(cw), cw, "%s: need 3 arguments", METHOD);
    body = Scar(cw);
    cw = Scdr(cw);
    AssertVT(vm, ispair(cw), cw, "%s: need 3 arguments", METHOD);
    after = Scar(cw);
    cw = Scdr(cw);
    AssertVT(vm, isnull(cw), cw, "%s: two much arguments", METHOD);
    state->fromapply = false;
  }
  else
  {
    ValueTArgs args;
    callargs(vm, base, len, state, &args);
    int argn = args_count(vm, &args);
    Assert(vm, argn == 3, "%s: needs 3 arguments, not %d", METHOD, argn);
    before = scm_args_next(vm, &args);
    body = scm_args_next(vm, &args);
    after = scm_args_next(vm, &args);
  }
  checkdywindlambda(vm, before, METHOD);
  checkdywindlambda(vm, body, METHOD);
  checkdywindlambda(vm, after, METHOD);
  DynamicWindObj* dywind = Sr0(vm, DynamicWindObj);
  dywind->parent = vm->dywind;
  vm->dywind = dywind;
  dywind->before = before;
  dywind->body = body;
  dywind->after = after;
  dywind->state = DW_BEFORE;
  dywind->istail = state->istail;
  state->dywind = dywind;
  *stkvt(0) = before;
  *olen = 0;
}

enum DyWindStep {
  DYWIND_STEP_CALL,
  DYWIND_STEP_DONE,
};

static DyWindStep dywindadvance(VM* vm, DynamicWindObj* dywind, ValueT* slot)
{
  switch (dywind->state) {
  case DW_BEFORE:
    dywind->state = DW_BODY;
    *slot = dywind->body;
    return DYWIND_STEP_CALL;
  case DW_BODY:
    dywind->retval = slot;
    dywind->state = DW_AFTER;
    *slot = dywind->after;
    return DYWIND_STEP_CALL;
  case DW_AFTER:
    dywind->state = -1;
    vm->dywind = dywind->parent;
    *slot = dywind->retval;
    return DYWIND_STEP_DONE;
  default:
    Error(vm, "internal error, dynamic-wind state %d", dywind->state);
  }
  return DYWIND_STEP_DONE;
}

static void boxcapturedlocals(VM* vm, CallFrame* frm, LambdaPtr lambda);
static CallFrame* recallforce(VM* vm, CallFrame* frm, ValueT* base)
{

  PromiseObj* prom = promiseref(base);
  frm->force->cell = prom->cell;
  ClosureObj* newcall = prom->cell->clo;
  frm->start = base;
  frm->force = prom;
  /* Candidate range only: it deliberately reaches past the segment end to test
     for it, and newsegment() below may collect while it is still unwritten.
     visit() walks [base, top), so the frame must keep the old, consistent pair
     until the segment decision is made. */
  ValueT* top = frm->base + 1 + newcall->lambda->top;
  if (frm->seg->frozen > 0 || top >= frm->seg->end())
  {
    StackSegment* seg = G(vm)->newsegment(newcall->lambda->top + 2);
    frm->seg = seg;
    frm->base = seg->first();
    top = frm->base + 1 + newcall->lambda->top;
    Assert(vm, top < seg->end(), "alloc stack seg error in ctorfrm, arity: %d too big", newcall->lambda->top);
  }
  frm->top = top;
  for (int j = 0; j <= newcall->lambda->argnum; j++)
    *(frm->base+j) = base+j;
  setclosure(frm->base, newcall);
  vm->setvoid(frm->base+newcall->lambda->argnum+1, frm->top-1);
  boxcapturedlocals(vm, frm, newcall->lambda);
  return frm;
}

static void callvalues(VM* vm, ValueT* base, int len, CallAppState* state)
{

  ValueT* applyargs = NULL;
  if (state->fromapply)
  {
    applyargs = base + 1;
    AssertVT(vm, SCM::listp(applyargs), applyargs, "values: contract violation list?");
    len = SCM::length(vm, applyargs);
    state->fromapply = false;
  }
  ValuesObj* obj = Sr0(vm, ValuesObj);
  setvaluesobj(base, obj);
  if (applyargs != NULL)
  {
    obj->data = *applyargs;
    *(base + 1) = Svoidref;
  }
  else
  {
    ValueTArgs args;
    callargs(vm, base, len, state, &args);
    Sgcvar1(vm, vals);
    *vals = args_packrest(vm, &args);
    obj->data = *vals;
    for (int i = 0; i < len; i++)
      *(base + 1 + i) = Svoidref;
  }
}

static void boxcapturedlocals(VM* vm, CallFrame* frm, LambdaPtr lambda)
{
  LambdaVarsObj* vars = lambda->vars;
  if (vars == NULL)
    return;
  for (int i = 0; i < vars->local.n; i++)
  {
    LocalVar* lv = vars->local.getptr(i);
    if (lv->capture || lv->assigned)
    {
      ValueT* slot = frm->base + 1 + i;
      BoxObj* box = Sr1(vm, BoxObj, *slot);
      setbox(slot, box);
    }
  }
}

static CallFrame* ctorclosurefrm(VM* vm, bool istail, CallFrame* frm, ValueT* base, int len, CallAppState* callstate)
{
  ClosurePtr newcall = closureref(base);
  if (callstate->argvready)
  {
    ValueTArgs args = callstate->argv;
    callstate->argvready = false;
    bindargs(vm, base, newcall->lambda->argnum, newcall->lambda->argrest, "", &args);
  }
  else
  {
    if (!callstate->fromapply)
    {
      for (int i = 1; i <= len; i++)
        base[i] = *singlevalue(vm, base + i, "procedure");
    }
    ensurearity(vm, base, len, newcall->lambda->argnum, newcall->lambda->argrest, "", callstate->fromapply);
  }
  if (!istail || callstate->callcc || callstate->unwind || callstate->force || callstate->dywind)
  {
    if ((callstate->force || callstate->callcc || callstate->unwind) && istail)
      goto tail;
    frm = vm->newfrm(frm, base, newcall->lambda->argnum, newcall->lambda->top);
    frm->start = base;
    if (callstate->force)
    {
      ValueT* prom = base+1;
      Assert(vm, ispromise(prom), "internal error, not a promise in force");
      frm->force = promiseref(prom);
    }
    if (callstate->unwind) frm->unwind = callstate->unwind;
    if (callstate->dywind) frm->dynwind = callstate->dywind;
  }
  else
  {
  tail:
    frm->tailcall = true;
    if (callstate->force)
    {
      ValueT* prom = base + 1;
      Assert(vm, ispromise(prom), "internal error, not a promise in force");
      frm->force = promiseref(prom);
    }
    if (callstate->unwind) frm->unwind = callstate->unwind;
    ValueT* top = frm->base + 1 + newcall->lambda->top;
    if (frm->seg->frozen > 0 || top >= frm->seg->end())
    {
      StackSegment* seg = G(vm)->newsegment(newcall->lambda->top + 2);
      frm->seg = seg;
      frm->base = seg->first();
      top = frm->base + 1 + newcall->lambda->top;
      Assert(vm, top < seg->end(), "alloc stack seg error in ctorfrm, arity: %d too big", newcall->lambda->top);
    }
    frm->top = top;
    int j = 0;
    for (; j <= newcall->lambda->argnum; j++)
      *(frm->base+j) = base+j;
  }
  if (callstate->curiport) frm->env.curiport = callstate->curiport;
  if (callstate->curoport) frm->env.curoport = callstate->curoport;
  vm->setvoid(frm->base+newcall->lambda->argnum+1, frm->top-1);
  boxcapturedlocals(vm, frm, newcall->lambda);
  return frm;
}

enum CallComplexAct {
  CALL_COMPLEX_NONE,
  CALL_COMPLEX_RECALL,
  CALL_COMPLEX_AFTER,
  CALL_COMPLEX_ENTER,
  CALL_COMPLEX_RESUME_CC,
  CALL_COMPLEX_RESUME_TAIL,
  CALL_COMPLEX_YIELD_CC,
  CALL_COMPLEX_TAIL_RETURN,
};

static void runthunk(VM* vm, ValueT* proc);
static void teardowndeadframes(VM* vm);
static void unwinddynamichain(VM* vm);
static void teardownstack(VM* vm);


static void coresume_run(VM* vm, VM* costk, CallFrame* target)
{
  TRY {
    costk->execute0(target);
  }
  CATCH(err) {
    (void)err;
    costk->state = CO_DEAD;
    teardownstack(costk);
    G(vm)->ac0 = *costk->resslot = Svoidref;
  }
}

static void placefirstargs(VM* vm, CallFrame* C0, LambdaPtr lambda, ValueTArgs* args)
{
    int n = args_count(vm, args);
    if (lambda->argrest)
      Assert(vm, n >= lambda->argnum - 1, "coroutine: arity mismatch, provide %d need at least %d", n, lambda->argnum - 1);
    else
      Assert(vm, n == lambda->argnum, "coroutine: arity mismatch, provide %d need %d", n, lambda->argnum);
    int fixed = lambda->argrest ? lambda->argnum - 1 : lambda->argnum;
    for (int i = 0; i < fixed; i++)
      *(C0->base + 1 + i) = *scm_args_next(vm, args);
    if (lambda->argrest)
      *(C0->base + lambda->argnum) = args_packrest(vm, args);
}

static CallComplexAct coresume(VM* vm, CallFrame** frm, ValueT* base, VM* costk, ValueTArgs* args, bool istail)
{
  VM* callerstk = vm;
  costk->state = CO_OK;
  costk->callerstk = callerstk;
  costk->resslot = base;
  if (costk->curfrm->getpc() < 0)
  {
    CallFrame* C0 = costk->curfrm;
    ClosurePtr body = closureref(C0->base);
    LambdaPtr lambda = body->lambda;
    placefirstargs(vm, C0, lambda, args);
    boxcapturedlocals(vm, C0, lambda);
    C0->setpc(lambda->getcodestart());
    coresume_run(vm, costk, C0);
    return istail ? CALL_COMPLEX_RESUME_TAIL : CALL_COMPLEX_RESUME_CC;
  }
    CallFrame* Y = costk->curfrm;
  /* later resume: pack 0..N args into the yield return slot (single slot);
     the argument view handles flat call slots and apply tails alike */
  ValueT packed = args_packvalues(vm, args);
  G(vm)->ac0 = packed;
    if (costk->tail)
    {
      ClosurePtr yclo = closureref(Y->base);
      LambdaPtr ylambda = yclo->lambda;
      ValueT* slot = Y->base + (1 + (ylambda->vars ? ylambda->vars->local.n : 0));
    *slot = packed;
    Y->setpc(PC_RET);
    coresume_run(vm, costk, Y);
    return istail ? CALL_COMPLEX_RESUME_TAIL : CALL_COMPLEX_RESUME_CC;
  }
  *costk->retreg = packed;
  Y->setpc(Y->getpc() - 1);
  coresume_run(vm, costk, Y);
  return istail ? CALL_COMPLEX_RESUME_TAIL : CALL_COMPLEX_RESUME_CC;
}

static CallComplexAct coyield(VM* vm, CallFrame** frm, ValueT* base, ValueTArgs* args, bool istail)
{
  VM* costk = vm;
  Assert(vm, costk->state == CO_OK, "coroutine-yield: internal error, coroutine not running");
  ValueT packed = args_packvalues(vm, args);
  VM* callerstk = costk->callerstk;
  G(vm)->ac0 = *costk->resslot = packed;
  costk->retreg = base;
  costk->tail = istail;
  costk->state = CO_SUSPENDED;
  *frm = callerstk->curfrm;
  return CALL_COMPLEX_YIELD_CC;
}

static CallComplexAct cocallresume(VM* vm, CallFrame** frm, ValueT** procp, int* len, CallAppState* state)
{
  const static char* METHOD = "coroutine-resume";
  ValueT* base = *procp;
  ValueT* coarg = base + 1;
  VM* costk = NULL;
  ValueTArgs args;
  if (state->fromapply)
  {
    AssertVT(vm, ispair(coarg), coarg, "%s: internal error in apply", METHOD);
    ValueT* rest = Scdr(coarg);
    *coarg = Scar(coarg);
    AssertVT(vm, isstack(coarg), coarg, "%s: not a coroutine", METHOD);
    costk = stackref(coarg);
    args_init(&args, NULL, 0, rest);   /* the arg list tail; handled in coresume */
    state->fromapply = false;
  }
  else
  {
    callargs(vm, base, *len, state, &args);
    int n = args_count(vm, &args);
    Assert(vm, n >= 1, "%s: needs at least 1 argument, not %d", METHOD, n);
    coarg = scm_args_next(vm, &args);
    AssertVT(vm, isstack(coarg), coarg, "%s: not a coroutine", METHOD);
    costk = stackref(coarg);
  }
  if (costk->state != CO_SUSPENDED)
  {
    G(vm)->ac0 = *base = Svoidref;
    return state->istail ? CALL_COMPLEX_RESUME_TAIL : CALL_COMPLEX_RESUME_CC;
  }
  return coresume(vm, frm, base, costk, &args, state->istail);
}

static CallComplexAct cocallyield(VM* vm, CallFrame** frm, ValueT** procp, int* len, CallAppState* state)
{
  const static char* METHOD = "coroutine-yield";
  Assert(vm, vm != G(vm)->mainstk(), "%s: yield outside a coroutine", METHOD);
  ValueTArgs args;
  if (state->fromapply)
  {
    ValueT* lst = *procp + 1;
    AssertVT(vm, SCM::listp(lst), lst, "%s: internal error in apply", METHOD);
    *(*procp + 1) = SCM::packvalues(vm, lst);
    args_init(&args, *procp + 1, 1, NULL);
    state->fromapply = false;
  }
  else
    callargs(vm, *procp, *len, state, &args);
  return coyield(vm, frm, *procp, &args, state->istail);
}

static CallComplexAct callcomplexproc(VM* vm, CallFrame** frm, ValueT** procp, int* len, CallAppState* state)
{
  NativeProcObj* nproc = nativeprocref(*procp);
  switch(nproc->complexid) {
  case NATIVE_COMPLEX_APPLY: {
    if (!state->fromapply && !state->argvready)
    {
      /* Validate the trailing argument list once for every stack-slot apply.
         The fast paths below rely on this and never check the tail itself.
         A view-sourced apply (recalled from a previous apply) validates in
         the unified fallback via args_count/applyprefixtail instead. */
      Assert(vm, *len >= 2, "apply: arity mismatch, provide %d need at least 2", *len);
      ValueT* lastarg = *procp + *len;
      AssertVT(vm, SCM::listp(lastarg), lastarg, "apply: contract violation list?");
    }
    if (!state->fromapply && *len >= 2 && isnativeproc(*procp + 1))
    {
      NativeProcObj* target = nativeprocref(*procp + 1);
      int fixedn = target->argnum - 1;
      if (target->argcursor && !target->iscomplex() && *len - 2 >= fixedn)
      {
        ValueT* base = *procp;
        for (int i = 0; i < *len; i++)
          base[i] = base[i+1];
        state->argv.flat = base + 1 + fixedn;
        state->argv.flatn = *len - 2 - fixedn;
        state->argv.tail = base + *len - 1;
        state->argvready = true;
        return CALL_COMPLEX_RECALL;
      }
      if (!target->argcursor && !target->iscomplex())
      {
        /* Bind the native directly from the flat prefix + tail list view;
           no arglist is materialized by shrink/expandarity. */
        ValueT* base = *procp;
        *base = base[1];
        args_init(&state->argv, base + 2, *len - 2, base + *len);
        state->argvready = true;
        return CALL_COMPLEX_RECALL;
      }
      if (target->complexid == NATIVE_COMPLEX_FORCE ||
          target->complexid == NATIVE_COMPLEX_WITH_IN_FILE ||
          target->complexid == NATIVE_COMPLEX_WITH_OUT_FILE ||
          target->complexid == NATIVE_COMPLEX_DYNAMIC_WIND ||
          target->complexid == NATIVE_COMPLEX_CALLCC ||
          target->complexid == NATIVE_COMPLEX_VALUES ||
          target->complexid == NATIVE_COMPLEX_COROUTINE_YIELD ||
          target->complexid == NATIVE_COMPLEX_COROUTINE_RESUME)
      {
        /* These complex handlers consume a flat+tail view via callargs;
           feed it directly so no arglist is materialized. */
        ValueT* base = *procp;
        *base = base[1];
        args_init(&state->argv, base + 2, *len - 2, base + *len);
        state->argvready = true;
        return CALL_COMPLEX_RECALL;
      }
    }
    if (!state->fromapply && *len >= 2 && isclosure(*procp + 1))
    {
      /* Bind the closure directly from the flat prefix + tail list view;
         no arglist is materialized by shrink/expandarity. */
      ValueT* base = *procp;
      *base = base[1];
      args_init(&state->argv, base + 2, *len - 2, base + *len);
      state->argvready = true;
      return CALL_COMPLEX_RECALL;
    }
    if (state->fromapply)
      flatshrinkapplyarity(vm, *procp, *procp+(*len));
    else
    {
      /* Build the target's argument view directly from the apply view.  For
         a tail-sourced view (nested apply) applyprefixtail flattens the
         trailing list so the target sees ordinary flat+tail slots. */
      ValueTArgs v;
      callargs(vm, *procp, *len, state, &v);
      int n = args_count(vm, &v);
      Assert(vm, n >= 2, "apply: arity mismatch, provide %d need at least 2", n);
      int f = v.flatn;
      int t = n - f;
      ValueT target;
      if (f > 0)
        target = v.flat[0];
      else
      {
        Assert(vm, v.tail != NULL && ispair(v.tail), "internal error, apply view empty");
        target = *Scar(v.tail);
      }
      if (isnativeproc(&target) && nativeprocref(&target)->complexid == NATIVE_COMPLEX_VALUES2LIST)
      {
        Error(vm, "%values->list: cannot be applied");
        return CALL_COMPLEX_NONE;
      }
      **procp = target;
      ValueTArgs w;
      if (f > 0)
      {
        if (t == 0)
        {
          Assert(vm, f >= 2, "internal error, apply flat view too short");
          ValueT* lastcell = v.flat + f - 1;
          AssertVT(vm, SCM::listp(lastcell), lastcell, "apply: contract violation list?");
          args_init(&w, v.flat + 1, f - 2, lastcell);
        }
        else
        {
          Assert(vm, v.tail != NULL, "internal error, apply tail missing");
          applyprefixtail(vm, v.tail, t, v.tail);
          args_init(&w, v.flat + 1, f - 1, v.tail);
        }
      }
      else
      {
        Assert(vm, v.tail != NULL && ispair(v.tail), "internal error, apply view empty");
        Assert(vm, t >= 2, "internal error, apply view too short");
        ValueT* rest = Scdr(v.tail);
        applyprefixtail(vm, rest, t - 1, v.tail);
        args_init(&w, v.flat, 0, v.tail);
      }
      state->argv = w;
      state->argvready = true;
      *len = 0;
    }
    return CALL_COMPLEX_RECALL;
  }
  case NATIVE_COMPLEX_CALLCC: {
    checkcallcc(vm, frm, procp, len, state);
    return CALL_COMPLEX_RECALL;
  }
  case NATIVE_COMPLEX_WITH_IN_FILE: {
    withinputfromfile(vm, *frm, *procp, len, state);
    return CALL_COMPLEX_RECALL;
  }
  case NATIVE_COMPLEX_WITH_OUT_FILE: {
    withoutputtofile(vm, *frm, *procp, len, state);
    return CALL_COMPLEX_RECALL;
  }
  case NATIVE_COMPLEX_FORCE: {
    if (callforce(vm, *frm, *procp, len, state))
      return CALL_COMPLEX_RECALL;
    else
      return CALL_COMPLEX_AFTER;
  }
  case NATIVE_COMPLEX_DYNAMIC_WIND: {
    calldynamicwind(vm, *frm, *procp, len, state);
    return CALL_COMPLEX_RECALL;
  }
  case NATIVE_COMPLEX_VALUES: {
    callvalues(vm, *procp, *len, state);
    return CALL_COMPLEX_AFTER;
  }
  case NATIVE_COMPLEX_VALUES2LIST: {
    const static char* METHOD = "%values->list";
    if (state->fromapply)
    {
      Error(vm, "%s: cannot be applied", METHOD);
      return CALL_COMPLEX_NONE;
    }
    Assert(vm, *len == 1, "%s: needs 1 argument, not %d", METHOD, *len);
    ValueT* arg = *procp + 1;
    ValueT out;
    if (isvaluesobj(arg))
      out = valuesobjref(arg)->data;
    else if (isnull(arg))
      out = Snullref;   /* coroutine resume/yield with no values */
    else
      setpair(&out, SCM::list(vm, arg));
    *arg = Svoidref;
    **procp = out;
    return CALL_COMPLEX_AFTER;
  }
  case NATIVE_COMPLEX_COROUTINE_RESUME:
    return cocallresume(vm, frm, procp, len, state);
  case NATIVE_COMPLEX_COROUTINE_YIELD:
    return cocallyield(vm, frm, procp, len, state);
  default:
    Error(vm, "not supported complex native proc %d yet\n", nproc->complexid);
  }
  return CALL_COMPLEX_NONE;
}

enum CallNativeAct {
  CALL_NATIVE_DONE,
  CALL_NATIVE_RECALL,
};

static CallNativeAct callnativeproc(VM* vm, CallFrame* frm, ValueT* proc, int len, CallAppState* state)
{
  NativeProcObj* nproc = nativeprocref(proc);
  ValueTArgs cursor;
  bool usecursor = nproc->argcursor;
  if (state->argvready)
  {
    ValueTArgs view = state->argv;
    state->argvready = false;
    if (usecursor)
      *proc = scmcallcproc(vm, nproc, proc+1, &view);
    else
    {
      bindargs(vm, proc, nproc->argnum, nproc->argrest, Ssstr(nproc->var), &view);
      *proc = scmcallcproc(vm, nproc, proc+1, NULL);
    }
  }
  else if (!usecursor)
  {
    if (!state->fromapply)
    {
      for (int i = 1; i <= len; i++)
        proc[i] = *singlevalue(vm, proc + i, Ssstr(nproc->var));
    }
    ensurearity(vm, proc, len, nproc->argnum, nproc->argrest, Ssstr(nproc->var), state->fromapply);
    *proc = scmcallcproc(vm, nproc, proc+1, NULL);
  }
  else
  {
    if (!state->fromapply)
    {
      for (int i = 1; i <= len; i++)
        proc[i] = *singlevalue(vm, proc + i, Ssstr(nproc->var));
      Assert(vm, len >= nproc->argnum - 1,
             "%s: arity mismatch, provide %d need at least %d",
             Ssstr(nproc->var), len, nproc->argnum - 1);
      cursor.flat = proc + nproc->argnum;
      cursor.flatn = len - (nproc->argnum - 1);
      cursor.tail = NULL;
    }
    else
    {
      expandarity(vm, proc, nproc->argnum, nproc->argrest, Ssstr(nproc->var));
      cursor.flat = NULL;
      cursor.flatn = 0;
      cursor.tail = proc + nproc->argnum;
    }
    *proc = scmcallcproc(vm, nproc, proc+1, &cursor);
  }
  if (state->unwind)
  {
    ValueT* oldbase = frm->base;
    frm->base = proc;
    state->unwind(vm, frm);
    frm->base = oldbase;
  }
  if (state->dywind)
  {
    if (dywindadvance(vm, state->dywind, proc) == DYWIND_STEP_CALL)
      return CALL_NATIVE_RECALL;
    }
  return CALL_NATIVE_DONE;
}

static bool indywindchain(DynamicWindObj* head, DynamicWindObj* dy)
{
  for (DynamicWindObj* d = head; d != NULL; d = d->parent)
    if (d == dy) return true;
  return false;
}

static void unwinddywindchain(VM* vm, DynamicWindObj* stop)
{

  while (vm->dywind != NULL && !indywindchain(stop, vm->dywind))
  {
    DynamicWindObj* dy = vm->dywind;
    int dwstate = dy->state;
    Sgcvar1(vm, after);
    *after = dy->after;
    vm->dywind = dy->parent;
    if (dwstate != DW_BODY)
      continue;
    TRY {
      runthunk(vm, after);
    }
    CATCH(e) {
      Print("\ndynamic-wind: after thunk raised: %s\n", e);
    }
  }
}

static void enterdywindchain(VM* vm, DynamicWindObj* target, DynamicWindObj* current)
{
  if (target == NULL || target == current)
    return;
  enterdywindchain(vm, target->parent, current);
  Sgcvar1(vm, before);
  *before = target->before;
  TRY {
    runthunk(vm, before);
  }
  CATCH(e) {
    Print("\ndynamic-wind: before thunk raised: %s\n", e);
  }
  target->state = DW_BODY;
  vm->dywind = target;
}

static CallAct callproc(VM* vm, CallFrame** frm, ValueT* proc, int len, bool istail, DynamicWindObj* dywind)
{

  CallAppState state;
  state.dywind = dywind;
  state.istail = istail;
 recallapp:
  if (isnativeproc(proc))
  {
    NativeProcObj* nproc = nativeprocref(proc);
    if (nproc->iscomplex())
    {
      CallComplexAct act = callcomplexproc(vm, frm, &proc, &len, &state);
      switch(act) {
      case CALL_COMPLEX_RECALL:
        goto recallapp;
      case CALL_COMPLEX_AFTER:
        goto afternative;
      case CALL_COMPLEX_ENTER:
        return CALLACT_ENTER;
      case CALL_COMPLEX_RESUME_CC:
        return CALLACT_RESUME_CC;
      case CALL_COMPLEX_RESUME_TAIL:
        return CALLACT_RESUME_TAIL;
      case CALL_COMPLEX_YIELD_CC:
        return CALLACT_YIELD_CC;
      case CALL_COMPLEX_TAIL_RETURN:
        return CALLACT_CC_TAILRET;
      default:
        Error(vm, "internal error, after callcomplex %d", act);
      }
    }
    else
    {
      CallNativeAct act = callnativeproc(vm, *frm, proc, len, &state);
      switch(act) {
      case CALL_NATIVE_RECALL:
        goto recallapp;
      case CALL_NATIVE_DONE:
        break;
      default:
        Error(vm, "internal error, unknown callnative state %d", act);
      }
    }
  afternative:
    return istail ? CALLACT_TAILRET : CALLACT_DONE;
  }
  else  if (isclosure(proc))
  {
    *frm = ctorclosurefrm(vm, istail, *frm, proc, len, &state);
    return CALLACT_ENTER;
  }
  else if (iscontinuation(proc))
  {
    Assert(vm, len == 1, "return error in call continuation, len=%d", len);
    ContinuationPtr cont = continuationref(proc);
    unwinddywindchain(vm, cont->dywind);
    if (cont->dystage == DW_BEFORE || cont->dystage == DW_AFTER)
    {
      DynamicWindObj* head = cont->dywind;
      if (head != NULL && !indywindchain(vm->dywind, head))
        Error(vm, "dynamic-wind: illegal to re-enter a completed before/after thunk via continuation");
    }
    enterdywindchain(vm, cont->dywind, vm->dywind);
    CallFrame* top = cowfrm(vm, cont->frm);
    ValueT* rebased = top->base + (cont->base - cont->frm->base);
    *frm = vm->curfrm = top;
    G(vm)->ac0 = *rebased = proc+1;
    return cont->tail ? CALLACT_CC_TAILRET : CALLACT_RESUME_CC;
  }
  else
    ErrorVT(vm, proc, "not a procedure");
  return CALLACT_DONE;
}

enum RtnFrmAct {
  RTN_NONE,
  RTN_ENTER,
  RTN_RESUME,
  RTN_RETURN,
  RTN_DONE,
  RTN_COEND,
};

static RtnFrmAct callrtnfrm(VM* vm, CallFrame** frm, ValueT* base, LambdaPtr lambda)
{

  CallFrame* owner = (*frm)->prev;
  ValueT* retslot = (*frm)->start;
  if (owner != NULL && owner->seg->frozen > 0 &&
      retslot >= owner->base && retslot < owner->top)
  {
    CallFrame* newowner = cowfrm(vm, owner);
    (*frm)->start = newowner->base + (retslot - owner->base);
    (*frm)->prev = newowner;
  }
  if (owner == NULL)
    G(vm)->ac0 = stkvt((1+(lambda->vars?lambda->vars->local.n:0)));
  else
    G(vm)->ac0 = *(*frm)->start = stkvt((1+(lambda->vars?lambda->vars->local.n:0)));
  if ((*frm)->force)
  {
    if ((*frm)->force->cell->state == PROMISE_EAGER)
    {
      G(vm)->ac0 = (*frm)->force->cell->val;
      if (owner != NULL)
        *(*frm)->start = G(vm)->ac0;
      (*frm)->force = NULL;
    }
    else if (ispromise((*frm)->start))
    {
      *frm = recallforce(vm, *frm, (*frm)->start);
      return RTN_ENTER;
    }
    else
    {
      (*frm)->force->cell->val = G(vm)->ac0;
      (*frm)->force->cell->state = PROMISE_EAGER;
      (*frm)->force = NULL;
    }
  }
  DynamicWindObj* dywind = (*frm)->dynwind;
  ValueT* slot = (*frm)->start;
  CallFrame* dead = *frm;
  (*frm)->dynwind = NULL;
  *frm = vm->rtnfrm(*frm);
  if (dywind != NULL)
  {
    if (dywindadvance(vm, dywind, slot) == DYWIND_STEP_CALL)
    {
      CallAct act = callproc(vm, frm, slot, 0, dywind->istail, dywind);
      switch (act) {
      case CALLACT_ENTER:
        return RTN_ENTER;
      case CALLACT_TAILRET:
      case CALLACT_CC_TAILRET:
        return RTN_RETURN;
      case CALLACT_RESUME_CC:
      case CALLACT_DONE:
        break;
      default:
        Error(vm, "internal error, dw thunk call state %d", act);
      }
    }
    if (dywind->istail)
      return RTN_RETURN;
  }
  if (*frm != NULL)
    return RTN_RESUME;
  if (vm->callerstk != NULL && dead == vm->c0)
  {
    vm->state = CO_DEAD;
    *vm->resslot = G(vm)->ac0;
    *frm = vm->callerstk->curfrm;
    return RTN_COEND;
  }
    return RTN_DONE;
}

static void runthunk(VM* vm, ValueT* proc)
{
  ReserveStack _reservestk_(vm);
  if (isnativeproc(proc))
  {
    NativeProcObj* nproc = nativeprocref(proc);
    ValueT dummy;
    scmcallcproc(vm, nproc, &dummy, NULL);
    return;
  }
  ClosurePtr c = closureref(proc);
  int argnum = c->lambda->argnum;
  int arity = c->lambda->top;
  CallFrame* nf = vm->newfrm(NULL, NULL, argnum, arity);
  *nf->base = *proc;
  vm->setvoid(nf->base + argnum + 1, nf->top - 1);
  vm->curfrm = nf;
  nf->setpc(c->lambda->getcodestart());
  vm->execute0(nf);
}

static void unwinddynamichain(VM* vm)
{
  while (vm->dywind != NULL)
  {
    DynamicWindObj* dy = vm->dywind;
    int dwstate = dy->state;
    Sgcvar1(vm, after);
    *after = dy->after;
    vm->dywind = dy->parent;
    if (dwstate != DW_BODY)
      continue;
    TRY {
      runthunk(vm, after);
    }
    CATCH(e) {
      Print("\ndynamic-wind: after thunk raised: %s\n", e);
    }
  }
}

static void teardowndeadframes(VM* vm)
{

  CallFrame** f = &vm->curfrm;
  CallFrame* fr = *f;
  while (fr != NULL)
  {
    *f = fr->prev;
    if (fr->unwind)
    {
      UnWindFrame u = fr->unwind;
      fr->unwind = NULL;
      u(vm, fr);
    }
    fr = *f;
  }
}

static void teardownstack(VM* vm)
{
  teardowndeadframes(vm);
  unwinddynamichain(vm);
}

void VM::execute(CallFrame* frm)
{
  TRY {
    execute0(frm);
  }
  CATCH(err) {
    (void)err;
    teardownstack(this);
    throw;
  }
}

void VM::execute0(CallFrame* frm)
{
  VM* vm = this;
  ValueT* base = frm->base;
  ClosurePtr call = closureref(base);
  LambdaPtr lambda = call->lambda;
  int pc = frm->getpc();
  Instruction i;
  int op = 0, icode;
  if (pc == PC_RET)               /* tail resume：TAILCALLAPP */
    goto retlab;
 loop:
  if (pc < 0)
    return;
  frm->setpc(pc);
  if (vm->debug.mask & (SCM_MASKLINE | SCM_MASKCOUNT))
    SCMDebug::traceexec(vm, frm, pc);
  i = lambda->fetchi(pc);
  //checkgc();
  icode = GET_OP(i);
  switch(icode) {
  case OP_CONSEXT: {
    int A, B, C; getcode_cons2(i, A, B, C);
    setpair(stkvt(A), SCM::cons(this, stkvt(B), stkvt(C)));
    break;
  }
  case OP_CONS: {
    int A; getcode_cons(i, A);
    setpair(stkvt(A), SCM::cons(this, stkvt(A), stkvt(A+1)));
    break;
  }
  case OP_LIST: {
    int A; getcode_list(i, A);
    setpair(stkvt(A), SCM::list(this, stkvt(A)));
    break;
  }
  case OP_LISTK: {
    int A, B; getcode_listk(i, A, B);
    setpair(stkvt(A), SCM::list(this, G(vm)->kconst[B], stkvt(A)));
    break;
  }
  case OP_LIST2VEC: {
    int A; getcode_list2vec(i, A);
    Sgcvar1(this, out);
    SCM::list2vector(this, stkvt(A), out);
    arrayref(out)->setimmutable();
    *stkvt(A) = out;
    break;
  }
  case OP_APPEND0: {
    int A; getcode_append0(i, A);
    SCM::append(this, stkvt(A), Snullref);
    break;
  }
  case OP_APPEND: {
    int A; getcode_append(i, A);
    SCM::append(this, stkvt(A), stkvt(A+1));
    break;
  }
  case OP_APPENDEXT: {
    int A, B, C; getcode_append2(i, A, B, C);
    SCM::append(this, stkvt(B), stkvt(C));
    *stkvt(A) = stkvt(B);
    break;
  }
  case OP_ASSIGN: {
    int target, from;getcode_assign(i, target, from);
    *stkvt(target) = lambda->getk(from);
    break;
  }
  case OP_JUMPLABEL:
    getcode_jmplabel(i, pc);
    goto loop;
  case OP_REFOUT0: {
    int target, from;getcode_refout0(i, target, from);
    ValueT* k = lambda->getk(from);
    SymPtr name = symref(k);
    ValueT val;
    HashTableObj* env = hashtableref(&call->outers[0]);
    Assert(vm, env->get(name, &val), "undefined global var %s", Ssstr(name));
    *stkvt(target) = val;
    break;
  }
  case OP_REFLOCAL: {
    int target, from;getcode_reflocal(i, target, from);
    ValueT* val = stkvt(1 + from);
    SymPtr var = lambda->vars->reflocal(from);
    Assert(this, !isundefined(val), "undefined local variable %s", Ssstr(var));
    *stkvt(target) = val;
    break;
  }
  case OP_REFBVAR: {
    int target, from;getcode_refbvar(i, target, from);
    BoxVar* bv = lambda->vars->refbvar(from - 1);
    BoxObj* box = boxref(&call->outers[from]);
    ValueT* val = &box->val;
    Assert(this, !isundefined(val), "undefined ref var %s", Ssstr(bv->name));
    *stkvt(target) = val;
    break;
  }
  case OP_REFBOX: {
    int target, from;getcode_refbox(i, target, from);
    ValueT* boxvt = stkvt(1 + from);
    BoxObj* box = boxref(boxvt);
    ValueT* val = &box->val;
    *stkvt(target) = val;
    break;
  }
  case OP_DEFOUT0: {
    int target, from;getcode_defout0(i, target, from);
    ValueT* k = lambda->getk(target);
    SymPtr name = symref(k);
    ValueT* val = singlevalue(this, stkvt(from), "define");
    Assert(this, !isundefined(val), "undefined value to define global variable %s", Ssstr(name));
    HashTableObj* env = hashtableref(&call->outers[0]);
    env->set(this, name, val);
    *val = Svoidref;
    break;
  }
  case OP_DEFLOCAL: {
    int target, from;getcode_deflocal(i, target, from);
    ValueT* val = singlevalue(this, stkvt(from), "define");
    Assert(this, !isundefined(val), "undefined value to define local variable");
    *stkvt(target+1) = val;
    break;
  }
  case OP_SETLOCAL: {
    int A, B;getcode_setlocal(i, A, B);
    ValueT* val = singlevalue(this, stkvt(B), "set!");
    SymPtr var = lambda->vars->reflocal(A);
    Assert(this, !isundefined(val), "undefined val for var %s", Ssstr(var));
    *stkvt(A+1) = val;
    break;
  }
  case OP_SETBOX: {
    int A, B;getcode_setbox(i, A, B);
    ValueT* val = singlevalue(this, stkvt(B), "set!");
    ValueT* boxvt = stkvt(1 + A);
    BoxObj* box = boxref(boxvt);
    box->val = *val;
    break;
  }
  case OP_SETBVAR: {
    int A, B;getcode_setbvar(i, A, B);
    BoxVar* bv = lambda->vars->refbvar(A - 1);
    ValueT* val = singlevalue(this, stkvt(B), "set!");
    Assert(this, !isundefined(val), "undefined val for var %s", Ssstr(bv->name));
    boxref(&call->outers[A])->val = *val;
    break;
  }
  case OP_SETOUT0: {
    int target, from;getcode_setout0(i, target, from);
    ValueT* k = lambda->getk(target);
    SymPtr name = symref(k);
    ValueT* val = singlevalue(this, stkvt(from), "set!");
    Assert(this, !isundefined(val), "undefined value to set! global variable %s", Ssstr(name));
    HashTableObj* env = hashtableref(&call->outers[0]);
    ValueT dummy;
    Assert(this, env->get(name, &dummy), "undefined global variable %s", Ssstr(name));
    env->set(this, name, val);
    *val = Svoidref;
    break;
  }
  case OP_IFFALSEJUMP: {
    int A, B;getcode_iffalsejmp(i, A, B);
    ValueT* val = singlevalue(this, stkvt(B), "if");
    if (isfalse(val))
    {
      pc = A;
      goto loop;
    }
    break;
  }
  case OP_LAMBDA: {
    int target, k;getcode_lambda(i, target, k);
    LambdaPtr newlambda = lambda->getl(k);
    int on = newlambda->vars->bvar.n;
    ValueT* tval = stkvt(target);
    ClosurePtr clo = NULL;
    setclosure(tval, clo = G(vm)->newclosure(on + 1));
    clo->lambda = newlambda;
    clo->initouters(this, frm->seg, base, call->outers);
    break;
  }
  case OP_PROMISE: {
    int target;getcode_promise(i, target);
    ValueT* proc = stkvt(target);
    AssertVT(this, isclosure(proc), proc, "internal error, not a closure in delay");
    setpromise(proc, newpromise(this, closureref(proc)));
    break;
  }
  case OP_TAILCALLAPP:
  case OP_CALLAPP: {
    int k, len;GET_OPAB(i, k, len);
    ValueT* proc = stkvt(k);
    CallFrame* before = frm;
    CallAct act = callproc(this, &frm, proc, len, icode == OP_TAILCALLAPP, NULL);
    switch (act) {
    case CALLACT_RESUME_TAIL:
      /* coroutine-resume as a tail call: move the value from the call-site
         proc slot to the frame return slot, then frame-return normally */
      *(base + (1 + (lambda->vars ? lambda->vars->local.n : 0))) = *stkvt(k);
      goto retlab;
    case CALLACT_RESUME_CC:
      base = frm->base;
      call = closureref(base);
      lambda = call->lambda;
      pc = frm->getpc();
      break;
    case CALLACT_YIELD_CC:
      return;
    case CALLACT_CC_TAILRET:
      base = frm->base;
      call = closureref(base);
      lambda = call->lambda;
      goto retlab;
    case CALLACT_ENTER:
      base = frm->base;
      call = closureref(base);
      lambda = call->lambda;
      pc = lambda->getcodestart();
      if (vm->debug.mask & SCM_MASKCALL)
        SCMDebug::dochook(vm, icode == OP_TAILCALLAPP ?
                       SCM_HOOKTAILCALL : SCM_HOOKCALL, -1, frm);
      goto loop;
    case CALLACT_TAILRET:
      goto retlab;
    case CALLACT_DONE:
      if (frm != before)
      {
        base = frm->base;
        call = closureref(base);
        lambda = call->lambda;
      }
      break;
    default:
      Error(this, "internal error, state wrong %d", act);
    }
    break;
  }
  case OP_RETURN:
    goto retlab;
  default:
    Error(this, "unknown execution op %d", icode);
  }
  pcnext();
  goto loop;

retlab: {
    if (vm->debug.mask & SCM_MASKRET)
      SCMDebug::dochook(vm, SCM_HOOKRET, -1, frm);
    RtnFrmAct act = callrtnfrm(this, &frm, base, lambda);
    switch(act) {
    case RTN_DONE:
      pc = -1;
      break;
    case RTN_RESUME:
      base = frm->base;
      call = closureref(base);
      lambda = call->lambda;
      pc = frm->getpc();
      break;
  case RTN_COEND:
    return;
    case RTN_ENTER:
      base = frm->base;
      call = closureref(base);
      lambda = call->lambda;
      pc = lambda->getcodestart();
      goto loop;
    case RTN_RETURN:
      base = frm->base;
      call = closureref(base);
      lambda = call->lambda;
      goto retlab;
    default:
      Error(this, "intern error, return state %d", act);
    }
  pcnext();
  goto loop;
}
}

#define addbuff(b,p,e)                            \
{ size_t t = (size_t)(e);                         \
  memcpy(b + p, &t, sizeof(t)); p += sizeof(t); } \

void GlobalVM::makeseed()
{
  char buff[3 * sizeof(size_t)];
  int h = time(NULL);
  int p = 0;
  addbuff(buff, p, this);
  addbuff(buff, p, &h);
  addbuff(buff, p, &intern);
  Assert(this, p == sizeof(buff), "internal makeseed error");
  seed = SCM::hash(buff, p, h);
  srand(h);
  Debug(Print("vm make seed %d time %d\n", seed, h));
}

void GlobalVM::regNative(const char* name, CProc f, int argn, bool rest,
    bool cursor)
{
  VM* vm = mainstk();
  ValueT symvt;
  SymPtr sym = getintern()->internsym(name, &symvt);
  ValueT* existing = getgenv()->get(&symvt);
  Assert(this, !existing, "key already exists %s", name);
  Sgcvar1(this, cf);
  setnativeproc(cf, Sr5(vm, NativeProcObj, sym, f, argn, rest, cursor));
  getgenv()->set(vm, &symvt, cf);
  DebugReg(Print("register global native proc %s[hash %d]\n", name, sym->hash));
}

void GlobalVM::regComplex(const char* name, int id)
{
  VM* vm = mainstk();
  Assert(this, id >= 0 && id < NATIVE_COMPLEX_MAX, "wrong id of complex proc %d", id);
  ValueT symvt;
  SymPtr sym = getintern()->internsym(name, &symvt);
  ValueT* existing = getgenv()->get(&symvt);
  Assert(this, !existing, "key already exists %s", name);
  Sgcvar1(this, cf);
  setnativeproc(cf, Sr2(this, NativeProcObj, sym, id));
  getgenv()->set(vm, &symvt, cf);
  DebugReg(Print("register global complex native proc %s[hash %d]\n", name, Sshash(sym)));
}

void GlobalVM::regcproc(RegCProc reg)
{
  if (reg.complexid < 0)
    regNative(reg.name, reg.cf, reg.argnum, reg.argrest, reg.argcursor);
  else
    regComplex(reg.name, reg.complexid);
}

static void constvalinit(VM* vm)
{
  ArrayObj::empty.setimmutable();

  BIND_CONST_TO_VT("null", Snullref);
  BIND_CONST_TO_VT("true", Strueref);
  BIND_CONST_TO_VT("#t", Strueref);
  BIND_CONST_TO_VT("false", Sfalseref);
  BIND_CONST_TO_VT("#f", Sfalseref);

  initreserve2(definevt, "define");
  initreserve2(setvt, "set!");
  initreserve2(beginvt, "begin");
  initreserve2(ifvt, "if");
  initreserve2(lambdavt, "lambda");
  initreserve2(syntaxrvt, "syntax-rules");
  initreserve2(syntaxerrvt, "syntax-error");
  initreserve2(defsyntaxvt, "define-syntax");
  initreserve2(ellipsisvt, "...");
  initreserve2(delayvt, "delay");
  initreserve2(quotevt, "quote");
  initreserve2(uquotevt, "unquote");
  initreserve2(uquotesvt, "unquote-splicing");
  initreserve2(qquotevt, "quasiquote");

  G(vm)->kconst[K_NULL] = Snullref;
  G(vm)->kconst[K_UNDEFINED] = Sundefined;
  G(vm)->kconst[K_UNQUOTE] = &G(vm)->uquotevt;
  G(vm)->kconst[K_QQUOTE] = &G(vm)->qquotevt;
  G(vm)->kconst[K_UNQUOTES] = &G(vm)->uquotesvt;
}

/* (eval expr [env]) -- compiles the datum and applies the resulting closure.
   `env` is a hash-table used as the closure's outers[0]; when it has no
   metatable, __index is pointed at the global environment so the standard
   bindings stay visible.  Without `env` the datum is compiled in genv.  Errors
   propagate as they do from any other call. */
static ValueT scm_stub_eval(VM* vm, ValueT* rest)
{
  static const char* METHOD = "eval";
  int n = SCM::length(vm, rest, METHOD);
  Assert(vm, n == 1 || n == 2, "%s: expected 1 or 2 arguments", METHOD);

  /* The closure runs in a fresh frame chain (invokecall builds one from NULL),
     so park the caller's frames and dynamic-wind chain first and let the
     destructor put them back: the running script keeps its current port and
     error context after the call returns. */
  ReserveStack _reservestk_(vm);
  Sgcvar2(vm, expr, fn);
  *expr = *Scar(rest);
  ValueT* env = NULL;
  if (n == 2)
  {
    env = Scar(Scdr(rest));
    AssertArg(vm, ishashtable(env), METHOD, env, "not an environment (hash-table)");
    /* The global table has no metatable of its own to point at, and one that
       points at itself would recurse: a copy of it given as a value is still
       the same table, so compare the tables, not the slots. */
    if (hashtableref(env) != G(vm)->getgenv() && isnull(hashtableref(env)->getmetatable()))
    {
      Sgcvar1(vm, mt);
      sethashtable(mt, Sr1(vm, HashTableObj, vm));
      hashtableref(mt)->set(vm, &G(vm)->indexmeta, G(vm)->getgenvref());
      hashtableref(env)->setmetatable(mt);
    }
  }
  *fn = vm->compile(expr, env);
  return SCM::invokecall(vm, fn, NULL, 0);
}

/* (interaction-environment) -- the global environment table as a value. */
static ValueT scm_stub_interaction_environment(VM* vm)
{
  return *G(vm)->getgenvref();
}

void GlobalVM::init()
{
  VM* vm = mainstk();
  iport = Sr0(this, InputPortObj);
  iport->file = stdin;  // default input = stdin; interactive REPL can rely on it
  OutputPortFileObj* ofile = NULL;
  oport = ofile = Sr0(vm, OutputPortFileObj);
  ofile->file = stderr;
  sethashtable(&registry, Sr1(vm, HashTableObj, vm));  /* GC-root value registry; traced in GlobalVM::fullmark */
  getintern()->init();
  sethashtable(&genv, Sr1(vm, HashTableObj, vm));    /* global environment table */
  const char* indexc = "__index";
  setstr(&indexmeta, strintern(indexc, (int)strlen(indexc)));
  const char* newindexc = "__newindex";
  setstr(&newindexmeta, strintern(newindexc, (int)strlen(newindexc)));
  setstr(&memerrmsg, strintern(MEMERRMSG, (int)strlen(MEMERRMSG)));
  constvalinit(vm);
  SCMBasic::init(vm);
  SCMMath::init(vm);
  SCMPort::init(vm);
  SCMStr::init(vm);
  SCMVector::init(vm);
  SCMTable::init(vm);
  SCMDebug::init(vm);
  regComplex("apply", NATIVE_COMPLEX_APPLY);
  regComplex("call-with-current-continuation", NATIVE_COMPLEX_CALLCC);
  regComplex("call/cc", NATIVE_COMPLEX_CALLCC);
  regComplex("with-input-from-file", NATIVE_COMPLEX_WITH_IN_FILE);
  regComplex("with-output-to-file", NATIVE_COMPLEX_WITH_OUT_FILE);
  regComplex("force", NATIVE_COMPLEX_FORCE);
  regComplex("dynamic-wind", NATIVE_COMPLEX_DYNAMIC_WIND);
  regComplex("values", NATIVE_COMPLEX_VALUES);
  regComplex("%values->list", NATIVE_COMPLEX_VALUES2LIST);
  regComplex("coroutine-resume", NATIVE_COMPLEX_COROUTINE_RESUME);
  regComplex("coroutine-yield", NATIVE_COMPLEX_COROUTINE_YIELD);

  const RegCProc evalprocs[] = {
    RegCProc("eval", scm_stub_eval, true),
    RegCProc("interaction-environment", scm_stub_interaction_environment),
    RegCProc(NULL, -1)
  };
  regcfunc(vm, evalprocs);

  /* Scheme bootstrap code (was init.scm) */
  SCMInit::init(vm);
}

void GlobalVM::getuniquesym(SymPtr sym, ValueT* out)
{
  VM* vm = mainstk();
  Lbuffer buff(vm);
  char temp[32] = {0};
  snprintf(temp, sizeof(temp), "-%d-%d-", rand(), ++uniquen);
  buff.put(Ssstr(sym));
  buff.put(temp);
  buff.put(hygiene_id_post);
  setsym(out, this->ninstrintern(buff.buf, buff.count));
}

GlobalVM::GlobalVM(ScmAlloc a, void* ud):
  frealloc(a), allocud(ud), gc(this), main(this), objGroup(this),
  intern(this), cacheGroup(this),
  uniquen(0), g(this)
{
  frmpool = NULL;
  frmpooln = 0;
  annoscope = NULL;
  ac0 = Sundefined;  /* ac0 is a GC root (traced in fullmark); init before any alloc */
  setnull(&memerrmsg);  /* same reason: traced before init() interns the text */
  iport = NULL;      /* same reason: fullgc traces both before init() fills them */
  oport = NULL;
  setnull(&compiling);  /* same reason: traced before the first compile */
  makeseed();
  randstate = (scm_uint)seed;
  init();
  this->getgc()->setthreshold();
}

void* GlobalVM::shrinkvec(void* ptr, int *psize, int fn, int esize)
{
  int olds = esize * (*psize);
  int news = esize * fn;
  Assert(this, news <= olds, "error when shrink vector");
  void* newptr = this->realloc(ptr, olds, news);
  *psize = fn;
  return newptr;
}

void* GlobalVM::growvec(void *ptr, int *psize, int ne, int esize, int limit, const char* what)
{
  int size = *psize;
  if (ne + 1 <= size)
    return ptr;
  Assert(this, size < limit, "too many %s (limit: %d)", what, limit);
  size *= 2;
  if (ne + 1 >= size)
    size *= 2;
  if (size < MINVEC_SIZE)
    size = MINVEC_SIZE;
  if (size >= limit)
    size = limit;
  Assert(this, ne + 1 <= size, "%s:reach limit need:%d size:%d limit:%d", what, ne, size, limit);
  void *newptr = this->realloc(ptr, (*psize) * esize, size * esize);
  *psize = size;
  return newptr;
}

void* GlobalVM::realloc(void* ptr, size_t osize, size_t nsize)
{
  long debt = getgc()->debt();
  if (nsize == 0)
  {
    frealloc(allocud, ptr, osize, 0);
    getgc()->debt(debt - (long)osize);
    DebugMem(Print("realloc mem(%u) -> %p old(%u) -> %p \n", nsize, (void*)NULL, osize, ptr));
    return NULL;
  }
  void* block = frealloc(allocud, ptr, osize, nsize);
  if (block == NULL)
  {
    getgc()->fullgc();
    block = frealloc(allocud, ptr, osize, nsize);
    if (block == NULL)
      memoryerror();
  }
  if (osize < nsize) memset((byte*)block + osize, 0, nsize - osize);
  getgc()->debt(debt + nsize - osize);
  debt = getgc()->debt();
  DebugMem(Print("realloc mem(%u) -> %p old(%u) -> %p \n", nsize, block, osize, ptr));
  return block;
}

void* GlobalVM::alloc(size_t size)
{
  long debt = getgc()->debt();
  void* block = frealloc(allocud, NULL, 0, size);
  if (block == NULL)
  {
    getgc()->fullgc();
    block = frealloc(allocud, NULL, 0, size);
    if (block == NULL)
      memoryerror();
  }
  memset(block, 0, size);
  getgc()->debt(debt + size);
  debt = getgc()->debt();
  DebugMem(Print("alloc mem(%u) -> %p\n", size, block));
  return block;
}

/* Nothing is allocated here on purpose: the allocator just refused, so
   interning a message or copying the text would fail in turn.  The message
   is the one built in init; parking it in ac0 keeps it alive and makes it
   the value pcall hands back. */
void GlobalVM::memoryerror()
{
  if (isstr(&memerrmsg))
  {
    setstr(&ac0, strref(&memerrmsg));
    throw vtstr(&ac0);
  }
  throw MEMERRMSG;  /* too early: init() has not interned the text yet */
}

StrObj* GlobalVM::newstr(int len, int h)
{
  int size = StrObj::totalsize(len);
  return new (alloc(size)) StrObj(len, h);
}

StrObj* GlobalVM::newstr(char c, int len, int h)
{
  int size = StrObj::totalsize(len);
  return new (alloc(size)) StrObj(c, len, h);
}

StrObj* GlobalVM::newstr(const char* str, int len, int h)
{
  int size = StrObj::totalsize(len);
  return new (alloc(size)) StrObj(str, len, h);
}

NumBigObj* GlobalVM::newnumbig(int len, char sign)
{
  int size = NumBigObj::totalsize(len);
  return (NumBigObj*)getobjgroup()->recobj(new (alloc(size)) NumBigObj(len, sign));
}

StrObj* GlobalVM::newbytevector(int n)
{
  return strintern(n, (char)0);  /* zero-filled; recobj-registered, not interned */
}

ClosurePtr GlobalVM::newclosure(int no)
{
  int size = ClosureObj::totalsize(no);
  return (ClosurePtr)getobjgroup()->recobj(new (alloc(size)) ClosureObj(no));
}

StackSegment* GlobalVM::newsegment(int nslots)
{
  if (nslots < SEGMENT_SLOTS_SIZE)
    nslots = SEGMENT_SLOTS_SIZE;
  int size = StackSegment::totalsize(nslots);
  return (StackSegment*)getobjgroup()->recobj(new (alloc(size)) StackSegment(nslots));
}

CallFrame* GlobalVM::getframe()
{
  CallFrame* f = frmpool;
  if (f == NULL)
    return NULL;
  frmpool = f->poolnext;
  frmpooln--;
  f->reinit();
  return f;
}

void GlobalVM::putframe(CallFrame* f)
{
  if (frmpooln >= MAXFRMPOOL)
    return;
  f->reinit();
  f->poolnext = frmpool;
  frmpool = f;
  frmpooln++;
}

void GlobalVM::flushcaches()
{
  /* Unlink before the cycle marks anything: after swapobjset() the frames
     carry no bit of the new round, so this very cycle frees them.  Leaving
     the list in place would keep them alive one round longer and break the
     "a full collection drops every cache" contract. */
  frmpool = NULL;
  frmpooln = 0;
}

StrObj* GlobalVM::strintern(const char* str, ValueT* out)
{
  StrObj* sym = strintern(str);
  setsym(out, sym);
  return sym;
}

StrObj* GlobalVM::strintern(const char* str)
{
  return strintern(str, strlen(str));
}

StrObj* GlobalVM::ninstrintern(const char* str, int len)
{
  return (StrObj*)getobjgroup()->recobj(newstr(str, len, -1));
}

StrObj* GlobalVM::errvalue(const char* err)
{
  if (err != NULL && isstr(&memerrmsg) && err == vtstr(&memerrmsg))
    return strref(&memerrmsg);
  return ninstrintern(err ? err : "", err ? (int)strlen(err) : 0);
}

StrObj* GlobalVM::strintern(const char* str, int len)
{
  if (len <= MAXSHORTLEN)
    return getintern()->intern(str, len);
  else
    return ninstrintern(str, len);
}

StrObj* GlobalVM::strintern(int len)
{
  return (StrObj*)getobjgroup()->recobj(newstr(len, -1));
}

StrObj* GlobalVM::strintern(int len, char c)
{
  return (StrObj*)getobjgroup()->recobj(newstr(c, len, -1));
}

const char* GlobalVM::gettopsource()
{
  LambdaPtr lambda = gettoplambda();
  if (lambda == NULL || lambda->source == NULL)
    return "<unknown source>";
  return lambda->source->str;
}

LambdaPtr GlobalVM::gettoplambda()
{
  VM* vm = mainstk();
  CallFrame* frm  = vm->curfrm;
  if (frm == NULL)  // compile/lex error, no frame is pushed yet
    return istype(&compiling, VT_REF_LAMBDA) ? lambdaref(&compiling) : NULL;
  ValueT* base = frm->base;
  ValueT* basevt = stkvt(0);
  if (!isclosure(basevt))
    return NULL;
  return closureref(basevt)->lambda;
}

bool GlobalVM::dolex(Lexer* lex, StrPtr source)
{
  VM* vm = mainstk();
  ReserveStack _reservestk_(vm);
  AnnoScope _annoscope_(vm);
  Sgcvar2(vm, expr, lambdavt);
  LambdaPtr lambda = NULL;
  setlambda(lambdavt, lambda = Sr0(vm, LambdaObj));
  lambda->source = source;
  setundefined(expr);
  lex->readOne(expr);
  if (!isundefined(expr))
  {
    lambda->defline = annotateline(expr);

#ifdef DebugVT
    Print("\n");
    printvalue0(expr, true);
    Print("\n");
#endif

    CompilingGuard _compiling_(g, lambdavt);
    SCompiler compiler(vm, lambda, NULL, getgenv());
    compiler.prevline = lambda->defline;
    compiler.compile(1, expr, Sreturn, true);

#ifdef DebugCCode
    Print("<--Compiled Code-->\n");
    printccode(lambda);
    Print("<--Compiled Code End-->\n");
#endif

    ac0 = Sundefined;
    CallFrame* frm = vm->curfrm;
    frm = vm->newfrm(frm, frm != NULL ? frm->top : NULL, 0, lambda->top);
    ClosurePtr closure = newclosure(1);  // 1 = env table only, 0 outers
    setclosure(frm->base, closure);
    closure->lambda = lambda;
    closure->outers[0] = genv;  // top-level closure inherits global env
    vm->setvoid(frm->base+1, frm->top-1);
    frm->setpc(lambda->getcodestart());
    vm->execute(frm);

#ifdef DebugVT
    if (!isvoid(&ac0) && !isundefined(&ac0))
    {
      printvalue0(&ac0, true);
      Print("\n");
    }
#endif

    return true;
  }
  return false;
}

void GlobalVM::loadfile(const char* fname)
{
  VM* vm = mainstk();
  ReaderF reader(fname);
  Lexer lex(vm, &reader);
  lex.setsource(fname);
  Sgcvar1(vm, source);
  setstr(source, strintern(fname));
  bool flag = false;
  do {
    flag = dolex(&lex, strref(source));
  } while(flag);
  this->getgc()->fullgc();
}

ValueT GlobalVM::evalstr(const char* str)
{
  VM* vm = mainstk();
  ReaderS reader(str);
  Lexer lex(vm, &reader);
  lex.setsource(str);
  Sgcvar1(vm, source);
  setstr(source, strintern(str));
  bool flag = false;
  do {
    flag = dolex(&lex, strref(source));
  } while(flag);
  this->getgc()->fullgc();
  return this->ac0;
}

ValueT GlobalVM::call(const char* name, ValueT** argv, int argc)
{
  VM* vm = mainstk();
  ReserveStack _reservestk_(vm);
  ValueT symvt;
  SymPtr sym = strintern(name, &symvt);
  ValueT* proc = getgenv()->get(&symvt);
  Assert(vm, proc, "undefined global var %s", name);
  Assert(vm, !iscontinuation(proc), "call: continuation %s not supported", name);
  return SCM::invokecall(vm, proc, argv, argc);
}

bool GlobalVM::pcall(ValueT* fn, ValueT** argv, int argc, ValueT* out)
{
  VM* vm = mainstk();
  ReserveStack _reservestk_(vm);
  TRY {
    Sgcvar1(vm, proc);
    *proc = *fn;
    Assert(vm, isclosure(proc) || isnativeproc(proc), "pcall: not a procedure");
    Assert(vm, !iscontinuation(proc), "pcall: continuation not supported");
    *out = SCM::invokecall(vm, proc, argv, argc);
    return true;
  }
  CATCH(err) {
    setstr(out, G(vm)->errvalue(err));
    return false;
  }
}

void GlobalVM::dorepl()
{
  VM* vm = mainstk();
  ReaderI reader(vm);
  Sgcvar1(vm, source);
  setstr(source, strintern("=stdin"));
 loop:
  TRY
  {
    Lexer lex(vm, &reader);
    lex.setsource("=stdin");
    reader.lexer = &lex;
    dolex(&lex, strref(source));
    fflush(stderr);
  }
  CATCH(err)
  {
    Print("\n%s\n", err);
    this->getgc()->fullgc();
  }
  goto loop;
}

void VM::printvalue(ValueT* val)
{
  switch (vttype(val)) {
  case VT_REF_PAIR:
  case VT_REF_ARRAY:
    G(this)->oport->writechar('\'');
    break;
  }
  printvalue0(G(this)->oport, val);
}

static bool checkpairform(VM* vm, bool strip, ValueT* val, ValueT* form, ValueT* out, const char* what)
{
  ValueT* carvt = Scar(val);
  if (iskeyword(carvt, form))
  {
    ValueT* cdrvt = Scdr(val);
    AssertVT(vm, ispair(cdrvt) && isnull(Scdr(cdrvt)), val, "%s, bad syntax", what);
    *out = Scar(cdrvt);
    return true;
  }
  else if (strip && isannotate(carvt))
  {
    carvt = annotatevt(carvt);
    if (iskeyword(carvt, form))
    {
      ValueT* cdrvt = Scdr(val);
      AssertVT(vm, isannotate(cdrvt), val, "%s, bad syntax", what);
      cdrvt = annotatevt(cdrvt);
      AssertVT(vm, ispair(cdrvt) && isnull(Scdr(cdrvt)), val, "%s, bad syntax", what);
      *out = Scar(cdrvt);
      return true;
    }
  }
  return false;
}

void VM::printvalue0(ValueT* val) { printvalue0(G(this)->oport, val); }
void VM::printvalue0(ValueT* val, bool strip) { printvalue0(G(this)->oport, val, strip); }

void VM::printvalue0(OutputPortObj* oport, ValueT* val, bool stripanno)
{
  switch(vttype(val)) {
  case VT_REF_STR: {
    StrPtr strp = strref(val);
    const char* s = Ssstr(strp);
    oport->writechar('"');
    for (int i = 0; i < Sslen(strp); i++)
    {
      char c = strp->str[i];
      switch (c)
      {
      case '"':
        oport->writestr("\\\"");
        break;
      case '\\':
        oport->writestr("\\\\");
        break;
      case '\a':
        oport->writestr("\\a");
        break;
      case '\b':
        oport->writestr("\\b");
        break;
      case '\f':
        oport->writestr("\\f");
        break;
      case '\n':
        oport->writestr("\\n");
        break;
      case '\r':
        oport->writestr("\\r");
        break;
      case '\t':
        oport->writestr("\\t");
        break;
      case '\v':
        oport->writestr("\\v");
        break;
      default:
        if (isprint(c)) oport->writechar(c);
        else
        {
          char buf[5] = {0};
          snprintf(buf, sizeof(buf), "\\%03d", c);
          oport->writestr(buf);
        }
        break;
      }
    }
    oport->writechar('"');
    break;
  }
  case VT_CHAR:{
    char c = vtchar(val);
    switch(c) {
    case '\n':
      oport->writestr("#\\newline");
      break;
    case '\r':
      oport->writestr("#\\return");
      break;
    case ' ':
      oport->writestr("#\\space");
      break;
    case '\t':
      oport->writestr("#\\tab");
      break;
    case '\a':
      oport->writestr("#\\alarm");
      break;
    case '\b':
      oport->writestr("#\\backspace");
      break;
    case 127:
      oport->writestr("#\\delete");
      break;
    case 27:
      oport->writestr("#\\escape");
      break;
    case 0:
      oport->writestr("#\\null");
      break;
    default: {
      char buf[8] = {0};
      snprintf(buf, sizeof(buf), "#\\%c", c);
      oport->writestr(buf);
      break;
    }
    }
    break;
  }
  case VT_NUM_INTEGER: {
    char buf[64] = {0};
    snprintf(buf, sizeof(buf), scm_int_fmt, numi(val));
    oport->writestr(buf);
    break;
  }
  case VT_NUM_REAL: {
    char buf[64] = {0};
    snprintf(buf, sizeof(buf), "%f", numreal(val));
    oport->writestr(buf);
    break;
  }
  case VT_REF_NUM_RATIO: {
    scm_int nu = numrationu(val);
    scm_int de = numratiode(val);
    char buf[64] = {0};
    snprintf(buf, sizeof(buf), scm_int_fmt, nu);
    oport->writestr(buf);
    oport->writechar('/');
    int i = snprintf(buf, sizeof(buf), scm_int_fmt, de);
    oport->writestr(buf, i);
    break;
  }
  case VT_REF_NUM_COMPLEX: {
    char buf[64] = {0};
    snprintf(buf, sizeof(buf), "%f", numcomplexreal(val));
    oport->writestr(buf);
    scm_float imag = numcompleximag(val);
    if (imag > 0)
      oport->writechar('+');
    char buf2[64] = {0};
    snprintf(buf2, sizeof(buf2), "%fi", imag);
    oport->writestr(buf2);
    break;
  }
  case VT_REF_NUM_BIG: {
    NumBigObj* b = numbigref(val);
    Lbuffer tmp(this);
    b->tostr(this, &tmp);
    oport->writestr(tmp.buf, tmp.count);
    //for (int i = 0; i < tmp.count; i++)
    //  fprintf(f, "%c", tmp.buf[i]);
    break;
  }
  case VT_LIGHTUSERDATA: {
    char buf[40] = {0};
    snprintf(buf, sizeof(buf), "#<lightuserdata %p>", lightuserdataptr(val));
    oport->writestr(buf);
    break;
  }
  case VT_REF_USERDATA: {
    char buf[96] = {0};
    UserDataObj* ud = userdataref(val);
    const char* name = NULL;
    if (ishashtable(&ud->metatable))
    {
      ValueT namekey;
      setstr(&namekey, this->strintern("__name", 6));
      ValueT* slot = hashtableref(&ud->metatable)->get(&namekey);
      if (slot && isstr(slot)) name = strref(slot)->str;
    }
    if (name)
      snprintf(buf, sizeof(buf), "#<%s %p>", name, ud->ptr);
    else
      snprintf(buf, sizeof(buf), "#<userdata %p>", ud->ptr);
    oport->writestr(buf);
    break;
  }
  case VT_UNDEFINED:
    oport->writestr("<undefined>");
    break;
  case VT_VOID:
    oport->writestr("<void>");
    break;
  case VT_EOF:
    oport->writestr("<eof>");
    break;
  case VT_NULL:
    oport->writestr("()");
    break;
  case VT_TRUE:
    oport->writestr("#t");
    break;
  case VT_FALSE:
    oport->writestr("#f");
    break;
  case VT_REF_NATIVE:
    oport->writestr("#<procedure:");
    oport->writestr(Ssstr(nativeprocref(val)->var));
    oport->writechar('>');
    break;
  case VT_REF_CONTINUATION: {
    oport->writestr("#<procedure:cont>");
    break;
  }
  case VT_REF_STACK:
    oport->writestr("#<coroutine>");
    break;
  case VT_REF_CLOSURE:{
    //ClosurePtr cptr = closureref(val);
    oport->writestr("#<procedure>");
    break;
  }
  case VT_REF_PROMISE:{
    PromiseObj* ptr = promiseref(val);
    oport->writestr("#<promise:");
    if (ptr->cell->state == PROMISE_EAGER)
      oport->writestr("eager");
    else
      oport->writestr("done");
    oport->writechar('>');
    break;
  }
  case VT_REF_HYGIENE_SYM:
    oport->writestr(Ssstr(hygienesymref(val)->sym));
    oport->writechar('|');
    break;
  case VT_REF_SYM:
    oport->writestr(Ssstr(symref(val)));
    break;
  case VT_REF_PAIR: {
    ValueT out;
    if (checkpairform(this, stripanno, val, &G(this)->quotevt, &out, "quote"))
    {
      oport->writechar('\'');
      printvalue0(oport, &out, stripanno);
    }
    else if (checkpairform(this, stripanno, val, &G(this)->qquotevt, &out, "quasiquote"))
    {
      oport->writechar('`');
      printvalue0(oport, &out, stripanno);
    }
    else if (checkpairform(this, stripanno, val, &G(this)->uquotevt, &out, "unquote"))
    {
      oport->writechar(',');
      printvalue0(oport, &out, stripanno);
    }
    else if (checkpairform(this, stripanno, val, &G(this)->uquotesvt, &out, "unquote-splicing"))
    {
      oport->writestr(",@");
      printvalue0(oport, &out, stripanno);
    }
    else
    {
      ValueT* tortoise = val, * hare = val;
      oport->writechar('(');
      do {
        printvalue0(oport, Scar(hare), stripanno);
        hare = Scdr(hare);
        if (stripanno && isannotate(hare)) hare = annotatevt(hare);
        if (!ispair(hare)) break;
        oport->writechar(' ');
        printvalue0(oport, Scar(hare), stripanno);
        hare = Scdr(hare);
        if (stripanno && isannotate(hare)) hare = annotatevt(hare);
        if (!ispair(hare)) break;
        oport->writechar(' ');
        tortoise = Scdr(tortoise);
        if (stripanno && isannotate(tortoise)) tortoise = annotatevt(tortoise);
      } while (tortoise != hare);
      if (tortoise == hare)
        Serror("cycle list");
      if (!isnull(hare))
      {
        oport->writestr(" . ");
        printvalue0(oport, hare, stripanno);
      }
      oport->writechar(')');
    }
    break;
  }
  case VT_REF_ARRAY:{
    oport->writestr("#(");
    ArrayObj* arr = arrayref(val);
    int count = arr->array.n;
    for(int i = 0; i < count; i++)
    {
      printvalue0(oport, arr->get(i), stripanno);
      if (i == count - 1) break;
      oport->writechar(' ');
    }
    oport->writechar(')');
    break;
  }
  case VT_REF_ANNOTATION: {
    AnnotationObj* anno = annotateref(val);
    if (stripanno)
      printvalue0(oport, &anno->vt, true);
    else
    {
      oport->writestr("(annotation line:");
      char buf[64] = {0};
      snprintf(buf, sizeof(buf), "%d,", anno->line);
      oport->writestr(buf);
      printvalue0(oport, &anno->vt);
      oport->writechar(')');
    }
    break;
  }
  case VT_REF_SYNTAX:
  case VT_REF_SYNTAX_RULES:
    oport->writestr("#<syntax-procedure>");
    break;
  case VT_REF_IPORT: {
    InputPortObj* iport = iportref(val);
    if (iport->fname)
    {
      oport->writestr("#<input-port:");
      oport->writestr(Ssstr(iport->fname));
      oport->writechar('>');
    }
    else
      oport->writestr("#<input-port>");
    break;
  }
  case VT_REF_OPORT:
    oport->writestr("#<output-port>");
    break;
  case VT_REF_BOX:
    oport->writestr("#<box>");
    break;
  case VT_REF_HASH:
    oport->writestr("#<hash-table>");
    break;
  case VT_REF_BYTEVECTOR: {
    oport->writestr("#u8(");
    StrObj* bv = bytevectorref(val);
    for (int i = 0; i < bv->len; i++)
    {
      char buf[16] = {0};
      snprintf(buf, sizeof(buf), "%u", (unsigned)(unsigned char)bv->str[i]);
      oport->writestr(buf);
      if (i != bv->len - 1)
        oport->writechar(' ');
    }
    oport->writechar(')');
    break;
  }
  case VT_REF_VALUESOBJ: {
    ValuesObj* obj = valuesobjref(val);
    oport->writestr("#<values");
    PAIR_FOR(p, &obj->data)
    {
      oport->writechar(' ');
      printvalue0(oport, Scar(p), stripanno);
    }
    oport->writechar('>');
    break;
  }
  default:
    Error(this, "printvalue unknown type %d", vttype(val));
  }
}

int LambdaObj::addk(VM* vm, ValueT* v)
{
  VEC_FOR(i, &ks)
    if (SCM::equalp(v, ks.getptr(i)))
      return i;
  vec_add2(ValueT, vm, ks, v);
  return ks.n-1;
}

int LambdaObj::addl(VM* vm, LambdaPtr l)
{
  vec_add1(LambdaPtr, vm, ksl, l);
  return ksl.n-1;
}

void LambdaObj::saveline(VM* vm, int pc, int line, int preline)
{
  int diff = line - preline;
  if (pc >= sizelines)
    lines = (byte*)vm->growvec(lines, &sizelines, pc, sizeof(byte), INT_MAX, "opcodes lines");
  if (abs(diff) >= MLINEDIFF)
  {
    AbsLine al;
    al.pc = pc;
    al.line = line;
    vec_add2(AbsLine, vm, abslines, al);
    diff = ABSLINE;
  }
  lines[pc] = diff;
}

int LambdaObj::getline(int pc)
{
  if (pc < 0 || lines == NULL || pc >= sizelines)
    return defline;
  int line = defline;
  int absi = 0;               /* index into abslines, advances as pc grows */
  for (int i = 0; i <= pc; i++)
  {
    byte d = lines[i];
    if ((signed char)d == ABSLINE)
    {
      /* delta overflows a byte: use the absolute anchor for this pc */
      while (absi < abslines.n && abslines.get(absi).pc < i)
        absi++;
      if (absi < abslines.n && abslines.get(absi).pc == i)
        line = abslines.get(absi).line;
    }
    else
      line += (signed char)d; /* delta-encoded: accumulate */
  }
  return line;
}

int LambdaObj::pushcode(VM* vm, Instruction i)
{
  vec_add1(Instruction, vm, code, i);
  return code.n-1;
}

void LambdaObj::visit(VM* vm)
{
  VEC_FOR(i, &ksl) Check(ksl.get(i));
  VEC_FOR(i, &ks) Check(ks.getptr(i));
  if (vars) Check(vars);   /* vars is itself a GC object: mark it, then visit */
  Check(source);
}

void LambdaObj::shrink(VM* vm)
{
  vec_shrink(LambdaPtr, vm, &ksl);
  vec_shrink(ValueT, vm, &ks);
  vec_shrink(Instruction, vm, &code);
  if (vars) vars->shrink(vm);
  if (lines) lines = (byte*)vm->shrinkvec(lines, &sizelines, code.n, sizeof(byte));
  vec_shrink(AbsLine, vm, &abslines);
}


void LambdaObj::finz(VM* vm)
{
  int coden = code.n;
  vec_finz(LambdaPtr, vm, &ksl);
  vec_finz(ValueT, vm, &ks);
  vec_finz(Instruction, vm, &code);
  /* vars is a separately registered GC object: the sweep frees it on its
     own.  Freeing it here too would double free (and leave a dangling
     entry in the object list). */
  if (lines)
  {
    vm->free(lines, coden * sizeof(byte));
    lines = NULL;
  }
  vec_finz(AbsLine, vm, &abslines);
  RefObject::finz(vm);
}

void LambdaObj::patchinstruction(VM* vm)
{
  for (int pc = 0; pc < code.n; pc++)
  {
    Instruction i = code.get(pc);
    byte op = GET_OP(i);
    switch (op)
    {
    case OP_REFLOCAL: {
      int target, from; getcode_reflocal(i, target, from);
      if (vars->local.get(from).capture || vars->local.get(from).assigned)
        code.set(pc, code_refbox(target, from));
      break;
    }
    case OP_DEFLOCAL: {
      int target, from; getcode_deflocal(i, target, from);
      if (vars->local.get(target).capture || vars->local.get(target).assigned)
        code.set(pc, code_setbox(target, from));
      break;
    }
    case OP_SETLOCAL: {
      int target, from; getcode_setlocal(i, target, from);
      if (vars->local.get(target).capture || vars->local.get(target).assigned)
        code.set(pc, code_setbox(target, from));
      break;
    }
    default:
      break;
    }
  }
}

void LambdaVarsObj::visit(VM* vm)
{
  VEC_FOR(i, &local) local.getptr(i)->visit(vm);
  VEC_FOR(i, &syntax) Check(syntax.get(i));
  VEC_FOR(i, &bvar) bvar.getptr(i)->visit(vm);
}

void LambdaVarsObj::shrink(VM* vm)
{
  vec_shrink(LocalVar, vm, &local);
  vec_shrink(BoxVar, vm, &bvar);
  vec_shrink(SyntaxPtr, vm, &syntax);
}

void LambdaVarsObj::finz(VM* vm)
{
  vec_finz(LocalVar, vm, &local);
  vec_finz(BoxVar, vm, &bvar);
  vec_finz(SyntaxPtr, vm, &syntax);
  RefObject::finz(vm);
}

int LambdaVarsObj::addbvar(VM* vm, SymPtr sym, int idx, bool islocal)
{
  vec_ensure(BoxVar, vm, &bvar, vec_fill2(BoxVar()));
  BoxVar* bv = bvar.getptr(bvar.n++);
  bv->name = sym;
  bv->idx = idx;
  bv->islocal = islocal;
  return bvar.n;  // 1-based, index 0 reserved for env table
}

int LambdaVarsObj::lookbvar(SymPtr sym)
{
  VEC_FOR(i, &bvar)
    if (bvar.get(i).name == sym)
      return i + 1;  // 1-based
  return -1;
}

void LambdaVarsObj::addsyntax(VM* vm, SyntaxPtr syn)
{
  vec_ensure(SyntaxPtr, vm, &syntax, vec_fill1(NULL));
  syntax.set(syntax.n++, syn);
}

int LambdaVarsObj::looklocal(SymPtr sym)
{
  VEC_FOR(i, &local)
    if (local.get(i).sym == sym)
      return i;
  return -1;
}

int LambdaVarsObj::addlocal(VM* vm, SymPtr sym)
{
  vec_add2(LocalVar, vm, local, LocalVar(sym, false));
  return local.n - 1;
}

int LambdaVarsObj::looksyntax(SymPtr sym, SyntaxPtr* sp)
{
  VEC_FOR(i, &syntax)
  {
    SyntaxPtr syn = syntax.get(i);
    if (syn->name == sym)
    {
      *sp = syn;
      return i;
    }
  }
  return -1;
}

class UnreadGuard {
public:
  Lexer* lex;
  UnreadGuard(Lexer* l): lex(l) {}
  ~UnreadGuard() { if (lex) lex->unread(); }
};

void InputPortObj::read(VM* vm, ValueT* vt)
{
  *vt = Seofref;
  ReaderPort rp(this);
  Lexer lex(vm, &rp);
  lex.anno = false;
  UnreadGuard guard(&lex);
  lex.readOne(vt);
}

void InputPortObj::finz(VM* vm)
{
  close();
  RefObject::finz(vm);
}

int OutputPortFileObj::write(VM* vm, ValueT* vt)
{
  if (!file) return -1;
  vm->printvalue0(this, vt, false);
  return 0;
}

int OutputPortStrObj::write(VM* vm, ValueT* vt)
{
  if (closed) return -1;
  vm->printvalue0(this, vt, false);
  return 0;
}

void ClosureObj::visit(VM* vm)
{
  Check(lambda);
  for (int i = 0; i < n ; i++) {
    Check(outers[i]);
  }
}

void ClosureObj::initouters(VM* vm, StackSegment* seg, ValueT* base, ValueT* encbox)
{
  outers[0] = encbox[0];  // inherit env table from parent closure
  LambdaVarsObj* vars = lambda->vars;
  for (int i = 0; i < vars->bvar.n; i++)
  {
    BoxVar* bv = vars->refbvar(i);
    if (bv->islocal)
      setbox(&outers[i+1], boxref(base + 1 + bv->idx));
    else
      outers[i+1] = encbox[bv->idx];
  }
}

void PromiseCellObj::visit(VM* vm)
{
  switch (state) {
  case PROMISE_LAZY:
    Check(clo);
    break;
  case PROMISE_EAGER:
    Check(val);
    break;
  default:
    Assert(vm, isundefined(&val), "internal error, promise's cell not null");
    break;
  }
}

void ContinuationObj::detach(VM* vm)
{
  for (CallFrame* s = frm; s != NULL; s = s->prev)
  {
    if (s->seg != NULL)
      s->seg->frozen--;
  }
}

void ContinuationObj::finz(VM* vm)
{
  RefObject::finz(vm);
}

ContinuationObj::ContinuationObj(CallFrame* s, ValueT* b, bool istail)
  :frm(s), base(b), dywind(NULL), dystage(0), tail(istail)
{
  for (s = frm; s != NULL; s = s->prev)
    s->seg->frozen++;
}

int ReaderI::fillbuff(int initn)
{
  if (lexer->aheadToken == TOKEN_UNKNOWN)
    prompt('>');
  else
    prompt(0);
  buff.reset();
  n = 0;
  int c;
  while ((c = getc(stdin)) != EOF && c != '\n')
    buff.put(c);
  if (c == '\n') buff.put(c);
  if (buff.count > 0)  return (n=initn, buff.buf[0]);
  return -1;
}

const int Lbuffer::INIT_LEN = 128;
Lbuffer::Lbuffer(VM* v):vm(v)
{
  size = INIT_LEN;
  count = 0;
  buf = (char*)vm->alloc(INIT_LEN);
  Assert(vm, buf, "out of memory alloc fail, %d", size);
}

void Lbuffer::close()
{
  if (buf)
  {
    vm->free(buf, size);
    buf = NULL;
    size = 0;
    count =0;
  }
}

Lbuffer::~Lbuffer()
{
  close();
}

void Lbuffer::put(char c)
{
  if (count + 2 >= size)
  {
    int ns = size * 2;
    buf = (char*)vm->realloc(buf, size, ns);
    Assert(vm, buf, "out of memory realloc fail, old:%d, new:%d", size, ns);
    size = ns;
  }
  buf[count++] = c;
  buf[count] = 0;
}

void Lexer::plusline()
{
  lexassert(this, ++linenum < INT_MAX, linenum, "too many lines");
  int old = curchar;
  nextc();
  // \n\r or \r\n
  // not \n\n
  if ((curchar == '\n' || curchar == '\r') && curchar != old)
    nextc();
}

int Lexer::dLex()
{
  int token = TOKEN_UNKNOWN;
 loop:
  switch(curchar) {
  case READ_END:
    return TOKEN_END;
  case '\n': case '\r':
    plusline();
    goto loop;
  case ' ': case '\f': case '\t': case '\v':
    nextc();
    goto loop;
  case ';':
    do {
      nextc();
    } while(curchar != READ_END && curchar != '\n' && curchar != '\r');
    goto loop;
  case '\'':
		token = TOKEN_QUOTE;
    nextc();
    break;
  case '`':
		token = TOKEN_QUASIQUOTE;
    nextc();
		break;
  case ',':{
    token = TOKEN_UNQUOTE;
    nextc();
    if (curchar != READ_END && curchar == '@')
    {
      token = TOKEN_UNQUOTE_SPLICING;
      nextc();
    }
    break;
  }
  case '"':
    token = readString();
    break;
  case '(':
		token = TOKEN_LEFT_PAREN;
    startline = linenum;
    nextc();
    break;
	case ')':
		token = TOKEN_RIGHT_PAREN;
    nextc();
    break;
  case '[':
  case ']':
  case '{':
  case '}':
		lexerror(this, startline, "unexpected char near %c", curchar);
    return TOKEN_UNKNOWN;
  case '.': {
    nextc();
    if (curchar != READ_END)
    {
      switch(curchar) {
      case ')':
      case '(':
      case '[':
      case ']':
      case '{':
      case '}':
        lexerror(this, linenum, "unexpected char near %c", curchar);
        token = TOKEN_UNKNOWN;
        break;
      case CASE_BLANK:
        token = TOKEN_DOT;
        break;
      case CASE_09DIGIT:
        token = readNum('.');
        break;
      default:
        token = readSymbol('.');
        break;
      }
    }
    break;
  }
  case '+':case '-': {
    startline = linenum;
    int oldc = curchar;
    nextc();
    if (curchar != READ_END)
    {
      switch(curchar) {
      case CASE_BLANK:
      case ')':
      case ';':
        buff.reset();buff.put(oldc);
        token = TOKEN_SYMBOL;
        break;
      default:
        token = readNum(oldc);
        break;
      }
    }
    else
    {
      lexerror(this, startline, "unexpected end");
      token = TOKEN_UNKNOWN;
    }
    break;
  }
  case CASE_09DIGIT:
    token = readNum();
    break;
  case '#':{
    startline = linenum;
    nextc();
    if (curchar != READ_END)
    {
      switch(curchar) {
      case '\\':
        token = readChar();
        break;
      case '(':
        token = TOKEN_VECTOR;
        nextc();
        break;
      case 't':
      case 'f':
        token = readBool();
        break;
      case 'b':case 'B':case 'o':case 'O':
      case 'd':case 'D':case 'x':case 'X':
      case 'i':case 'I':case 'e':case 'E':
        token = readNum('#');
        break;
      default:
        lexerror(this, startline, "unexpected char near %c", curchar);
        return TOKEN_UNKNOWN;
      }
    }
    break;
  }
  default:{
    char c = curchar;
    nextc();
    token = readSymbol(c);
    break;
  }
  }
  return token;
}

int Lexer::readChar()
{
  startline = linenum;
  nextc();
  if (curchar == READ_END)
    return TOKEN_UNKNOWN;
  buff.reset();
  buff.put(curchar);
  nextc();
 loop:
  if (curchar != READ_END)
  {
    switch(curchar){
    case CASE_BLANK:
    case ')':
    case ';':
      break;
		default:
      buff.put(curchar);
      nextc();
      goto loop;
		}
	}
  if (buff.count == 1)
    readC = buff.buf[0];
  else
  {
    if (SCM::strcaseeql(buff.buf, buff.count, "newline"))
      readC = '\n';
    else if (SCM::strcaseeql(buff.buf, buff.count, "return"))
      readC = '\r';
    else if (SCM::strcaseeql(buff.buf, buff.count, "space"))
      readC = ' ';
    else if (SCM::strcaseeql(buff.buf, buff.count, "tab"))
      readC = '\t';
    else if (SCM::strcaseeql(buff.buf, buff.count, "alarm"))
      readC = '\a';
    else if (SCM::strcaseeql(buff.buf, buff.count, "backspace"))
      readC = '\b';
    else if (SCM::strcaseeql(buff.buf, buff.count, "delete"))
      readC = 127;
    else if (SCM::strcaseeql(buff.buf, buff.count, "escape"))
      readC = 27;
    else if (SCM::strcaseeql(buff.buf, buff.count, "null"))
      readC = 0;
    else if (SCM::strcaseeql(buff.buf, buff.count, "nul"))
      readC = 0;
    else
      return TOKEN_UNKNOWN;
  }
  return TOKEN_CHAR;
}

int Lexer::readBool()
{
  startline = linenum;
  if (curchar == 't')
    readT = true;
  else
    readT = false;
  nextc();
  if (curchar != READ_END)
  {
    switch(curchar){
    case CASE_BLANK:
    case ')':
    case ';':
      return TOKEN_BOOL;
    default:
      return TOKEN_UNKNOWN;
    }
  }
  else
    return TOKEN_UNKNOWN;
}

int Lexer::readSymbol(char init)
{
  startline = linenum;
  buff.reset();
  if (init) buff.put(init);
 loop:
  if (curchar != READ_END)
  {
    switch(curchar){
    case ')':
    case CASE_BLANK:
    case ';':
      break;
		default:
      buff.put(curchar);
      nextc();
      goto loop;
		}
	}
	return TOKEN_SYMBOL;
}

int Lexer::readSymbol()
{
  return readSymbol(0);
}

int Lexer::readString()
{
  startline = linenum;
  buff.reset();
  nextc();
 read:
  if (curchar != READ_END)
  {
    if (curchar == '\"')
      goto outloop;
    if (curchar == '\\')
    {
      nextc();
      if (curchar == READ_END)
        goto outloop;
      switch(curchar) {
      case 'a': curchar = '\a'; break;
      case 'b': curchar = '\b'; break;
      case 'f': curchar = '\f'; break;
      case 'n': curchar = '\n'; break;
      case 'r': curchar = '\r'; break;
      case 't': curchar = '\t'; break;
      case 'v': curchar = '\v'; break;
      case '\n':
      case '\r':
        plusline();
        curchar = '\n'; break;
      default:
        // check escape char
        break;
      }
    }

    buff.put(curchar);
    nextc();
    goto read;
  }
 outloop:
  if (curchar != '\"')
    return TOKEN_UNKNOWN;
  nextc();
	return TOKEN_STRING;
}

int Lexer::readNum(char init)
{
  startline = linenum;
  buff.reset();
  if (init) buff.put(init);
 loop:
  if (curchar != READ_END)
  {
    switch(curchar) {
    case CASE_BLANK:
    case ')':
    case ';':
      break;
    default:
      buff.put(curchar);
      nextc();
      goto loop;
    }
  }
  return TOKEN_NUM;
}

int Lexer::readNum()
{
  return readNum(0);
}

void Lexer::readOne(ValueT* v)
{
  aheadToken = dLex();
  readValueT(v);
  aheadToken = TOKEN_UNKNOWN;
}

void Lexer::readVector(ValueT* v)
{
  int line = startline;
  aheadToken = dLex();
  if (aheadToken != TOKEN_RIGHT_PAREN)
  {
    lexassert(this, aheadToken != TOKEN_DOT, line, "illegal form, not proper list in vector");
    ArrayObj* arr = NULL;
    setarray(v, arr = Sr0(vm, ArrayObj));
    int idx = arr->add(vm, Snullref);
    ValueT* v2 = arr->get(idx);
    readValueT(v2);
    aheadToken = dLex();
    while (aheadToken != TOKEN_RIGHT_PAREN)
    {
      lexassert(this, aheadToken != TOKEN_DOT, line, "illegal form, not proper list in vector");
      lexassert(this, aheadToken != TOKEN_END, line, "unterminated vector, unexpected end of file");
      idx = arr->add(vm, Snullref);
      v2 = arr->get(idx);
      readValueT(v2);
      aheadToken = dLex();
    }
    arr->shrink(vm);
  }
  else
    setarray(v, &ArrayObj::empty);
  arrayref(v)->setimmutable();
  if (anno)
    SCM::toAnnotation(vm, v, line);
}

void Lexer::readListT0(ValueT* v)
{
  int line = startline;
  aheadToken = dLex();
  lexassert(this, aheadToken != TOKEN_END, line, "unterminated list, unexpected end of file");
  if (aheadToken == TOKEN_RIGHT_PAREN)
  {
    setnull(v);
    return;
  }
  if (aheadToken == TOKEN_DOT)
  {
    aheadToken = dLex();
    readValueT(v);
    aheadToken = dLex();
    lexassert(this, aheadToken == TOKEN_RIGHT_PAREN, line, "must have only one item after dot");
    return;
  }
  readValueT(v);
  Sgcvar1(vm, v2);
  readListT0(v2);
  setpair(v, SCM::cons(vm, v, v2));
  if (anno)
    SCM::toAnnotation(vm, v, line);
}

void Lexer::readListT(ValueT* v)
{
  int line = startline;
  aheadToken = dLex();
  if (aheadToken == TOKEN_RIGHT_PAREN)
  {
    setnull(v);
    if (anno)
      SCM::toAnnotation(vm, v, line);
  }
  else
  {
    lexassert(this, aheadToken != TOKEN_DOT, line, "illegal form: dot cannot be the first item");
    readValueT(v);
    Sgcvar1(vm, v2);
    readListT0(v2);
    setpair(v, SCM::cons(vm, v, v2));
    if (anno)
      SCM::toAnnotation(vm, v, line);
  }
}

void Lexer::readValueT(ValueT* v)
{
  int line = startline;
  switch(aheadToken) {
	case TOKEN_NUM:
    if (!SCMMath::str2num(vm, buff.buf, buff.count, v))
      lexerror(this, line, "unexpected num token %.*s", buff.count, buff.buf);
    if (anno)
      SCM::toAnnotation(vm, v, line);
    break;
  case TOKEN_CHAR:
    setchar(v, readC);
    if (anno)
      SCM::toAnnotation(vm, v, line);
    break;
  case TOKEN_BOOL:
    if (readT) *v = Strueref;
    else *v = Sfalseref;
    if (anno)
      SCM::toAnnotation(vm, v, line);
    break;
	case TOKEN_STRING:
    setstr(v, vm->strintern(buff.buf, buff.count));
    strref(v)->setimmutable();
    if (anno)
      SCM::toAnnotation(vm, v, line);
    break;
	case TOKEN_SYMBOL:
    setsym(v, Intern(vm)->internsym(buff.buf, buff.count));
    if (anno)
      SCM::toAnnotation(vm, v, line);
    break;
  case TOKEN_LEFT_PAREN:
		readListT(v);
    break;
  case TOKEN_VECTOR:
    readVector(v);
    break;
	case TOKEN_QUOTE: {
    aheadToken = dLex();
    readValueT(v);
    SCM::tokwform(vm, &G(vm)->quotevt, v, line, anno);
    break;
  }
	case TOKEN_UNQUOTE: {
    aheadToken = dLex();
    readValueT(v);
    SCM::tokwform(vm, &G(vm)->uquotevt, v, line, anno);
    break;
  }
	case TOKEN_QUASIQUOTE: {
    aheadToken = dLex();
    readValueT(v);
    SCM::tokwform(vm, &G(vm)->qquotevt, v, line, anno);
    break;
  }
	case TOKEN_UNQUOTE_SPLICING: {
    aheadToken = dLex();
    readValueT(v);
    SCM::tokwform(vm, &G(vm)->uquotesvt, v, line, anno);
    break;
  }
  case TOKEN_END:
    return;
	default:
		lexerror(this, line, "read error unknown token");
    break;
	}
}
