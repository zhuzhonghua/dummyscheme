#include "scmdebug.h"
#include "vm.h"

namespace Scheme {

/*
** Fill line information of the closure running in 'frm'.
*/
bool SCMDebug::frameinfo(VM* vm, CallFrame* frm, FrameInfo* info)
{
  (void)vm;
  if (!isclosure(frm->base))
    return false;
  LambdaPtr lambda = closureref(frm->base)->lambda;

  info->source = lambda->source != NULL ? lambda->source->str : "<unknown source>";
  info->currentline = lambda->getline(frm->getpc());
  return true;
}

void SCMDebug::printframe(VM* vm)
{
  fprintf(stderr, "stack traceback:\n");
  for (CallFrame* frm = vm->curfrm; frm != NULL; frm = frm->prev)
    printframe0(vm, frm);
}

void SCMDebug::printframe0(VM* vm, CallFrame* frm)
{
  FrameInfo info;
  if (!frameinfo(vm, frm, &info))
  {
    fprintf(stderr, "\t<native>\n");
    return;
  }

  if (info.currentline > 0)
    fprintf(stderr, "\t%s:%d\n", info.source, info.currentline);
  else
    fprintf(stderr, "\t%s\n", info.source);

  if (frm->tailcall)
    fprintf(stderr, "\t(...tail calls...)\n");
}

/*
** ── hook engine ──
*/

/*
** Scope guard for one hook event: keeps a rooted snapshot of the
** interrupted computation's ac0, points pausedfrm at the event's frame
** chain for the inspection APIs, and re-enables hooks even when the hook
** raises; the error keeps propagating to the enclosing pcall like any
** other VM error.
*/
struct HookGuard {
  VM* vm;
  StkVar savedac;
  CallFrame* savedfrm;

  HookGuard(VM* v, CallFrame* frm):vm(v), savedac(v), savedfrm(v->debug.pausedfrm)
  {
    vm->debug.allowhook = false;
    savedac.val = G(v)->ac0;
    v->debug.pausedfrm = frm;
  }
  ~HookGuard()
  {
    vm->debug.pausedfrm = savedfrm;
    vm->debug.allowhook = true;
    G(vm)->ac0 = savedac.val;
  }
};

/* Mask spec table: the events debug-sethook accepts, name -> mask bit.
   Entry order matches ScmHookEvent up to SCM_HOOKCOUNT; the tail-call
   event is reported under SCM_MASKCALL and is not a spec symbol. */
struct HookSpec {
  const char* name;
  int bit;
};

static const HookSpec hookspecs[] = {
  { "call", SCM_MASKCALL }, { "ret", SCM_MASKRET },
  { "line", SCM_MASKLINE }, { "count", SCM_MASKCOUNT },
};

static const int hookspeccount = (int)(sizeof(hookspecs) / sizeof(hookspecs[0]));

/* Event name reported to hooks, indexed by ScmHookEvent. */
static const char* hookeventname(int event)
{
  return event == SCM_HOOKTAILCALL ? "tail-call" : hookspecs[event].name;
}

/* Interned event symbols, filled by SCMDebug::init; indexed by ScmHookEvent.
   The symbols are markconst'ed so the static table needs no GC tracing. */
static ValueT hookeventsymbols[SCM_HOOKEVENTCOUNT];

/* Fire the Scheme hook: (hookfn event line), line is -1 for call/ret/count.
   The hook runs on its own root frame chain: ReserveStack detaches the
   interrupted computation's frames (invokecall's root frame would otherwise
   leave curfrm dangling when it returns), so curfrm and the dynamic-wind
   chain are untouched for the interrupted code.  Errors propagate through
   HookGuard like C-hook errors. */
static void schemehook(VM* vm, int event, int line)
{
  ReserveStack _reservestk_(vm);
  ValueT ln;
  setnumi(&ln, line);
  ValueT* argv[2] = { &hookeventsymbols[event], &ln };
  SCM::invokecall(vm, &vm->hookfn, argv, 2);
}

/*
** Seed the line history from the current trace point: after turning the
** hook on, no entry-style line event fires for instructions already
** executed (and already on the current line).
*/
static void seedlinehistory(VM* vm, int mask)
{
  if (mask & SCM_MASKLINE)
    for (CallFrame* frm = vm->curfrm; frm != NULL; frm = frm->prev)
      frm->oldpc = frm->getpc();
}

/*
** Install a C hook.  count seeds the count event and is only meaningful
** with SCM_MASKCOUNT.  Drops any Scheme hook: the hook installed last is
** the only active one.
*/
void SCMDebug::sethook(VM* vm, ScmHookFn hook, int mask, int basecount)
{
  DebugState* dbg = &vm->debug;
  dbg->hook = hook;
  setnull(&vm->hookfn);
  dbg->mask = mask;
  dbg->basecount = basecount;  /* only consumed when SCM_MASKCOUNT is set */
  dbg->count = dbg->basecount;
  seedlinehistory(vm, mask);
}

/*
** Activate the Scheme hook stored in VM::hookfn (set by debug-sethook).
** Drops any C hook: the hook installed last is the only active one.
*/
void SCMDebug::setschemehook(VM* vm, int mask, int basecount)
{
  DebugState* dbg = &vm->debug;
  dbg->hook = NULL;
  dbg->mask = mask;
  dbg->basecount = basecount;  /* only consumed when SCM_MASKCOUNT is set */
  dbg->count = dbg->basecount;
  seedlinehistory(vm, mask);
}

void SCMDebug::inheritHook(VM* from, VM* to)
{
  to->hookfn = from->hookfn;
  if (from->debug.mask == 0)
    return;
  if (from->debug.hook != NULL)
    sethook(to, from->debug.hook, from->debug.mask, from->debug.basecount);
  else
    setschemehook(to, from->debug.mask, from->debug.basecount);
}

/*
** Turn the engine off and drop both hooks.
*/
void SCMDebug::clearhook(VM* vm)
{
  DebugState* dbg = &vm->debug;
  dbg->hook = NULL;
  setnull(&vm->hookfn);
  dbg->mask = 0;
  dbg->basecount = 0;
  dbg->count = 0;
}

/*
** Turn a hook spec (symbol or list of symbols) into a mask bit set.
*/
static int hookeventbit(VM* vm, ValueT* sym, const char* method)
{
  const char* name = Ssstr(symref(sym));
  for (int i = 0; i < hookspeccount; i++)
    if (strcmp(name, hookspecs[i].name) == 0)
      return hookspecs[i].bit;
  CheckArg(vm, false, method, sym, "unknown hook event");
  return 0;
}

int SCMDebug::schemehookspec(VM* vm, ValueT* spec)
{
  static const char* METHOD = "debug-sethook";
  if (issym(spec))
    return hookeventbit(vm, spec, METHOD);
  CheckArg(vm, SCM::listp(spec), METHOD, spec,
           "hook spec must be a symbol or a list of symbols");
  int mask = 0;
  PAIR_FOR(p, spec)
  {
    CheckArg(vm, issym(Scar(p)), METHOD, Scar(p), "hook event must be a symbol");
    mask |= hookeventbit(vm, Scar(p), METHOD);
  }
  return mask;
}

void SCMDebug::gethook(VM* vm, ValueT* proc, int* mask, int* basecount)
{
  if (isnull(&vm->hookfn))
    *proc = *Sfalseref;
  else
    *proc = vm->hookfn;
  *mask = vm->debug.mask;
  *basecount = vm->debug.basecount;
}

/*
** Fire one hook event.  Quiet if the event is not enabled or if we are
** already inside a hook (reentrancy guard).  While the hook runs,
** pausedfrm points at the event's frame chain for the inspection APIs.
** A hook that raises propagates the error like any other VM error; the
** enclosing pcall catches it and the engine stays installed.
*/
void SCMDebug::dochook(VM* vm, int event, int line, CallFrame* frm)
{
  DebugState* dbg = &vm->debug;
  if (!dbg->allowhook)
    return;
  /* A tail call is a call-flavored event: one mask bit covers both. */
  int bit = event == SCM_HOOKTAILCALL ? SCM_MASKCALL : 1 << event;
  if (!(dbg->mask & bit))
    return;
  if (dbg->hook)
  {
    HookGuard g(vm, frm);
    dbg->hook(vm, event, line, frm);
  }
  else if (!isnull(&vm->hookfn))
  {
    HookGuard g(vm, frm);
    schemehook(vm, event, line);
  }
}

/*
** Interpreter-loop hook point, called once per instruction while count
** or line events are enabled.  Bytes run from high pc to low pc, so a
** pc greater than the frame's previous traced pc is a backward jump
** (loop back edge) and fires a line event even when the pc stays on
** one source line.  oldpc == -1 means the frame just started (first
** entry or resume after a suspension): always report.
*/
void SCMDebug::traceexec(VM* vm, CallFrame* frm, int pc)
{
  DebugState* dbg = &vm->debug;

  if ((dbg->mask & SCM_MASKCOUNT) && dbg->basecount > 0)
  {
    dbg->count--;   /* only decremented between count events */
    if (dbg->count <= 0)
    {
      dbg->count = dbg->basecount;
      dochook(vm, SCM_HOOKCOUNT, -1, frm);
    }
  }

  if (!(dbg->mask & SCM_MASKLINE))
    return;

  /* pc is validated at the call site (>= 0, inside the code table). */
  LambdaPtr lambda = closureref(frm->base)->lambda;
  int line = lambda->getline(pc);
  int oldpc = frm->oldpc;
  frm->oldpc = pc;
  if (oldpc < 0 || pc > oldpc || line != lambda->getline(oldpc))
    dochook(vm, SCM_HOOKLINE, line, frm);
}

/*
** ── inspected stack ──
*/

/* Chain the inspection APIs look at: the interrupted computation while a
   hook runs, the live chain otherwise. */
static CallFrame* inspectedchain(VM* vm)
{
  return vm->debug.pausedfrm != NULL ? vm->debug.pausedfrm : vm->curfrm;
}

/*
** Decode one line-table entry: 'line' is the running delta-decoded line
** and 'absi' the cursor into the anchor table, both advanced one
** instruction.  Returns the line of the instruction at index 'i'.
*/
static int nextline(LambdaPtr lambda, int i, int line, int* absi)
{
  byte d = lambda->lines[i];
  if ((signed char)d != ABSLINE)
    return line + (signed char)d;
  while (*absi < lambda->abslines.n && lambda->abslines.get(*absi).pc < i)
    (*absi)++;
  if (*absi < lambda->abslines.n && lambda->abslines.get(*absi).pc == i)
    return lambda->abslines.get(*absi).line;
  return line;
}

/*
** Last instruction line of a lambda; a chunk body reports 0, matching its
** "main" role.  The line table is decoded once, pc by pc.
*/
static int lastinstrline(LambdaPtr lambda)
{
  if (lambda->vars == NULL)
    return 0;
  if (lambda->lines == NULL)
    return lambda->defline;
  int line = lambda->defline;
  int max = line;
  int absi = 0;
  for (int i = 0; i < lambda->sizelines; i++)
  {
    line = nextline(lambda, i, line, &absi);
    if (line > max)
      max = line;
  }
  return max;
}

/*
** Fill 'ar' (zeroed) from one closure.  Top-level lambdas carry no
** variable table and are the chunk bodies, so they report as "main".
** 'currentline' comes from the frame when active, -1 otherwise.
*/
static void getclosureinfo(VM* vm, ClosurePtr clo, CallFrame* frm, scm_Debug* ar)
{
  (void)vm;
  LambdaPtr lambda = clo->lambda;

  ar->event = -1;
  ar->name = NULL;
  ar->namewhat = NULL;
  ar->what = lambda->vars == NULL ? "main" : "scheme";
  ar->source = lambda->source != NULL ? lambda->source->str : "=?";
  ar->srclen = (int)strlen(ar->source);
  ar->currentline = frm != NULL ? lambda->getline(frm->getpc()) : -1;
  ar->linedefined = lambda->defline;
  ar->lastlinedefined = lastinstrline(lambda);
  ar->nups = clo->n - 1;  /* outers[0] is the environment */
  ar->nparams = lambda->argnum - (lambda->argrest ? 1 : 0);
  ar->isvararg = lambda->argrest ? 1 : 0;
  ar->istailcall = frm != NULL && frm->tailcall ? 1 : 0;
  ar->i_frm = frm;
  /* short_src: the chunk name, copied and truncated to SCM_IDSIZE */
  snprintf(ar->short_src, sizeof(ar->short_src), "%s", ar->source);
}

int SCMDebug::stackdepth(VM* vm)
{
  int depth = 0;
  for (CallFrame* frm = inspectedchain(vm); frm != NULL; frm = frm->prev)
    depth++;
  return depth;
}

bool SCMDebug::getstack(VM* vm, int level, scm_Debug* ar)
{
  if (level < 0)
    return false;
  CallFrame* frm = inspectedchain(vm);
  for (; level > 0 && frm != NULL; frm = frm->prev)
    level--;
  if (level > 0 || frm == NULL)
    return false;
  if (!isclosure(frm->base))
    return false;
  memset(ar, 0, sizeof(*ar));
  getclosureinfo(vm, closureref(frm->base), frm, ar);
  return true;
}

/*
** Fill 'ar' (zeroed) from a native procedure: what is "native", source
** "=[native]", both lines -1, nups 0.  Returns false on a value that is
** not a native procedure.
*/
static bool getnativeinfo(VM* vm, ValueT* fn, scm_Debug* ar)
{
  if (!isnativeproc(fn))
    return false;
  memset(ar, 0, sizeof(*ar));
  NativeProcObj* np = nativeprocref(fn);
  ar->event = -1;
  ar->name = NULL;
  ar->namewhat = NULL;
  ar->what = "native";
  ar->source = "=[native]";
  ar->srclen = (int)strlen(ar->source);
  ar->currentline = -1;
  ar->linedefined = -1;
  ar->lastlinedefined = -1;
  ar->nups = 0;
  ar->nparams = np->argnum - (np->argrest ? 1 : 0);
  ar->isvararg = np->argrest ? 1 : 0;
  ar->istailcall = 0;
  ar->i_frm = NULL;
  snprintf(ar->short_src, sizeof(ar->short_src), "%s", ar->source);
  return true;
}

void SCMDebug::traceback(VM* vm, Lbuffer* buf)
{
  buf->put("stack traceback:\n");
  for (CallFrame* frm = inspectedchain(vm); frm != NULL; frm = frm->prev)
  {
    FrameInfo info;
    if (!frameinfo(vm, frm, &info))
    {
      buf->put("\t<native>\n");
      continue;
    }
    buf->put("\t");
    buf->put(info.source);
    if (info.currentline > 0)
    {
      char ln[16] = {0};
      snprintf(ln, sizeof(ln), ":%d", info.currentline);
      buf->put(ln);
    }
    buf->put("\n");
    if (frm->tailcall)
      buf->put("\t(...tail calls...)\n");
  }
}

/*
** ── locals and outers ──
**
** The name/read/write helpers take a valid index (0 <= n < count from
** localcount/outercount); resolving levels and names is the caller's
** job, so these stay a plain slot access each.
*/

int SCMDebug::localcount(CallFrame* frm)
{
  LambdaVarsObj* vars = closureref(frm->base)->lambda->vars;
  return vars != NULL ? vars->local.n : 0;
}

int SCMDebug::outercount(CallFrame* frm)
{
  return closureref(frm->base)->n - 1;  /* outers[0] is the environment */
}

void SCMDebug::localname(CallFrame* frm, int n, ValueT* out)
{
  setsym(out, closureref(frm->base)->lambda->vars->reflocal(n));
}

void SCMDebug::outername(CallFrame* frm, int n, ValueT* out)
{
  setsym(out, closureref(frm->base)->lambda->vars->refbvar(n)->name);
}

void SCMDebug::getlocal(CallFrame* frm, int n, ValueT* out)
{
  ValueT* slot = frm->base + 1 + n;
  *out = isbox(slot) ? boxref(slot)->val : *slot;
}

void SCMDebug::setlocal(CallFrame* frm, int n, ValueT* val)
{
  ValueT* slot = frm->base + 1 + n;
  if (isbox(slot))
    boxref(slot)->val = *val;
  else
    *slot = *val;
}

void SCMDebug::getouter(CallFrame* frm, int n, ValueT* out)
{
  *out = boxref(&closureref(frm->base)->outers[n + 1])->val;
}

void SCMDebug::setouter(CallFrame* frm, int n, ValueT* val)
{
  boxref(&closureref(frm->base)->outers[n + 1])->val = *val;
}

/*
** ── Scheme-side primitives ──
*/

/* Resolve the inspected frame at 'level'; false when out of range. */
static bool levelframe(VM* vm, int level, CallFrame** frm)
{
  scm_Debug ar;
  if (!SCMDebug::getstack(vm, level, &ar))
    return false;
  *frm = ar.i_frm;
  return true;
}

/* Push ((interned key) . val) onto the alist under construction. */
static void infoput(VM* vm, ValueT* out, const char* key, ValueT* val)
{
  Sgcvar2(vm, k, kv);
  setsym(k, Intern(vm)->internsym(key));
  setpair(kv, SCM::cons(vm, k, val));
  setpair(out, SCM::cons(vm, kv, out));
}

/* Table of the lines carrying instructions; #f for a native procedure. */
static void activelines(VM* vm, LambdaPtr lambda, ValueT* out)
{
  if (lambda == NULL || lambda->lines == NULL)
  {
    *out = *Sfalseref;
    return;
  }
  Sgcvar2(vm, tbl, key);
  sethashtable(tbl, Sr1(vm, HashTableObj, vm));
  HashTableObj* lines = hashtableref(tbl);
  int line = lambda->defline;
  int absi = 0;
  ValueT tv = *Strueref;
  for (int i = 0; i < lambda->sizelines; i++)
  {
    line = nextline(lambda, i, line, &absi);
    setnumi(key, line);
    lines->set(vm, key, &tv);
  }
  *out = *tbl;
}

/*
** (debug-getinfo level-or-proc)
** Full description alist of the frame at 'level' or of a function value:
** source short_src linedefined lastlinedefined what currentline nups
** nparams isvararg name namewhat istailcall func activelines.  #f when a
** level is out of range.
*/
static ValueT scm_stub_debug_getinfo(VM* vm, ValueT* target)
{
  static const char* METHOD = "debug-getinfo";
  CheckArg(vm, isnumi(target) || isclosure(target) || isnativeproc(target),
           METHOD, target, "not a level or function");

  bool levelform = isnumi(target);
  scm_Debug ar;
  if (levelform)
  {
    if (!SCMDebug::getstack(vm, numi(target), &ar))
      return *Sfalseref;
  }
  else if (isclosure(target))
    getclosureinfo(vm, closureref(target), NULL, &ar);
  else
    getnativeinfo(vm, target, &ar);

  Sgcvar4(vm, out, val, func, lines);
  *func = levelform ? *ar.i_frm->base : *target;
  setstr(val, G(vm)->ninstrintern(ar.source, ar.srclen));
  infoput(vm, out, "source", val);
  setstr(val, G(vm)->ninstrintern(ar.short_src, (int)strlen(ar.short_src)));
  infoput(vm, out, "short_src", val);
  setnumi(val, ar.linedefined);
  infoput(vm, out, "linedefined", val);
  setnumi(val, ar.lastlinedefined);
  infoput(vm, out, "lastlinedefined", val);
  setsym(val, Intern(vm)->internsym(ar.what));
  infoput(vm, out, "what", val);
  setnumi(val, ar.currentline);
  infoput(vm, out, "currentline", val);
  setnumi(val, ar.nups);
  infoput(vm, out, "nups", val);
  setnumi(val, ar.nparams);
  infoput(vm, out, "nparams", val);
  *val = *(ar.isvararg ? Strueref : Sfalseref);
  infoput(vm, out, "isvararg", val);
  *val = *Sfalseref;      /* names are not tracked */
  infoput(vm, out, "name", val);
  setstr(val, vm->strintern("", 0));
  infoput(vm, out, "namewhat", val);
  *val = *(ar.istailcall ? Strueref : Sfalseref);
  infoput(vm, out, "istailcall", val);
  infoput(vm, out, "func", func);
  if (isclosure(target) || levelform)
    activelines(vm, closureref(func)->lambda, lines);
  else
    *lines = *Sfalseref;
  infoput(vm, out, "activelines", lines);
  return *out;
}

/*
** Name of parameter 'n' (0-based, rest parameter included) of an inactive
** function; false for a native procedure and for an out-of-range index.
*/
static bool funcparamname(ValueT* fn, int n, ValueT* out)
{
  if (!isclosure(fn))
    return false;
  LambdaPtr lambda = closureref(fn)->lambda;
  if (lambda->vars == NULL || n < 0 || n >= lambda->argnum)
    return false;
  setsym(out, lambda->vars->local.get(n).sym);
  return true;
}

/*
** (debug-getlocal level-or-proc index)
** Frame form: two values, the name and value of local 'index' (0-based)
** in the frame at 'level'; #f when the index is out of range, an error
** when the level is.  Function form: the name of parameter 'index', no
** value; #f for a native procedure or an out-of-range index.
*/
static ValueT scm_stub_debug_getlocal(VM* vm, ValueT* target, ValueT* index)
{
  static const char* METHOD = "debug-getlocal";
  CheckArg(vm, isnumi(target) || isclosure(target) || isnativeproc(target),
           METHOD, target, "not a level or function");
  CheckArg(vm, isnumi(index), METHOD, index, "not an integer");
  int n = numi(index);

  Sgcvar2(vm, name, val);
  if (!isnumi(target))
    return funcparamname(target, n, name) ? *name : *Sfalseref;

  CallFrame* frm = NULL;
  if (!levelframe(vm, numi(target), &frm))
    Error(vm, "%s: level out of range", METHOD);
  if (n < 0 || n >= SCMDebug::localcount(frm))
    return *Sfalseref;
  SCMDebug::localname(frm, n, name);
  SCMDebug::getlocal(frm, n, val);
  setpair(val, SCM::cons(vm, val, Snullref));
  setpair(val, SCM::cons(vm, name, val));
  return SCM::packvalues(vm, val);
}

/*
** (debug-setlocal level index value)
** Write local 'index' (0-based) of the frame at 'level', boxed slots
** written through; returns the local's name.  #f when the index is out
** of range, an error when the level is.
*/
static ValueT scm_stub_debug_setlocal(VM* vm, ValueT* level, ValueT* index, ValueT* val)
{
  static const char* METHOD = "debug-setlocal";
  CheckArg(vm, isnumi(level), METHOD, level, "not a level");
  CheckArg(vm, isnumi(index), METHOD, index, "not an integer");
  CallFrame* frm = NULL;
  if (!levelframe(vm, numi(level), &frm))
    Error(vm, "%s: level out of range", METHOD);
  int n = numi(index);
  if (n < 0 || n >= SCMDebug::localcount(frm))
    return *Sfalseref;
  SCMDebug::setlocal(frm, n, val);
  Sgcvar1(vm, name);
  SCMDebug::localname(frm, n, name);
  return *name;
}

/*
** ── outer values ──
**
** Outer variables of a closure, environment excluded: outers[0] is the
** environment table and not counted, so outer variable 'n' is 1-based,
** lives in outers[n] and is named by bvar[n - 1].  Values always live
** in shared boxes.
*/

/*
** Closure carrying outer variable 'n'; false when 'fn' is not a closure
** or has no such outer variable.
*/
static bool outervalref(ValueT* fn, int n, ClosurePtr* out)
{
  if (!isclosure(fn))
    return false;
  ClosurePtr clo = closureref(fn);
  if (n < 1 || n >= clo->n)
    return false;
  *out = clo;
  return true;
}

/* Name and current value of outer variable 'n' of 'fn'. */
static bool getoutervalue(ValueT* fn, int n, ValueT* name, ValueT* val)
{
  ClosurePtr clo;
  if (!outervalref(fn, n, &clo))
    return false;
  setsym(name, clo->lambda->vars->refbvar(n - 1)->name);
  *val = boxref(&clo->outers[n])->val;
  return true;
}

/* Write outer variable 'n' of 'fn' through its box. */
static bool setoutervalue(ValueT* fn, int n, ValueT* name, ValueT* val)
{
  ClosurePtr clo;
  if (!outervalref(fn, n, &clo))
    return false;
  boxref(&clo->outers[n])->val = *val;
  setsym(name, clo->lambda->vars->refbvar(n - 1)->name);
  return true;
}

/* Identity of outer variable 'n': the shared box, NULL when absent. */
static void* outervalueid(ValueT* fn, int n)
{
  ClosurePtr clo;
  if (!outervalref(fn, n, &clo))
    return NULL;
  return boxref(&clo->outers[n]);
}

/* Make outer variable 'n1' of 'fn1' share the box of 'n2' of 'fn2'. */
static bool outervaluejoin(ValueT* fn1, int n1, ValueT* fn2, int n2)
{
  ClosurePtr clo1, clo2;
  if (!outervalref(fn1, n1, &clo1) || !outervalref(fn2, n2, &clo2))
    return false;
  clo1->outers[n1] = clo2->outers[n2];
  return true;
}

/*
** (debug-getoutervalue proc index)
** Two values, the name and value of outer variable 'index' (1-based) of
** closure 'proc'; #f when 'proc' has no such outer variable.
*/
static ValueT scm_stub_debug_getoutervalue(VM* vm, ValueT* proc, ValueT* index)
{
  static const char* METHOD = "debug-getoutervalue";
  CheckArg(vm, isnumi(index), METHOD, index, "not an integer");
  Sgcvar2(vm, name, val);
  if (!getoutervalue(proc, numi(index), name, val))
    return *Sfalseref;
  setpair(val, SCM::cons(vm, val, Snullref));
  setpair(val, SCM::cons(vm, name, val));
  return SCM::packvalues(vm, val);
}

/*
** (debug-setoutervalue proc index value)
** Write outer variable 'index' (1-based) of closure 'proc' through its
** box; returns the name.  #f when there is no such outer variable.
*/
static ValueT scm_stub_debug_setoutervalue(VM* vm, ValueT* proc, ValueT* index, ValueT* val)
{
  static const char* METHOD = "debug-setoutervalue";
  CheckArg(vm, isnumi(index), METHOD, index, "not an integer");
  Sgcvar1(vm, name);
  if (!setoutervalue(proc, numi(index), name, val))
    return *Sfalseref;
  return *name;
}

/*
** (debug-outervalueid proc index)
** Lightuserdata identity of outer variable 'index' (1-based): two
** closures share an id exactly when writes through one are visible
** through the other.  An error when there is no such outer variable.
*/
static ValueT scm_stub_debug_outervalueid(VM* vm, ValueT* proc, ValueT* index)
{
  static const char* METHOD = "debug-outervalueid";
  CheckArg(vm, isnumi(index), METHOD, index, "not an integer");
  void* id = outervalueid(proc, numi(index));
  if (id == NULL)
    Error(vm, "%s: outer variable index out of range", METHOD);
  ValueT out;
  setlightuserdata(&out, id);
  return out;
}

/*
** (debug-outervaluejoin proc1 index1 proc2 index2)
** Make outer variable 'index1' of 'proc1' share the box of outer variable
** 'index2' of 'proc2'.  An error when either index is out of range.
*/
static ValueT scm_stub_debug_outervaluejoin(VM* vm, ValueT* p1, ValueT* i1,
                                            ValueT* p2, ValueT* i2)
{
  static const char* METHOD = "debug-outervaluejoin";
  CheckArg(vm, isnumi(i1), METHOD, i1, "not an integer");
  CheckArg(vm, isnumi(i2), METHOD, i2, "not an integer");
  if (!outervaluejoin(p1, numi(i1), p2, numi(i2)))
    Error(vm, "%s: outer variable index out of range", METHOD);
  return_void();
}

/*
** (debug)
** Read-eval loop on stdin: each line is compiled as one chunk and run
** in the global environment (no access to the caller's frame); results
** are discarded and errors print themselves at raise time.  The line
** "cont" or EOF returns to the program.
*/
static ValueT scm_stub_debug(VM* vm)
{
  for (;;)
  {
    char line[250] = "";
    fputs("scm_debug> ", stderr);
    if (fgets(line, sizeof(line), stdin) == NULL || strcmp(line, "cont\n") == 0)
      return_void();
    TRY
    {
      ReserveStack _reservestk_(vm);
      Sgcvar1(vm, clo);
      *clo = scm_compile(vm, line, (int)strlen(line));
      SCM::invokecall(vm, clo, NULL, 0);
    }
    CATCH(err)
    {
      (void)err;
    }
  }
}

/*
** (debug-getregistry)
** The registry table: a per-VM hashtable holding GC-rooted values for
** the host side (the C API reads it through scm_registry_get/set, e.g.
** the "~tostring" handler).  Ordinary code can only reach it through
** this primitive.
*/
static ValueT scm_stub_debug_getregistry(VM* vm)
{
  return G(vm)->registry;
}

/*
** (debug-traceback [msg])
** Traceback text of the inspected chain as a Scheme string; the optional
** msg is the first line.
*/
static ValueT scm_stub_debug_traceback(VM* vm, ValueTArgs* args)
{
  static const char* METHOD = "debug-traceback";
  Lbuffer buf(vm);
  ValueT* p = scm_args_next(vm, args);
  if (p != NULL)
  {
    if (!scm_args_empty(args))
      Error(vm, "%s: too much arguments", METHOD);
    CheckArg(vm, isstr(p), METHOD, p, "not a string");
    buf.put(vtstr(p), vtstrlen(p));
    buf.put('\n');
  }
  SCMDebug::traceback(vm, &buf);
  ValueT out;
  setstr(&out, G(vm)->ninstrintern(buf.buf, buf.count));
  return out;
}

/* The hook is called as (hook event line): accept exactly two named
   parameters, or a rest parameter covering them. */
static void checkhookarity(VM* vm, ValueT* proc, const char* method)
{
  int argnum;
  bool argrest;
  if (isclosure(proc))
  {
    LambdaObj* lambda = closureref(proc)->lambda;
    argnum = lambda->argnum;
    argrest = lambda->argrest;
  }
  else
  {
    NativeProcObj* nproc = nativeprocref(proc);
    argnum = nproc->argnum;
    argrest = nproc->argrest;
  }
  if (argrest ? argnum > 2 : argnum != 2)
    Error(vm, "%s: hook must accept 2 arguments (event, line)", method);
}

/*
** (debug-sethook spec count proc)
** spec is 'call / 'ret / 'line / 'count or a list of them; count seeds the
** count event (positive when 'count is in the mask).  proc is the hook
** closure called as (proc event line), event one of the spec symbols plus
** 'tail-call and line -1 for call/ret/count.  proc #f turns the engine
** off and drops both hooks.
*/
static ValueT scm_stub_debug_sethook(VM* vm, ValueT* spec, ValueT* count, ValueT* proc)
{
  static const char* METHOD = "debug-sethook";
  CheckArg(vm, isnumi(count), METHOD, count, "not a number");
  int n = numi(count);
  CheckArg(vm, n >= 0, METHOD, count, "count must not be negative");

  int mask = SCMDebug::schemehookspec(vm, spec);
  if (isfalse(proc) || isnull(proc))
  {
    SCMDebug::clearhook(vm);
    return_void();
  }
  CheckArg(vm, isclosure(proc) || isnativeproc(proc), METHOD, proc, "not a procedure");
  checkhookarity(vm, proc, METHOD);
  if ((mask & SCM_MASKCOUNT) != 0 && n <= 0)
    Error(vm, "%s: the count event needs a positive count", METHOD);
  vm->hookfn = *proc;
  SCMDebug::setschemehook(vm, mask, n);
  return_void();
}

/*
** (debug-gethook)
** Three values: the hook procedure or #f (a C hook has no Scheme
** representation), the mask spec -- the event symbol when exactly one
** event is enabled, the list of symbols otherwise, '() when the engine
** is off -- and the count seed.
*/
static ValueT scm_stub_debug_gethook(VM* vm)
{
  Sgcvar3(vm, proc, spec, res);
  int mask = 0;
  int basecount = 0;
  SCMDebug::gethook(vm, proc, &mask, &basecount);

  /* Build the spec as a list (consing in reverse keeps table order), then
     unwrap the single-event case to the bare symbol -- the two forms
     debug-sethook accepts; '() when the engine is off. */
  for (int i = hookspeccount - 1; i >= 0; i--)
    if (mask & hookspecs[i].bit)
      setpair(spec, SCM::cons(vm, &hookeventsymbols[i], spec));
  if (!isnull(spec) && isnull(Scdr(spec)))
    *spec = Scar(spec);

  ValueT count;
  setnumi(&count, basecount);
  setpair(res, SCM::cons(vm, &count, Snullref));
  setpair(res, SCM::cons(vm, spec, res));
  setpair(res, SCM::cons(vm, proc, res));
  return SCM::packvalues(vm, res);
}


void SCMDebug::init(VM* vm)
{
  /* Intern the event symbols once and mark them const: they are kept in
     a static table outside GC tracing, so they must survive every sweep
     on their own (same treatment as the reserved keywords). */
  for (int i = 0; i < SCM_HOOKEVENTCOUNT; i++)
  {
    SymPtr sym = Intern(vm)->internsym(hookeventname(i));
    sym->markconst();
    setsym(&hookeventsymbols[i], sym);
  }

  const RegCProc procs[] = {
    RegCProc("debug-sethook", scm_stub_debug_sethook),
    RegCProc("debug-gethook", scm_stub_debug_gethook),
    RegCProc("debug-getinfo", scm_stub_debug_getinfo),
    RegCProc("debug-getlocal", scm_stub_debug_getlocal),
    RegCProc("debug-setlocal", scm_stub_debug_setlocal),
    RegCProc("debug-getoutervalue", scm_stub_debug_getoutervalue),
    RegCProc("debug-setoutervalue", scm_stub_debug_setoutervalue),
    RegCProc("debug-outervalueid", scm_stub_debug_outervalueid),
    RegCProc("debug-outervaluejoin", scm_stub_debug_outervaluejoin),
    RegCProc("debug-getregistry", scm_stub_debug_getregistry),
    RegCProc("debug-traceback", scm_stub_debug_traceback),
    RegCProc("debug", scm_stub_debug),
    RegCProc(NULL, -1)
  };
  regcfunc(vm, procs);
}

}
