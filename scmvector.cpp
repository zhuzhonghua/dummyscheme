#include "vm.h"
#include "scmvector.h"

namespace Scheme {

static ValueT scm_stub_make_vector(VM* vm, ValueT* p, ValueTArgs* args)
{
  AssertArg(vm, isnumi(p), "make-vector", p, "not a number");

  int n = numi(p);

  ValueT out;
  ValueT* fill = scm_args_next(vm, args);
  if (fill == NULL)
  {
    ArrayObj* arr = NULL;
    setarray(&out, arr = Sr2(vm, ArrayObj, vm, n));

    for (int i = 0; i < n; i++)
      arr->set(i, Sundefined);
  }
  else
  {
    AssertArg(vm, scm_args_empty(args), "make-vector", fill, "too many arguments");

    ArrayObj* arr = NULL;
    setarray(&out, arr = Sr2(vm, ArrayObj, vm, n));

    for (int i = 0; i < n; i++)
      arr->set(i, fill);
  }

  return out;
}

static ValueT scm_stub_vector(VM* vm, ValueTArgs* args)
{
  int count = scm_args_count(vm, args);
  ValueT out;
  if (count == 0)
    setarray(&out, Sr0(vm, ArrayObj));

  else
  {
    ArrayObj* arr = NULL;
    setarray(&out, arr = Sr2(vm, ArrayObj, vm, count));

    int i = 0;
    ValueT* p;
    while ((p = scm_args_next(vm, args)) != NULL)
      arr->set(i++, p);
  }

  return out;
}

static ValueT scm_stub_vector_ref(VM* vm, ValueT* vec, ValueT* idx)
{
  AssertArg(vm, isarray(vec), "vector-ref", vec, "not a vector");
  AssertArg(vm, isnumi(idx), "vector-ref", idx, "not a number");

  ArrayObj* arr = arrayref(vec);
  int i = numi(idx);
  Assert(vm, i < arr->array.n,
         "vector-ref: index %d is beyond bounds of array: %d",
         i,
         arr->array.n);

  return arr->get(i);
}

static ValueT scm_stub_vector_length(VM* vm, ValueT* vec)
{
  AssertArg(vm, isarray(vec), "vector-length", vec, "not a vector");

  ArrayObj* arr = arrayref(vec);
  ValueT out;
  setnumi(&out, arr->array.n);

  return out;
}

static ValueT scm_stub_vector_set(VM* vm, ValueT* vec, ValueT* idx, ValueT* obj)
{
  AssertArg(vm, isarray(vec), "vector-set!", vec, " not a vector");
  AssertArg(vm, isnumi(idx), "vector-set!", idx, " not a number");
  ArrayObj* arr = arrayref(vec);
  AssertArg(vm, !arr->isimmutable(), "vector-set!", vec, " immutable");
  int i = numi(idx);
  Assert(vm, i < arr->array.n,
         "vector-set!: index %d is beyond bounds of array: %d",
         i,
         arr->array.n);
  arr->set(i, obj);
  return Svoidref;
}


static ValueT scm_stub_vector_fill(VM* vm, ValueT* vec, ValueT* obj)
{
  AssertArg(vm, isarray(vec), "vector-set!", vec, "not a vector");

  ArrayObj* arr = arrayref(vec);
  for (int i = 0; i < arr->array.n; i++)
    arr->set(i, obj);

  return Svoidref;
}

/* ---- bytevector ---- */

static int byteval(VM* vm, ValueT* v, const char* op)
{
  AssertArg(vm, isnumi(v), op, v, " not an integer");
  int n = numi(v);
  AssertArg(vm, n >= 0 && n <= 255, op, v, " byte value out of range 0..255");
  return n;
}

static ValueT scm_stub_bytevectorp(VM* vm, ValueT* p)
{
  return frombool(isbytevector(p));
}

static ValueT scm_stub_make_bytevector(VM* vm, ValueT* p, ValueTArgs* args)
{
  static const char* METHOD = "make-bytevector";
  AssertArg(vm, isnumi(p), METHOD, p, " not an integer");
  int n = numi(p);
  AssertArg(vm, n >= 0, METHOD, p, " negative length");
  int fill = 0;
  ValueT* fillv = scm_args_next(vm, args);
  if (fillv != NULL)
  {
    AssertArg(vm, scm_args_empty(args), METHOD, fillv, " too many arguments");
    fill = byteval(vm, fillv, METHOD);
  }
  StrObj* bv = G(vm)->newbytevector(n);
  for (int i = 0; i < n; i++)
    bv->str[i] = (byte)fill;
  ValueT out;
  setbytevector(&out, bv);
  return out;
}

static ValueT scm_stub_bytevector(VM* vm, ValueTArgs* args)
{
  static const char* METHOD = "bytevector";
  int count = scm_args_count(vm, args);
  StrObj* bv = G(vm)->newbytevector(count);
  int i = 0;
  ValueT* p;
  while ((p = scm_args_next(vm, args)) != NULL)
  {
    byteval(vm, p, METHOD);
    bv->str[i++] = (byte)numi(p);
  }
  ValueT out;
  setbytevector(&out, bv);
  return out;
}

static ValueT scm_stub_bytevector_length(VM* vm, ValueT* p)
{
  AssertArg(vm, isbytevector(p), "bytevector-length", p, " not a bytevector");
  ValueT out;
  setnumi(&out, bytevectorref(p)->len);
  return out;
}

static ValueT scm_stub_bytevector_u8_ref(VM* vm, ValueT* p, ValueT* k)
{
  static const char* METHOD = "bytevector-u8-ref";
  AssertArg(vm, isbytevector(p), METHOD, p, " not a bytevector");
  AssertArg(vm, isnumi(k), METHOD, k, " not an integer");
  StrObj* bv = bytevectorref(p);
  int i = numi(k);
  AssertArg(vm, i >= 0 && i < bv->len, METHOD, k, " index out of range");
  ValueT out;
  setnumi(&out, bv->str[i]);
  return out;
}

static ValueT scm_stub_bytevector_u8_set(VM* vm, ValueT* p, ValueT* k, ValueT* v)
{
  static const char* METHOD = "bytevector-u8-set!";
  AssertArg(vm, isbytevector(p), METHOD, p, " not a bytevector");
  AssertArg(vm, isnumi(k), METHOD, k, " not an integer");
  StrObj* bv = bytevectorref(p);
  int i = numi(k);
  AssertArg(vm, i >= 0 && i < bv->len, METHOD, k, " index out of range");
  bv->str[i] = (byte)byteval(vm, v, METHOD);
  return Svoidref;
}

static ValueT scm_stub_bytevector_eq(VM* vm, ValueT* p, ValueTArgs* args)
{
  static const char* METHOD = "bytevector=?";
  AssertArg(vm, isbytevector(p), METHOD, p, " not a bytevector");
  StrObj* prev = bytevectorref(p);
  ValueT* v;
  while ((v = scm_args_next(vm, args)) != NULL)
  {
    AssertArg(vm, isbytevector(v), METHOD, v, " not a bytevector");
    if (!bytevectorref(v)->equalp(prev))
      return *Sfalseref;
    prev = bytevectorref(v);
  }
  return *Strueref;
}

static int bytevector_indexarg(VM* vm, ValueTArgs* args, int len, int deflt, const char* op)
{
  ValueT* v0 = scm_args_next(vm, args);
  if (v0 == NULL) return deflt;
  AssertArg(vm, isnumi(v0), op, v0, " not an integer");
  int i = numi(v0);
  AssertArg(vm, i >= 0 && i <= len, op, v0, " index out of range");
  return i;
}

static ValueT scm_stub_bytevector_copy(VM* vm, ValueT* p, ValueTArgs* args)
{
  static const char* METHOD = "bytevector-copy";
  AssertArg(vm, isbytevector(p), METHOD, p, " not a bytevector");
  StrObj* bv = bytevectorref(p);
  int start = bytevector_indexarg(vm, args,  bv->len, 0, METHOD);
  int end = bytevector_indexarg(vm, args, bv->len, bv->len, METHOD);
  AssertArg(vm, start <= end, METHOD, p, " start > end");
  StrObj* nbv = G(vm)->newbytevector(end - start);
  memcpy(nbv->str, bv->str + start, end - start);
  ValueT out;
  setbytevector(&out, nbv);
  return out;
}

static ValueT scm_stub_bytevector_copy_to(VM* vm, ValueT* to, ValueT* at, ValueT* from, ValueTArgs* args)
{
  static const char* METHOD = "bytevector-copy!";
  AssertArg(vm, isbytevector(to), METHOD, to, " not a bytevector");
  AssertArg(vm, isnumi(at), METHOD, at, " not an integer");
  AssertArg(vm, isbytevector(from), METHOD, from, " not a bytevector");
  StrObj* dst = bytevectorref(to);
  StrObj* src = bytevectorref(from);
  int start = bytevector_indexarg(vm, args,  src->len, 0, METHOD);
  int end = bytevector_indexarg(vm, args, src->len, src->len, METHOD);
  AssertArg(vm, start <= end, METHOD, from, " start > end");
  int atv = numi(at);
  AssertArg(vm, atv >= 0 && atv + (end - start) <= dst->len, METHOD, at, " target range out of bounds");
  memmove(dst->str + atv, src->str + start, end - start);
  return Svoidref;
}

static ValueT scm_stub_bytevector_append(VM* vm, ValueTArgs* args)
{
  static const char* METHOD = "bytevector-append";
  ValueTArgs scan = *args;
  int total = 0;
  ValueT* p;
  while ((p = scm_args_next(vm, &scan)) != NULL)
  {
    AssertArg(vm, isbytevector(p), METHOD, p, " not a bytevector");
    total += bytevectorref(p)->len;
  }
  StrObj* bv = G(vm)->newbytevector(total);
  int off = 0;
  while ((p = scm_args_next(vm, args)) != NULL)
  {
    StrObj* src = bytevectorref(p);
    memcpy(bv->str + off, src->str, src->len);
    off += src->len;
  }
  ValueT out;
  setbytevector(&out, bv);
  return out;
}

static ValueT scm_stub_utf8_to_string(VM* vm, ValueT* p, ValueTArgs* args)
{
  static const char* METHOD = "utf8->string";
  AssertArg(vm, isbytevector(p), METHOD, p, " not a bytevector");
  StrObj* bv = bytevectorref(p);
  int start = bytevector_indexarg(vm, args,  bv->len, 0, METHOD);
  int end = bytevector_indexarg(vm, args, bv->len, bv->len, METHOD);
  AssertArg(vm, start <= end, METHOD, p, " start > end");
  ValueT out;
  setstr(&out, G(vm)->strintern((const char*)bv->str + start, end - start));
  return out;
}

static ValueT scm_stub_string_to_utf8(VM* vm, ValueT* p, ValueTArgs* args)
{
  static const char* METHOD = "string->utf8";
  AssertArg(vm, isstr(p), METHOD, p, " not a string");
  StrObj* s = strref(p);
  int start = bytevector_indexarg(vm, args,  s->len, 0, METHOD);
  int end = bytevector_indexarg(vm, args, s->len, s->len, METHOD);
  AssertArg(vm, start <= end, METHOD, p, " start > end");
  StrObj* bv = G(vm)->newbytevector(end - start);
  memcpy(bv->str, s->str + start, end - start);
  ValueT out;
  setbytevector(&out, bv);
  return out;
}

void SCMVector::init(VM* vm)
{
  const RegCProc vec[] = {
    RegCProc("vector", scm_stub_vector),
    RegCProc("make-vector", scm_stub_make_vector),
    RegCProc("vector-set!", scm_stub_vector_set),
    RegCProc("vector-fill!", scm_stub_vector_fill),
    RegCProc("vector-ref", scm_stub_vector_ref),
    RegCProc("vector-length", scm_stub_vector_length),
    RegCProc("bytevector?", scm_stub_bytevectorp),
    RegCProc("make-bytevector", scm_stub_make_bytevector),
    RegCProc("bytevector", scm_stub_bytevector),
    RegCProc("bytevector-length", scm_stub_bytevector_length),
    RegCProc("bytevector-u8-ref", scm_stub_bytevector_u8_ref),
    RegCProc("bytevector-u8-set!", scm_stub_bytevector_u8_set),
    RegCProc("bytevector=?", scm_stub_bytevector_eq),
    RegCProc("bytevector-copy", scm_stub_bytevector_copy),
    RegCProc("bytevector-copy!", scm_stub_bytevector_copy_to),
    RegCProc("bytevector-append", scm_stub_bytevector_append),
    RegCProc("utf8->string", scm_stub_utf8_to_string),
    RegCProc("string->utf8", scm_stub_string_to_utf8),
    RegCProc(NULL, -1),
  };
  regcfunc(vm, vec);
}

};
