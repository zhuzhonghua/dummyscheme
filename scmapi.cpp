// =====================================================================
// scmapi.cpp — implementation of scmapi.h
//
// =====================================================================

#include "vm.h"
#include <string>
#include <string.h>   // strcmp, for full-userdata tag matching

namespace Scheme {

// ---------- internals ----------

static const char* errstr(VM* vm, const char* buf, int len);

// Turn a finished message into the char* thrown to pcall/xpcall.  The string
// is non-interned (ninstrintern, the same path scm_errv uses) and parked in
// GlobalVM::ac0, which is a GC root (traced in GlobalVM::fullmark), so the
// buffer stays valid until the catcher copies it.
static const char* errstr(VM* vm, const char* buf, int len)
{
  StrObj* s = G(vm)->ninstrintern(buf, len);
  setstr(&G(vm)->ac0, s);
  return strref(&G(vm)->ac0)->str;
}

// Format an API error, print it for console visibility, and return the text to
// throw so pcall/xpcall receive the real message instead of a bare literal.
static const char* apierrv(VM* vm, const char* fmt, va_list ap)
{
  char buf[SCM_ERRBUF_SIZE] = {0};
  vsnprintf(buf, sizeof(buf), fmt, ap);
  Print("%s\n", buf);
  return errstr(vm, buf, (int)strlen(buf));
}

static void apierr(VM* vm, const char* fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  const char* err = apierrv(vm, fmt, ap);
  va_end(ap);
  throw err;
}

// Render a value (write form) into an Lbuffer for inclusion in error text.
static void render_value(VM* vm, Lbuffer& buf, ValueT* p)
{
  Sgcvar1(vm, oport);
  OutputPortStrObj* op = Sr1(vm, OutputPortStrObj, vm);
  setoport(oport, op);
  vm->printvalue0(op, p);
  buf.put(op->strbuf.buf, op->strbuf.count);
  op->close();
}

// Type mismatch error: expected <type>, got <value>; always throws.
static void typeerr(VM* vm, ValueT* p, const char* expect)
{
  Lbuffer buf(vm);
  buf.put("expected ");
  buf.put(expect);
  if (p)
  {
    buf.put(", got ");
    render_value(vm, buf, p);
  }
  Print("%.*s\n", buf.count, buf.buf);
  throw errstr(vm, buf.buf, buf.count);
}

// ---------- type predicates ----------

bool scm_is_int(VM* vm, ValueT* p)
{
  (void)vm;
  return isnumi(p);
}

bool scm_is_float(VM* vm, ValueT* p)
{
  (void)vm;
  return isnumreal(p);
}

bool scm_is_string(VM* vm, ValueT* p)
{
  (void)vm;
  return isstr(p);
}

bool scm_is_bool(VM* vm, ValueT* p)
{
  (void)vm;
  return istrue(p) || isfalse(p);
}

bool scm_is_true(VM* vm, ValueT* p)
{
  (void)vm;
  return istrue(p);
}

bool scm_is_false(VM* vm, ValueT* p)
{
  (void)vm;
  return isfalse(p);
}

bool scm_is_char(VM* vm, ValueT* p)
{
  (void)vm;
  return ischar(p);
}

bool scm_is_symbol(VM* vm, ValueT* p)
{
  (void)vm;
  return issym(p);
}

bool scm_is_pair(VM* vm, ValueT* p)
{
  (void)vm;
  return ispair(p);
}

bool scm_is_list(VM* vm, ValueT* p)
{
  (void)vm;
  return isnull(p) || ispair(p);
}

bool scm_is_null(VM* vm, ValueT* p)
{
  (void)vm;
  return isnull(p);
}

bool scm_is_vector(VM* vm, ValueT* p)
{
  (void)vm;
  return isarray(p);
}

bool scm_is_table(VM* vm, ValueT* p)
{
  (void)vm;
  return ishashtable(p);
}

// ---------- getters (strict) ----------

scm_int scm_get_int(VM* vm, ValueT* p)
{
  if (!p || !isnumi(p))
  {
    typeerr(vm, p, "integer");
    return 0;
  }
  return numi(p);
}

scm_float scm_get_float(VM* vm, ValueT* p)
{
  if (!p || !isnumreal(p))
  {
    typeerr(vm, p, "float");
    return 0.0;
  }
  return numreal(p);
}

const char* scm_get_string(VM* vm, ValueT* p, int* len)
{
  if (!p || !isstr(p))
  {
    typeerr(vm, p, "string");
    return NULL;
  }
  StrObj* s = strref(p);
  if (len)
    *len = (int)s->len;
  return s->str;
}

bool scm_get_bool(VM* vm, ValueT* p)
{
  if (!p)
  {
    typeerr(vm, p, "boolean");
    return false;
  }
  if (!isboolean(p))
  {
    typeerr(vm, p, "boolean");
    return false;
  }
  return !isfalse(p);
}

scm_char scm_get_char(VM* vm, ValueT* p)
{
  if (!p || !ischar(p))
  {
    typeerr(vm, p, "char");
    return 0;
  }
  return (scm_char)vtchar(p);
}

// ---------- list access ----------

ValueT* scm_car(VM* vm, ValueT* p)
{
  if (!p || !ispair(p))
  {
    typeerr(vm, p, "pair");
    return NULL;
  }
  return Scar(p);
}

ValueT* scm_cdr(VM* vm, ValueT* p)
{
  if (!p || !ispair(p))
  {
    typeerr(vm, p, "pair");
    return NULL;
  }
  return Scdr(p);
}

ValueT* scm_caar(VM* vm, ValueT* p) { return scm_car(vm, scm_car(vm, p)); }
ValueT* scm_cadr(VM* vm, ValueT* p) { return scm_car(vm, scm_cdr(vm, p)); }
ValueT* scm_cdar(VM* vm, ValueT* p) { return scm_cdr(vm, scm_car(vm, p)); }
ValueT* scm_cddr(VM* vm, ValueT* p) { return scm_cdr(vm, scm_cdr(vm, p)); }

ValueT* scm_caaar(VM* vm, ValueT* p) { return scm_car(vm, scm_caar(vm, p)); }
ValueT* scm_caadr(VM* vm, ValueT* p) { return scm_car(vm, scm_cadr(vm, p)); }
ValueT* scm_cadar(VM* vm, ValueT* p) { return scm_car(vm, scm_cdar(vm, p)); }
ValueT* scm_caddr(VM* vm, ValueT* p) { return scm_car(vm, scm_cddr(vm, p)); }
ValueT* scm_cdaar(VM* vm, ValueT* p) { return scm_cdr(vm, scm_caar(vm, p)); }
ValueT* scm_cdadr(VM* vm, ValueT* p) { return scm_cdr(vm, scm_cadr(vm, p)); }
ValueT* scm_cddar(VM* vm, ValueT* p) { return scm_cdr(vm, scm_cdar(vm, p)); }
ValueT* scm_cdddr(VM* vm, ValueT* p) { return scm_cdr(vm, scm_cddr(vm, p)); }

ValueT* scm_caaaar(VM* vm, ValueT* p) { return scm_car(vm, scm_caaar(vm, p)); }
ValueT* scm_caaadr(VM* vm, ValueT* p) { return scm_car(vm, scm_caadr(vm, p)); }
ValueT* scm_caadar(VM* vm, ValueT* p) { return scm_car(vm, scm_cadar(vm, p)); }
ValueT* scm_caaddr(VM* vm, ValueT* p) { return scm_car(vm, scm_caddr(vm, p)); }
ValueT* scm_cadaar(VM* vm, ValueT* p) { return scm_car(vm, scm_cdaar(vm, p)); }
ValueT* scm_cadadr(VM* vm, ValueT* p) { return scm_car(vm, scm_cdadr(vm, p)); }
ValueT* scm_caddar(VM* vm, ValueT* p) { return scm_car(vm, scm_cddar(vm, p)); }
ValueT* scm_cadddr(VM* vm, ValueT* p) { return scm_car(vm, scm_cdddr(vm, p)); }
ValueT* scm_cdaaar(VM* vm, ValueT* p) { return scm_cdr(vm, scm_caaar(vm, p)); }
ValueT* scm_cdaadr(VM* vm, ValueT* p) { return scm_cdr(vm, scm_caadr(vm, p)); }
ValueT* scm_cdadar(VM* vm, ValueT* p) { return scm_cdr(vm, scm_cadar(vm, p)); }
ValueT* scm_cdaddr(VM* vm, ValueT* p) { return scm_cdr(vm, scm_caddr(vm, p)); }
ValueT* scm_cddaar(VM* vm, ValueT* p) { return scm_cdr(vm, scm_cdaar(vm, p)); }
ValueT* scm_cddadr(VM* vm, ValueT* p) { return scm_cdr(vm, scm_cdadr(vm, p)); }
ValueT* scm_cdddar(VM* vm, ValueT* p) { return scm_cdr(vm, scm_cddar(vm, p)); }
ValueT* scm_cddddr(VM* vm, ValueT* p) { return scm_cdr(vm, scm_cdddr(vm, p)); }

int scm_list_len(VM* vm, ValueT* list)
{
  (void)vm;
  int n = 0;
  ValueT* p = list;
  while (!isnull(p))
  {
    if (!ispair(p))
    {
      typeerr(vm, p, "a proper list");
    }
    n++;
    p = Scdr(p);
  }
  return n;
}

int scm_proper_list_len(VM* vm, ValueT* list)
{
  (void)vm;
  int n = 0;
  ValueT* p = list;
  for (;;)
  {
    if (isnull(p))
    {
      return n;
    }
    if (!ispair(p))
    {
      return -1;
    }
    p = Scdr(p);
    n++;
  }
}

ValueT* scm_list_ref(VM* vm, ValueT* list, int i)
{
  (void)vm;
  ValueT* p = list;
  while (i-- > 0)
  {
    if (!ispair(p))
    {
      apierr(vm, "list index out of range");
    }
    p = Scdr(p);
  }
  if (isnull(p))
  {
    apierr(vm, "list index out of range");
  }
  return Scar(p);
}

// ---------- list search ----------

// First pair in `list` whose car satisfies `eq`; #f when there is none.
static ValueT* memfind(VM* vm, ValueT* obj, ValueT* list, bool (*eq)(ValueT*, ValueT*))
{
  for (ValueT* p = list; p && !isnull(p); p = Scdr(p))
  {
    if (!ispair(p))
    {
      typeerr(vm, p, "pair");
      return NULL;
    }
    if (eq(obj, Scar(p)))
    {
      return p;
    }
  }
  return Sfalseref;
}

// First element pair of `alist` whose car satisfies `eq`; #f when there is
// none.  Every element of the list must be a pair.
static ValueT* assocfind(VM* vm, ValueT* key, ValueT* alist, bool (*eq)(ValueT*, ValueT*))
{
  for (ValueT* p = alist; p && !isnull(p); p = Scdr(p))
  {
    if (!ispair(p))
    {
      typeerr(vm, p, "pair");
      return NULL;
    }
    ValueT* entry = Scar(p);
    if (!ispair(entry))
    {
      typeerr(vm, entry, "pair");
      return NULL;
    }
    if (eq(key, Scar(entry)))
    {
      return entry;
    }
  }
  return Sfalseref;
}

ValueT* scm_assq(VM* vm, ValueT* key, ValueT* alist)  { return assocfind(vm, key, alist, SCM::eqp); }
ValueT* scm_assv(VM* vm, ValueT* key, ValueT* alist)  { return assocfind(vm, key, alist, SCM::eqvp); }
ValueT* scm_assoc(VM* vm, ValueT* key, ValueT* alist) { return assocfind(vm, key, alist, SCM::equalp); }
ValueT* scm_memq(VM* vm, ValueT* obj, ValueT* list)   { return memfind(vm, obj, list, SCM::eqp); }
ValueT* scm_memv(VM* vm, ValueT* obj, ValueT* list)   { return memfind(vm, obj, list, SCM::eqvp); }
ValueT* scm_member(VM* vm, ValueT* obj, ValueT* list) { return memfind(vm, obj, list, SCM::equalp); }

// ---------- constructors ----------

ValueT scm_make_int(VM* vm, scm_int x)
{
  ValueT v;
  setnumi(&v, x);
  return v;
}

ValueT scm_make_float(VM* vm, scm_float x)
{
  ValueT v;
  setnumreal(&v, x);
  return v;
}

ValueT scm_make_bool(VM* vm, bool b)
{
  return b ? *Strueref : *Sfalseref;
}

ValueT scm_make_char(VM* vm, scm_char c)
{
  ValueT v;
  setchar(&v, (uchar)c);
  return v;
}

ValueT scm_make_string(VM* vm, const char* s)
{
  return scm_make_string(vm, s, (int)strlen(s));
}

ValueT scm_make_string(VM* vm, const char* s, int len)
{
  ValueT v;
  setstr(&v, vm->strintern(s, len));
  return v;
}

ValueT scm_make_symbol(VM* vm, const char* s)
{
  return scm_make_symbol(vm, s, (int)strlen(s));
}

ValueT scm_make_symbol(VM* vm, const char* s, int len)
{
  ValueT v;
  setsym(&v, Intern(vm)->internsym(s, len));
  return v;
}

ValueT scm_make_vector(VM* vm, int n)
{
  ValueT v;
  setarray(&v, Sr2(vm, ArrayObj, vm, n));
  return v;
}

ValueT scm_make_list(VM* vm, ValueT* items, int n)
{
  Sgcvar1(vm, out);
  for (int i = n - 1; i >= 0; i--)
    *out = scm_make_pair(vm, &items[i], out);
  return *out;
}

ValueT scm_make_pair(VM* vm, ValueT* a, ValueT* b)
{
  ValueT v;
  setpair(&v, SCM::cons(vm, a, b));
  return v;
}

ValueT scm_make_table(VM* vm)
{
  ValueT v;
  sethashtable(&v, Sr1(vm, HashTableObj, vm));
  return v;
}

void scm_vector_set(VM* vm, ValueT* vec, int i, ValueT v)
{
  if (!isarray(vec))
  {
    typeerr(vm, vec, "vector");
    return;
  }
  ArrayObj* arr = arrayref(vec);
  if (i < 0 || i >= arr->arrayn())
  {
    apierr(vm, "vector index %d out of range", i);
  }
  arr->set(i, &v);
}

ValueT scm_vector_ref(VM* vm, ValueT* vec, int i)
{
  if (!isarray(vec))
  {
    typeerr(vm, vec, "vector");
    return *Svoidref;
  }
  ArrayObj* arr = arrayref(vec);
  if (i < 0 || i >= arr->arrayn())
  {
    apierr(vm, "vector index %d out of range", i);
  }
  return *arr->get(i);
}

int scm_vector_len(VM* vm, ValueT* vec)
{
  if (!isarray(vec))
  {
    typeerr(vm, vec, "vector");
    return 0;
  }
  return arrayref(vec)->arrayn();
}

void scm_table_set(VM* vm, ValueT* tbl, ValueT* key, ValueT val)
{
  if (!ishashtable(tbl))
  {
    typeerr(vm, tbl, "hash-table");
    return;
  }
  hashtableref(tbl)->set(vm, key, &val);
}

ValueT scm_table_ref(VM* vm, ValueT* tbl, ValueT* key)
{
  if (!ishashtable(tbl))
  {
    typeerr(vm, tbl, "hash-table");
    return *Svoidref;
  }
  HashTableObj* t = hashtableref(tbl);
  ValueT* slot = t->get(key);
  if (!slot || isundefined(slot))
  {
    apierr(vm, "key not found");
  }
  return *slot;
}

ValueT scm_table_get(VM* vm, ValueT* tbl, ValueT* key)
{
  if (!ishashtable(tbl))
  {
    typeerr(vm, tbl, "hash-table");
    return *Snullref;
  }
  HashTableObj* t = hashtableref(tbl);
  ValueT* slot = t->get(key);
  if (!slot || isundefined(slot))
  {
    return *Snullref;
  }
  return *slot;
}

// ---------- error ----------

void scm_error(VM* vm, const char* fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  const char* err = apierrv(vm, fmt, ap);
  va_end(ap);
  throw err;
}

// ---------- VM entry ----------

VM* scm_create_vm(ScmAlloc a, void* ud)
{
  int gsize = sizeof(GlobalVM);
  void* mem = a(ud, NULL, 0, gsize);
  if (!mem)
    return NULL;
  GlobalVM* g = NULL;
  TRY {
    g = new (mem) GlobalVM(a, ud);
  }
  CATCH(err) {
    a(ud, mem, gsize, 0);  /* release the raw block before propagating */
    throw;
  }
  return g->mainstk();
}

void scm_destroy_vm(VM* vm)
{
  GlobalVM* g = vm->g;
  ScmAlloc a = g->getfrealloc();
  void* ud = g->getallocud();
  g->getobjgroup()->releaseall();    /* free all runtime objects; pairs flow back into the cache */
  g->getcachegroup()->fullsweep();   /* release the cache afterwards, including those just returned */
  g->~GlobalVM();                    /* run member destructors (intern table, genv, ...) */
  a(ud, g, sizeof(GlobalVM), 0);     /* free the GlobalVM itself via its allocator */
}

// ---------- garbage collection ----------

void scm_gc_collect(VM* vm)
{
  G(vm)->getgc()->fullgc();
}

long scm_gc_live_bytes(VM* vm)
{
  return G(vm)->getgc()->debt();
}

// ---------- host library registration & eval ----------

void scm_register_lib(VM* vm, const RegCProc* funcs)
{
  regcfunc(vm, funcs);
}

ValueT scm_make_native_proc(VM* vm, const RegCProc& def)
{
  ValueT nmsym;
  SymPtr sym = G(vm)->getintern()->internsym(def.name, &nmsym);
  ValueT v;
  setnativeproc(&v, Sr5(vm, NativeProcObj, sym, def.cf, def.argnum,
      def.argrest, def.argcursor));
  return v;
}

ValueT scm_eval_string(VM* vm, const char* s, int len)
{
  /* evalstr() needs a NUL-terminated source; len may come from a wire
     buffer without a terminator, so copy locally. */
  char* src = (char*)malloc(len + 1);
  if (!src)
    throw "OutOfMemory";
  memcpy(src, s, len);
  src[len] = '\0';
  ValueT res;
  try {
    res = vm->evalstr(src);
  } catch (...) {
    free(src);
    throw;
  }
  free(src);
  return res;
}

static std::string wrapbody(const char* s, int len)
{
  /* one (begin ...) form; the newline before ")" keeps a trailing
     "; comment" from eating the closing paren */
  std::string wrapped = "(begin ";
  wrapped.append(s, len);
  wrapped += "\n)";
  return wrapped;
}

ValueT scm_compile(VM* vm, const char* s, int len)
{
  std::string wrapped = wrapbody(s, len);
  return vm->compile(wrapped.c_str(), s);
}

ValueT scm_compile(VM* vm, ValueT* env, const char* s, int len)
{
  Assert(vm, env != NULL && ishashtable(env), "compile: env is not a hash-table");
  Assert(vm, hashtableref(env) != G(vm)->getgenv(), "compile: env cannot be the global env");
  Sgcvar1(vm, mt);
  sethashtable(mt, Sr1(vm, HashTableObj, vm));
  hashtableref(mt)->set(vm, &G(vm)->indexmeta, G(vm)->getgenvref());
  hashtableref(env)->setmetatable(mt);
  std::string wrapped = wrapbody(s, len);
  return vm->compile(wrapped.c_str(), s, env);
}

bool scm_apply(VM* vm, ValueT* fn, ValueT** argv, int argc, ValueT* out)
{
  return G(vm)->pcall(fn, argv, argc, out);
}

void scm_set_rng_seed(VM* vm, scm_uint seed)
{
  G(vm)->randstate = seed;
}

// ---------- global registry ----------

void scm_registry_set(VM* vm, const char* name, ValueT v)
{
  Sgcvar1(vm, key);
  *key = scm_make_string(vm, name, (int)strlen(name));
  hashtableref(&G(vm)->registry)->set(vm, key, &v);
}

ValueT scm_registry_get(VM* vm, const char* name)
{
  Sgcvar1(vm, key);
  *key = scm_make_string(vm, name, (int)strlen(name));
  ValueT* v = hashtableref(&G(vm)->registry)->get(key);
  return v ? *v : *Snullref;  /* null when absent */
}

void scm_registry_unset(VM* vm, const char* name)
{
  Sgcvar1(vm, key);
  *key = scm_make_string(vm, name, (int)strlen(name));
  hashtableref(&G(vm)->registry)->set(vm, key, Snullref);  /* stores null to clear the slot */
}

// ---------- global variables ----------

void scm_set_global(VM* vm, const char* name, ValueT v)
{
  Sgcvar2(vm, symv, val);
  *val = v;
  SymPtr sym = Intern(vm)->internsym(name, (int)strlen(name));
  setsym(symv, sym);                    /* keep the sym alive across any GC inside set */
  GEnv(vm)->set(vm, symv, val);
}

ValueT scm_get_global(VM* vm, const char* name)
{
  Sgcvar1(vm, symv);
  SymPtr sym = Intern(vm)->internsym(name, (int)strlen(name));
  setsym(symv, sym);
  ValueT* slot = GEnv(vm)->get(symv);
  ValueT v;
  if (slot) v = *slot; else setundefined(&v);
  return isundefined(&v) ? *Snullref : v;  /* null when not defined, like the registry API */
}

void scm_set_global_metatable(VM* vm, ValueT* mt)
{
  G(vm)->getgenv()->setmetatable(mt);
}

// ---------- option args / type names ----------

scm_int scm_opt_int(VM* vm, ValueT* p, scm_int def)
{
  if (!p || isnull(p))
    return def;
  if (!isnumi(p))
  {
    typeerr(vm, p, "integer (or nil)");
    return def;
  }
  return numi(p);
}

bool scm_is_none_or_nil(VM* vm, ValueT* p)
{
  (void)vm;
  return p == NULL || isnull(p);
}

const char* scm_typename(VM* vm, ValueT* p)
{
  (void)vm;
  if (isnumi(p) || isnumreal(p) || isnumbig(p)) return "number";
  if (isstr(p)) return "string";
  if (isboolean(p)) return "boolean";
  if (ischar(p)) return "char";
  if (issym(p)) return "symbol";
  if (ispair(p)) return "pair";
  if (isnull(p)) return "null";
  if (isarray(p)) return "vector";
  if (ishashtable(p)) return "hash-table";
  if (isbytevector(p)) return "bytevector";
  if (isuserdata(p)) return scm_userdata_typename(vm, p);
  if (isclosure(p)) return "closure";
  if (isvaluesobj(p)) return "values";
  if (isvoid(p)) return "void";
  return "unknown";
}

// ---------- lightuserdata (tagged raw pointer; no payload, no GC) ----------

ValueT scm_make_lightuserdata(VM* vm, void* p)
{
  (void)vm;
  ValueT out;
  setlightuserdata(&out, p);
  return out;
}

bool scm_is_lightuserdata(VM* vm, ValueT* p)
{
  (void)vm;
  return islightuserdata(p);
}

void* scm_to_lightuserdata(VM* vm, ValueT* p)
{
  if (!p || !islightuserdata(p))
  {
    typeerr(vm, p, "lightuserdata");
    return NULL;
  }
  return lightuserdataptr(p);
}

// ---------- full userdata (GC-owned pointer with destructor + metatable) ----------

ValueT scm_make_userdata(VM* vm, void* p, UserDataDtor dtor)
{
  ValueT out;
  setuserdata(&out, Sr2(vm, UserDataObj, p, dtor));
  return out;
}

bool scm_is_userdata(VM* vm, ValueT* p)
{
  (void)vm;
  return p && isuserdata(p);
}

void* scm_to_userdata(VM* vm, ValueT* p)
{
  if (!p || !isuserdata(p))
  {
    typeerr(vm, p, "userdata");
    return NULL;
  }
  return userdataref(p)->ptr;
}

ValueT scm_new_usermetatable(VM* vm, const char* name)
{
  ValueT v = scm_registry_get(vm, name);
  if (ishashtable(&v)) return v;  /* already registered */
  ValueT mt = scm_make_table(vm);
  Sgcvar1(vm, keep);
  *keep = mt;  /* protect across the string allocations below */
  ValueT namekey, nameval;
  setstr(&namekey, vm->strintern("__name", 6));
  setstr(&nameval, vm->strintern(name, (int)strlen(name)));
  hashtableref(keep)->set(vm, &namekey, &nameval);
  scm_registry_set(vm, name, mt);
  return mt;
}

ValueT scm_get_usermetatable(VM* vm, const char* name)
{
  return scm_registry_get(vm, name);
}

void scm_set_userdata_metatable(VM* vm, ValueT* ud, ValueT* mt)
{
  if (!ud || !isuserdata(ud)) { typeerr(vm, ud, "userdata"); return; }
  UserDataObj* o = userdataref(ud);
  if (mt && (isnull(mt) || isundefined(mt))) setnull(&o->metatable);
  else if (mt) o->metatable = *mt;
  else setnull(&o->metatable);
  GC(vm)->checkBarrier(o);  /* old-to-new ref: inform the write barrier */
}

ValueT scm_get_userdata_metatable(VM* vm, ValueT* ud)
{
  if (!ud || !isuserdata(ud)) { typeerr(vm, ud, "userdata"); return *Snullref; }
  return userdataref(ud)->metatable;
}

void scm_set_uservalue(VM* vm, ValueT* ud, ValueT* val)
{
  if (!ud || !isuserdata(ud)) { typeerr(vm, ud, "userdata"); return; }
  UserDataObj* o = userdataref(ud);
  if (!val || isnull(val) || isundefined(val)) setnull(&o->uservalue);
  else o->uservalue = *val;
  GC(vm)->checkBarrier(o);
}

ValueT scm_get_uservalue(VM* vm, ValueT* ud)
{
  if (!ud || !isuserdata(ud)) { typeerr(vm, ud, "userdata"); return *Snullref; }
  return userdataref(ud)->uservalue;
}

// Compare by identity: the userdata's metatable must be the very same object
// as registry[name].  SCM::eqp compares ref types by refp() pointer identity
// (vm.cpp:1046).
static void* userdata_test_by_name(VM* vm, ValueT* p, const char* name)
{
  if (!p || !isuserdata(p)) return NULL;
  ValueT want = scm_registry_get(vm, name);
  if (!ishashtable(&want)) return NULL;
  UserDataObj* ud = userdataref(p);
  if (isnull(&ud->metatable)) return NULL;
  return SCM::eqp(&ud->metatable, &want) ? ud->ptr : NULL;
}

void* scm_test_userdata(VM* vm, ValueT* p, const char* name)
{
  return userdata_test_by_name(vm, p, name);
}

void* scm_check_userdata(VM* vm, ValueT* p, const char* name)
{
  void* r = userdata_test_by_name(vm, p, name);
  if (!r) typeerr(vm, p, name);
  return r;
}

const char* scm_userdata_typename(VM* vm, ValueT* p)
{
  if (p && isuserdata(p))
  {
    UserDataObj* ud = userdataref(p);
    if (ishashtable(&ud->metatable))
    {
      ValueT namekey;
      setstr(&namekey, vm->strintern("__name", 6));
      ValueT* slot = hashtableref(&ud->metatable)->get(&namekey);
      if (slot && isstr(slot)) return strref(slot)->str;
    }
  }
  return "userdata";
}

// ---------- value -> string ----------

const char* scm_tostring(VM* vm, ValueT* p, int* len)
{
  /* protect the temp port from GC while writing (API boundary; GC may run at any point) */
  Sgcvar1(vm, outv);
  setoport(outv, Sr1(vm, OutputPortStrObj, vm));
  OutputPortStrObj* out = oportstrref(outv);
  out->write(vm, p);

  Sgcvar1(vm, sv);
  *sv = scm_make_string(vm, out->strbuf.buf, out->strbuf.count);
  /* keep the result alive across GC:
     the returned pointer stays valid until the next scm_tostring call overwrites it */
  scm_registry_set(vm, "~tostring", *sv);
  if (len)
    *len = strref(sv)->len;
  return strref(sv)->str;
}

// ---------- debugger (Phase 2) ----------

void scm_sethook(VM* vm, ScmHookFn fn, int mask, int count)
{
  if (fn == NULL)
    mask = 0;
  SCMDebug::sethook(vm, fn, mask, count);
}

ScmHookFn scm_gethook(VM* vm)
{
  return vm->debug.hook;
}

int scm_gethookmask(VM* vm)
{
  return vm->debug.mask;
}

int scm_gethookcount(VM* vm)
{
  return vm->debug.basecount;
}

bool scm_getstack(VM* vm, int level, scm_Debug* ar)
{
  return SCMDebug::getstack(vm, level, ar);
}

int scm_localcount(VM* vm, const scm_Debug* ar)
{
  (void)vm;
  return SCMDebug::localcount(ar->i_frm);
}

bool scm_getlocal(VM* vm, const scm_Debug* ar, int n, const char** name, ValueT* out)
{
  (void)vm;
  if (n < 0 || n >= SCMDebug::localcount(ar->i_frm))
    return false;
  ValueT nm;
  SCMDebug::localname(ar->i_frm, n, &nm);
  *name = Ssstr(symref(&nm));
  SCMDebug::getlocal(ar->i_frm, n, out);
  return true;
}

bool scm_setlocal(VM* vm, const scm_Debug* ar, int n, ValueT* value)
{
  (void)vm;
  if (n < 0 || n >= SCMDebug::localcount(ar->i_frm))
    return false;
  SCMDebug::setlocal(ar->i_frm, n, value);
  return true;
}

int scm_outercount(VM* vm, const scm_Debug* ar)
{
  (void)vm;
  return SCMDebug::outercount(ar->i_frm);
}

bool scm_getouter(VM* vm, const scm_Debug* ar, int n, const char** name, ValueT* out)
{
  (void)vm;
  if (n < 0 || n >= SCMDebug::outercount(ar->i_frm))
    return false;
  ValueT nm;
  SCMDebug::outername(ar->i_frm, n, &nm);
  *name = Ssstr(symref(&nm));
  SCMDebug::getouter(ar->i_frm, n, out);
  return true;
}

bool scm_setouter(VM* vm, const scm_Debug* ar, int n, ValueT* value)
{
  (void)vm;
  if (n < 0 || n >= SCMDebug::outercount(ar->i_frm))
    return false;
  SCMDebug::setouter(ar->i_frm, n, value);
  return true;
}

ValueT scm_traceback(VM* vm, const char* msg)
{
  Lbuffer buf(vm);
  if (msg != NULL)
  {
    buf.put(msg);
    buf.put('\n');
  }
  SCMDebug::traceback(vm, &buf);
  ValueT out;
  setstr(&out, G(vm)->ninstrintern(buf.buf, buf.count));
  return out;
}

} // namespace Scheme
