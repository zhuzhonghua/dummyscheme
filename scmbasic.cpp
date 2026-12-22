#include "vm.h"
#include "scmbasic.h"

namespace Scheme {

static ValueT scm_stub_cdr(VM* vm, ValueT* p)
{
  CheckArg(vm, ispair(p), "cdr", p, "not a pair");
  return Scdr(p);
}

static ValueT scm_stub_set_cdr(VM* vm, ValueT* p, ValueT* pd)
{
  CheckArg(vm, ispair(p), "set-cdr!", p, "not a pair");
  pairref(p)->cdr(pd);
  return Svoidref;
}

static ValueT scm_stub_car(VM* vm, ValueT* p)
{
  CheckArg(vm, ispair(p), "car", p, "not a pair");
  return Scar(p);
}

static ValueT scm_stub_set_car(VM* vm, ValueT* p, ValueT* pd)
{
  CheckArg(vm, ispair(p), "set-car!", p, "not a pair");
  pairref(p)->car(pd);
  return Svoidref;
}


#define CARCDR2(NAME, A, B)                           \
static ValueT scm_stub_ ## NAME (VM* vm, ValueT* p) { \
  CheckArg(vm, ispair(p), #NAME, p, "not a pair");    \
  p = B (p);                                          \
  CheckArg(vm, ispair(p), #NAME, p, "not a pair");    \
  return A (p);                                       \
}

CARCDR2(caar, Scar, Scar)
CARCDR2(cadr, Scar, Scdr)
CARCDR2(cdar, Scdr, Scar)
CARCDR2(cddr, Scdr, Scdr)

#define CARCDR3(NAME, A, B, C)                        \
static ValueT scm_stub_ ## NAME (VM* vm, ValueT* p) { \
  CheckArg(vm, ispair(p), #NAME, p, "not a pair");    \
  p = C (p);                                          \
  CheckArg(vm, ispair(p), #NAME, p, "not a pair");    \
  p = B (p);                                          \
  CheckArg(vm, ispair(p), #NAME, p, "not a pair");    \
  return A (p);                                       \
}

CARCDR3(caaar, Scar, Scar, Scar)
CARCDR3(caadr, Scar, Scar, Scdr)
CARCDR3(cadar, Scar, Scdr, Scar)
CARCDR3(caddr, Scar, Scdr, Scdr)
CARCDR3(cdaar, Scdr, Scar, Scar)
CARCDR3(cdadr, Scdr, Scar, Scdr)
CARCDR3(cddar, Scdr, Scdr, Scar)
CARCDR3(cdddr, Scdr, Scdr, Scdr)

#define CARCDR4(NAME, A, B, C, D)                     \
static ValueT scm_stub_ ## NAME (VM* vm, ValueT* p) { \
  CheckArg(vm, ispair(p), #NAME, p, "not a pair");    \
  p = D (p);                                          \
  CheckArg(vm, ispair(p), #NAME, p, "not a pair");    \
  p = C (p);                                          \
  CheckArg(vm, ispair(p), #NAME, p, "not a pair");    \
  p = B (p);                                          \
  CheckArg(vm, ispair(p), #NAME, p, "not a pair");    \
  return A (p);                                       \
}

CARCDR4(caaaar, Scar, Scar, Scar, Scar)
CARCDR4(caaadr, Scar, Scar, Scar, Scdr)
CARCDR4(caadar, Scar, Scar, Scdr, Scar)
CARCDR4(caaddr, Scar, Scar, Scdr, Scdr)
CARCDR4(cadaar, Scar, Scdr, Scar, Scar)
CARCDR4(cadadr, Scar, Scdr, Scar, Scdr)
CARCDR4(caddar, Scar, Scdr, Scdr, Scar)
CARCDR4(cadddr, Scar, Scdr, Scdr, Scdr)
CARCDR4(cdaaar, Scdr, Scar, Scar, Scar)
CARCDR4(cdaadr, Scdr, Scar, Scar, Scdr)
CARCDR4(cdadar, Scdr, Scar, Scdr, Scar)
CARCDR4(cdaddr, Scdr, Scar, Scdr, Scdr)
CARCDR4(cddaar, Scdr, Scdr, Scar, Scar)
CARCDR4(cddadr, Scdr, Scdr, Scar, Scdr)
CARCDR4(cdddar, Scdr, Scdr, Scdr, Scar)
CARCDR4(cddddr, Scdr, Scdr, Scdr, Scdr)

static ValueT scm_stub_cons(VM* vm, ValueT* p1, ValueT* p2)
{
  ValueT ret;
  setpair(&ret, SCM::cons(vm, p1, p2));
  return ret;
}

static ValueT scm_stub_list(VM* vm, ValueTArgs* args)
{
  Sgcvar1(vm, out);
  ValueT* cur = out;
  *cur = Snullref;
  ValueT* v;
  while ((v = scm_args_next(vm, args)) != NULL)
  {
    setpair(cur, SCM::cons(vm, v, Snullref));
    cur = Scdr(cur);
  }
  return *out;
}

static ValueT scm_stub_append(VM* vm, ValueTArgs* args)
{
  const static char* METHOD = "append";
  Sgcvar1(vm, out);
  ValueT* cur = out;
  ValueT* v = scm_args_next(vm, args);
  if (v == NULL) return Snullref;
  for (;;)
  {
    ValueT* next = scm_args_next(vm, args);
    if (next == NULL)
    {
      *cur = *v;              /* last argument is shared as the tail */
      break;
    }
    PAIR_FOR(p, v)
    {
      AssertVT(vm, ispair(p), v, "%s: not a proper list", v);
      setpair(cur, SCM::cons(vm, Scar(p), Snullref));
      cur = Scdr(cur);
    }
    v = next;
  }
  return *out;
}

static ValueT scm_stub_reverse(VM* vm, ValueT* p)
{
  Sgcvar1(vm, rlist);
  PAIR_FOR(pp, p)
  {
    AssertArg(vm, ispair(pp), "reverse", p, "not a list");
    setpair(rlist, SCM::cons(vm, Scar(pp), rlist));
  }
  return rlist;
}

static ValueT scm_stub_memq(VM* vm, ValueT* p1, ValueT* p2)
{
  PAIR_FOR(p2p, p2)
  {
    AssertVT(vm, ispair(p2p), p2, "memq: not a list");

    if (SCM::eqp(p1, Scar(p2p)))
      return p2p;
  }

  return Sfalseref;
}

static ValueT scm_stub_memv(VM* vm, ValueT* p1, ValueT* p2)
{
  PAIR_FOR(p2p, p2)
  {
    AssertVT(vm, ispair(p2p), p2, "memv: not a list");

    if (SCM::equalp(p1, Scar(p2p)))
      return p2p;
  }

  return Sfalseref;
}

static ValueT scm_stub_equalp(VM* vm, ValueT* p1, ValueT* p2)
{
  return frombool(SCM::equalp(p1, p2));
}

static ValueT scm_stub_eqp(VM* vm, ValueT* p1, ValueT* p2)
{
  return frombool(SCM::eqp(p1, p2));
}

static ValueT scm_stub_eqvp(VM* vm, ValueT* p1, ValueT* p2)
{
  return frombool(SCM::eqvp(p1, p2));
}

static ValueT scm_stub_assoc(VM* vm, ValueT* p1, ValueT* p2)
{
  PAIR_FOR(p, p2)
  {
    AssertVT(vm, ispair(p), p, "assoc: not a pair");
    ValueT* aa = Scar(p);
    AssertVT(vm, ispair(aa), aa, "assoc: not a pair");

    if (SCM::equalp(p1, Scar(aa)))
      return aa;
  }

  return Sfalseref;
}

static ValueT scm_stub_assq(VM* vm, ValueT* p1, ValueT* p2)
{
  PAIR_FOR(p, p2)
  {
    AssertVT(vm, ispair(p), p, "assq: not a pair");
    ValueT* aa = Scar(p);
    AssertVT(vm, ispair(aa), aa, "assq: not a pair");

    if (SCM::eqp(p1, Scar(aa)))
      return aa;
  }

  return Sfalseref;
}

static ValueT scm_stub_assv(VM* vm, ValueT* p1, ValueT* p2)
{
  PAIR_FOR(p, p2)
  {
    AssertVT(vm, ispair(p), p, "assv: not a pair");
    ValueT* aa = Scar(p);
    AssertVT(vm, ispair(aa), aa, "assv: not a pair");

    if (SCM::eqp(p1, Scar(aa)))
      return aa;
  }

  return Sfalseref;
}

static ValueT scm_stub_notp(VM* vm, ValueT* p)
{
  return frombool(isfalse(p));
}

static ValueT scm_stub_booleanp(VM* vm, ValueT* p)
{
  return frombool(istrue(p)||isfalse(p));
}

static ValueT scm_stub_charp(VM* vm, ValueT* p)
{
  return frombool(ischar(p));
}

static ValueT scm_stub_symbolp(VM* vm, ValueT* p)
{
  return frombool(issym(p));
}

static ValueT scm_stub_stringp(VM* vm, ValueT* p)
{
  return frombool(isstr(p));
}

static ValueT scm_stub_vectorp(VM* vm, ValueT* p)
{
  return frombool(isarray(p));
}

static ValueT scm_stub_listp(VM* vm, ValueT* p)
{
  return frombool(SCM::listp(p));
}

static ValueT scm_stub_pairp(VM* vm, ValueT* p)
{
  return frombool(ispair(p));
}

static ValueT scm_stub_nullp(VM* vm, ValueT* p)
{
  return frombool(isnull(p));
}

static ValueT scm_stub_procedurep(VM* vm, ValueT* p)
{
  return frombool(isclosure(p)||isnativeproc(p)||iscontinuation(p));
}

static ValueT scm_stub_length(VM* vm, ValueT* p)
{
  int len = SCM::thlength(p);

  ValueT out;
  setnumi(&out, len);
  return out;
}

static ValueT scm_stub_list_ref(VM* vm, ValueT* p1, ValueT* p2)
{
  AssertArg(vm, isnumi(p2), "list-ref", p2, "not a number");
  int k = numi(p2);
  AssertArg(vm, k >= 0, "list-ref", p2, "number must be non-negative");

  ValueT* p = p1;
  while (k-- > 0)
  {
    AssertArg(vm, ispair(p1), "list-ref", p, "not a pair");
    p1 = Scdr(p1);
  }

  AssertArg(vm, ispair(p1), "list-ref", p, "not a pair");
  return Scar(p1);
}

static ValueT scm_stub_list_tail(VM* vm, ValueT* p1, ValueT* p2)
{
  AssertArg(vm, isnumi(p2), "list-tail", p2, "not a number");
  int k = numi(p2);
  AssertArg(vm, k >= 0, "list-tail", p2, "number must be non-negative");

  ValueT* p = p1;
  while (k-- > 0)
  {
    AssertArg(vm, ispair(p1), "list-tail", p, "not a pair");
    p1 = Scdr(p1);
  }

  return p1;
}

static ValueT scm_stub_symbol2string(VM* vm, ValueT* sym)
{
  AssertArg(vm, issym(sym), "symbol->string", sym, "not a symbol");
  ValueT out;
  setstr(&out, symref(sym));
  strref(&out)->setimmutable();
  return out;
}

static ValueT scm_stub_string2symbol(VM* vm, ValueT* p)
{
  AssertArg(vm, isstr(p), "string->symbol", p, "not a string");
  StrPtr sp = strref(p);
  ValueT out;
  setsym(&out, Intern(vm)->intern(sp->str, sp->len));
  return out;
}

static ValueT scm_stub_vector2list(VM* vm, ValueT* vec)
{
  AssertArg(vm, isarray(vec), "vector->list", vec, "not a vector");

  Sgcvar1(vm, out);
  SCM::vector2cons(vm, out, arrayref(vec));

  return out;
}

static ValueT scm_stub_list2vector(VM* vm, ValueT* lst)
{
  AssertArg(vm, SCM::listp(lst), "list->vector", lst, "not a list");

  Sgcvar1(vm, out);
  SCM::list2vector(vm, lst, out);

  return out;
}

static void cocreate(VM* vm, VM* costk, ValueT* body)
{
  Sgcvar2(vm, c0vt, segvt);
  CallFrame* C0 = Sr0(vm, CallFrame);
  setref(c0vt, C0);
  ClosurePtr closure = closureref(body);
  LambdaPtr lambda = closure->lambda;
  StackSegment* seg = G(vm)->newsegment(lambda->top + 2);
  setref(segvt, seg);
  C0->seg = seg;
  C0->base = seg->first();
  *C0->base = *body;
  C0->top = C0->base + 1 + lambda->top;
  Assert(vm, C0->top < C0->seg->end(),
         "coroutine-create: alloc stack seg error, arity: %d too big", lambda->top);
  C0->env = vm->curfrm->env;
  C0->setpc(-1);
  costk->setvoid(C0->base + lambda->argnum + 1, C0->top - 1);
  costk->curfrm = C0;
  costk->c0 = C0;
}

static ValueT scm_stub_coroutine_create(VM* vm, ValueT* body)
{
  AssertArg(vm, isclosure(body), "coroutine-create", body, "not a closure");
  Sgcvar2(vm, out, costkvt);
  VM* costk = Sr1(vm, VM, G(vm));
  SCMDebug::inheritHook(vm, costk);
  setref(costkvt, costk);
  costk->dywind = NULL;
  costk->sv = NULL;
  costk->state = CO_SUSPENDED;
  cocreate(vm, costk, body);
  setstack(out, costk);
  return out;
}

static ValueT scm_stub_coroutine_status(VM* vm, ValueT* co)
{
  AssertArg(vm, isstack(co), "coroutine-status", co, "not a coroutine");
  const char* name = SCM::costatename(vm, stackref(co));
  ValueT out;
  setsym(&out, vm->getintern()->internsym(name));
  return out;
}

static ValueT scm_stub_coroutine_running(VM* vm)
{
  VM* cur = vm;
  if (cur == G(vm)->mainstk())
    return Sfalseref;
  ValueT out;
  setstack(&out, cur);
  return out;
}

static ValueT scm_stub_error(VM* vm, ValueTArgs* args)
{
  const static char* METHOD = "error";
  Assert(vm, !scm_args_empty(args), "%s: needs at least 1 argument", METHOD);
  Lbuffer buf(vm);
  int n = 0;
  ValueT* arg;
  while ((arg = scm_args_next(vm, args)) != NULL)
  {
    if (n > 0) buf.put(' ');
    if (isstr(arg))
      buf.put(vtstr(arg), vtstrlen(arg));
    else
    {
      Sgcvar1(vm, oport);
      OutputPortStrObj* op = Sr1(vm, OutputPortStrObj, vm);
      setoport(oport, op);
      vm->printvalue0(op, arg, true);
      buf.put(op->strbuf.buf, op->strbuf.count);
      op->close();
    }
    n++;
  }
  StrObj* s = G(vm)->ninstrintern(buf.buf, buf.count);
  throw s->str;
}

static ValueT scm_stub_pcall(VM* vm, ValueT* thunk)
{
  const static char* METHOD = "pcall";
  AssertArg(vm, isclosure(thunk), METHOD, thunk, "not a closure");
  Assert(vm, closureref(thunk)->lambda->argnum == (closureref(thunk)->lambda->argrest ? 1 : 0),
         "%s: thunk must take no arguments", METHOD);
  ReserveStack _reservestk_(vm);
  Sgcvar3(vm, r0, r1, r2);
  TRY {
    SCM::invokecall(vm, thunk, NULL, 0);
    *r0 = Strueref;
    *r1 = G(vm)->ac0;
  }
  CATCH(err) {
    *r0 = Sfalseref;
    setstr(r1, G(vm)->errvalue(err));
  }
  setpair(r2, SCM::cons(vm, r0, r1));         /* r2 = (ok . result) / (false . err) */
  return *r2;
}

static ValueT scm_stub_xpcall(VM* vm, ValueT* thunk, ValueT* handler)
{
  const static char* METHOD = "xpcall";
  AssertArg(vm, isclosure(thunk), METHOD, thunk, "not a closure");
  AssertArg(vm, isclosure(handler), METHOD, handler, "not a closure");
  Assert(vm, closureref(thunk)->lambda->argnum == (closureref(thunk)->lambda->argrest ? 1 : 0),
         "%s: thunk must take no arguments", METHOD);
  Assert(vm, closureref(handler)->lambda->argnum == (closureref(handler)->lambda->argrest ? 2 : 1),
         "%s: handler must take exactly 1 argument", METHOD);
  ReserveStack _reservestk_(vm);
  TRY {
    SCM::invokecall(vm, thunk, NULL, 0);
  }
  CATCH(err) {
    Sgcvar1(vm, e);
    setstr(e, G(vm)->errvalue(err));
    ValueT* args[1] = { e };
    SCM::invokecall(vm, handler, args, 1);
    return G(vm)->ac0;
  }
  return G(vm)->ac0;
}

/* (type x) -> type symbol; for ported code & debugging */
static ValueT scm_stub_type(VM* vm, ValueT* p)
{
  static const char* METHOD = "type";
  const char* t = NULL;
  if (isnumi(p) || isnumreal(p) || isnumbig(p))
    t = "number";
  else if (isstr(p))
    t = "string";
  else if (isboolean(p))
    t = "boolean";
  else if (ischar(p))
    t = "char";
  else if (issym(p))
    t = "symbol";
  else if (ispair(p))
    t = "pair";
  else if (isnull(p))
    t = "null";
  else if (isarray(p))
    t = "vector";
  else if (ishashtable(p))
    t = "hash-table";
  else if (isbytevector(p))
    t = "bytevector";
  else if (isclosure(p))
    t = "closure";
  else if (isvaluesobj(p))
    t = "values";
  else if (isvoid(p))
    t = "void";
  else
    t = "unknown";
  ValueT out;
  setsym(&out, G(vm)->ninstrintern(t, (int)strlen(t)));
  return out;
}

void SCMBasic::init(VM* vm)
{
  const RegCProc basics[] = {
    RegCProc("car", scm_stub_car),
    RegCProc("set-car!", scm_stub_set_car),

    RegCProc("cdr", scm_stub_cdr),
    RegCProc("set-cdr!", scm_stub_set_cdr),

    STUB_REG1(caar),
    STUB_REG1(cadr),
    STUB_REG1(cddr),
    STUB_REG1(cdar),

    STUB_REG1(caaar),
    STUB_REG1(caadr),
    STUB_REG1(cadar),
    STUB_REG1(caddr),
    STUB_REG1(cdaar),
    STUB_REG1(cdadr),
    STUB_REG1(cddar),
    STUB_REG1(cdddr),

    STUB_REG1(caaaar),
    STUB_REG1(caaadr),
    STUB_REG1(caadar),
    STUB_REG1(caaddr),
    STUB_REG1(cadaar),
    STUB_REG1(cadadr),
    STUB_REG1(caddar),
    STUB_REG1(cadddr),
    STUB_REG1(cdaaar),
    STUB_REG1(cdaadr),
    STUB_REG1(cdadar),
    STUB_REG1(cdaddr),
    STUB_REG1(cddaar),
    STUB_REG1(cddadr),
    STUB_REG1(cdddar),
    STUB_REG1(cddddr),

    RegCProc("cons", scm_stub_cons),
    RegCProc("list", scm_stub_list),
    RegCProc("append", scm_stub_append),
    RegCProc("reverse", scm_stub_reverse),
    RegCProc("length", scm_stub_length),

    RegCProc("list-tail", scm_stub_list_tail),
    RegCProc("list-ref", scm_stub_list_ref),

    RegCProc("memq", scm_stub_memq),
    RegCProc("memv", scm_stub_memv),
    RegCProc("member", scm_stub_memv),

    RegCProc("equal?", scm_stub_equalp),
    RegCProc("eq?", scm_stub_eqp),
    RegCProc("eqv?", scm_stub_eqvp),
    RegCProc("assv", scm_stub_assv),
    RegCProc("assq", scm_stub_assq),
    RegCProc("assoc", scm_stub_assoc),

    RegCProc("not", scm_stub_notp),

    RegCProc("procedure?", scm_stub_procedurep),
    RegCProc("boolean?", scm_stub_booleanp),
    RegCProc("null?", scm_stub_nullp),
    RegCProc("pair?", scm_stub_pairp),
    RegCProc("list?", scm_stub_listp),
    RegCProc("string?", scm_stub_stringp),
    RegCProc("vector?", scm_stub_vectorp),
    RegCProc("char?", scm_stub_charp),
    RegCProc("symbol?", scm_stub_symbolp),

    RegCProc("symbol->string", scm_stub_symbol2string),
    RegCProc("string->symbol", scm_stub_string2symbol),
    RegCProc("vector->list", scm_stub_vector2list),
    RegCProc("list->vector", scm_stub_list2vector),

    RegCProc("coroutine-create", scm_stub_coroutine_create),
    RegCProc("coroutine-status", scm_stub_coroutine_status),
    RegCProc("coroutine-running", scm_stub_coroutine_running),

    RegCProc("error", scm_stub_error),
    RegCProc("pcall", scm_stub_pcall),
    RegCProc("xpcall", scm_stub_xpcall),

    RegCProc("type", scm_stub_type),

    RegCProc(NULL, -1)
  };
  regcfunc(vm, basics);
}

};
