#pragma once

#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <cstddef>
#include <cfloat>
#include <cmath>
#include <cctype>
#include <ctime>
#include <climits>
#include <algorithm>
#include <new>

#if defined(__cplusplus) && __cplusplus >= 201703L
#include <charconv>
#define HAS_TO_CHARS 1
#endif

#if defined(_WIN32)
#define SCM_PLATFORM_WINDOWS 1
#elif defined(__EMSCRIPTEN__)
#define SCM_PLATFORM_WASM 1
#elif defined(__APPLE__)
#define SCM_PLATFORM_APPLE 1
#elif defined(__linux__)
#define SCM_PLATFORM_LINUX 1
#endif

#if defined(SCM_PLATFORM_WINDOWS)
#include <io.h>
#include <conio.h>
#elif defined(SCM_PLATFORM_APPLE) || defined(SCM_PLATFORM_LINUX)
#include <unistd.h>
#include <poll.h>
#endif

#include "scmdebug.h"

namespace Scheme {

//#define SCHEME_STD_R4RS

/* Allocator contract (realloc semantics):
   a(ud, NULL, 0, n)     -> allocate n bytes
   a(ud, ptr, osize, n)  -> resize the block at ptr from osize to n bytes
   a(ud, ptr, osize, 0)  -> free the block at ptr
   ud is an opaque context passed through every call.
   The default allocator ignores ud/osize. */
static void *salloc(void *ud, void *ptr, size_t osize, size_t nsize) {
  (void)ud; (void)osize;
  if (nsize == 0) {
    free(ptr);
    return NULL;
  }
  else
    return realloc(ptr, nsize);
}

#define CASE_I 'i':case 'I'
#define CASE_EXPMARK 'd':case 'D':case 'e':case 'E':case 'f':case 'F':case 'l':case 'L':case 's': case 'S'
#define CASE_AFDIGIT 'a':case 'A':case 'b':case 'B':case 'c':case 'C':case 'd':case 'D':case 'e':case 'E':case 'f':case 'F'
#define CASE_09DIGIT '0':case '1':case '2':case '3':case '4':case '5':case '6':case '7':case '8':case '9'
// isspace
#define CASE_BLANK '\n':case ' ':case '\t':case '\r':case '\0':case '\v':case '\f'

#define hygiene_id_post "hygiene-var"

typedef unsigned int Instruction;
typedef unsigned int uint;
typedef unsigned short ushort;
typedef unsigned char byte;
typedef unsigned char uchar;

#define MAXSHORTLEN 40
#define SYMBOLCASEI

// precompiled code ('<esc>scheme')
#define SCM_SIGNATURE	"\x1bscheme"

typedef uchar scm_char;

#if defined(SCM_PLATFORM_WASM) || defined(__EMSCRIPTEN__)
// wasm32 has 32-bit `long`; the bignum code assumes 64-bit fixnum limbs
typedef long long scm_int;
typedef unsigned long long scm_uint;
#define scm_int_fmt "%lld"
#define SCM_INT_MAX LLONG_MAX
#define SCM_INT_MIN LLONG_MIN
#else
typedef long scm_int;
typedef unsigned long scm_uint;
#define scm_int_fmt "%ld"
#define SCM_INT_MAX LONG_MAX
#define SCM_INT_MIN LONG_MIN
#endif
#define INT_BITS (8*sizeof(scm_int))
#define INT_BITS_HALF (4*sizeof(scm_int))
#define UINT_MASK_LOW 0xFFFFFFFFULL
#define UINT_MASK_HIGH 0xFFFFFFFF00000000ULL
#define UINT_BASE 1000000000ULL // 10^9 (must be < 2^32 for div128by64)
#define UINT_BASE_LEN 9

typedef double scm_float;

#define Debug(x)
#define DebugMem(x)
#define DebugReg(x)
//#define DebugVT
//#define DebugSRule
//#define DebugCCode
//#define DebugQQuote

#define TRY try

#define CATCH(err) catch(const char* err)

#define STR(s) #s

struct ValueT;
class VM;
class GlobalVM;
class HashTableObj;
struct AnnotationObj;
struct AnnoScope;

void Print0(FILE* file, const char* fmt, ...);
void Print(const char* fmt, ...);

#define SCM_ERRBUF_SIZE 1024

void CheckArgFail(VM* vm, const char* op, ValueT* vt, const char* msg);
#define CheckArg(vm, cond, op, vt, msg) \
  ((void)((cond) || (CheckArgFail((vm), (op), (vt), (msg)), 0)))

void CheckCondFail(VM* vm, const char* msg);
#define CheckCond(vm, cond, msg) \
  ((void)((cond) || (CheckCondFail((vm), (msg)), 0)))

/* unconditional error reporting. */
void Error(VM* vm, const char* fmt, ...);
void ErrorVT(VM* vm, ValueT* vt, const char* fmt, ...);

void Serror(const char* fmt, ...);
void Serrorvt(VM* vm, ValueT* vt, const char* fmt, ...);

struct Lbuffer {
  static const int INIT_LEN;

  VM* vm;

  char* buf;
  int size;
  int count;

  Lbuffer(VM* v);
  ~Lbuffer();
  void close();

  void put(char* str) {
    put(str, strlen(str));
  }
  void put(const char* str) {
    put(str, strlen(str));
  }
  void put(char* str, int n) {
    for (int i=0; i<n; i++)
      put(str[i]);
  }
  void put(const char* str, int n) {
    for (int i=0; i<n; i++)
      put(str[i]);
  }

  void put(char c);
  void reset() { count = 0; }
  void reverse() { reverse(0); }
  void reverse(int n) {
    for (int i = n, j = count - 1; i < j; i++, j--) {
      char c = buf[i];
      buf[i] = buf[j];
      buf[j] = c;
    }
  }
};

typedef void * (*ScmAlloc) (void *ud, void *ptr, size_t osize, size_t nsize);

struct ValueT;
struct ValueTArgs;
typedef ValueT (*CProc0)(VM* vm);
typedef ValueT (*CProc1)(VM* vm, ValueT*);
typedef ValueT (*CProc2)(VM* vm, ValueT*, ValueT*);
typedef ValueT (*CProc3)(VM* vm, ValueT*, ValueT*, ValueT*);
typedef ValueT (*CProc4)(VM* vm, ValueT*, ValueT*, ValueT*, ValueT*);
typedef ValueT (*CProc5)(VM* vm, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*);
typedef ValueT (*CProc6)(VM* vm, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*);
typedef ValueT (*CProc7)(VM* vm, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*);
typedef ValueT (*CProc8)(VM* vm, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*);
typedef ValueT (*CProc9)(VM* vm, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*);
typedef ValueT (*CProc10)(VM* vm, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*);

/* Cursor-based variadic stubs: N fixed ValueT* arguments, then the
   remaining arguments are read through scm_args_next. */
typedef ValueT (*CProcVar0)(VM* vm, ValueTArgs* args);
typedef ValueT (*CProcVar1)(VM* vm, ValueT*, ValueTArgs* args);
typedef ValueT (*CProcVar2)(VM* vm, ValueT*, ValueT*, ValueTArgs* args);
typedef ValueT (*CProcVar3)(VM* vm, ValueT*, ValueT*, ValueT*, ValueTArgs* args);
typedef ValueT (*CProcVar4)(VM* vm, ValueT*, ValueT*, ValueT*, ValueT*, ValueTArgs* args);
typedef ValueT (*CProcVar5)(VM* vm, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueTArgs* args);
typedef ValueT (*CProcVar6)(VM* vm, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueTArgs* args);
typedef ValueT (*CProcVar7)(VM* vm, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueTArgs* args);
typedef ValueT (*CProcVar8)(VM* vm, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueTArgs* args);
typedef ValueT (*CProcVar9)(VM* vm, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueT*, ValueTArgs* args);

union CProc {
  CProc0 cp0;
  CProc1 cp1;
  CProc2 cp2;
  CProc3 cp3;
  CProc4 cp4;
  CProc5 cp5;
  CProc6 cp6;
  CProc7 cp7;
  CProc8 cp8;
  CProc9 cp9;
  CProc10 cp10;
  CProcVar0 cv0;
  CProcVar1 cv1;
  CProcVar2 cv2;
  CProcVar3 cv3;
  CProcVar4 cv4;
  CProcVar5 cv5;
  CProcVar6 cv6;
  CProcVar7 cv7;
  CProcVar8 cv8;
  CProcVar9 cv9;
};

struct RefObject;
typedef RefObject* RefPtr;

struct PairObj;
typedef PairObj* PairPtr;

struct StrObj;
typedef StrObj* SymPtr;
typedef StrObj* StrPtr;

typedef StrObj* ByteVectorPtr;

struct HygieneSymObj;
typedef HygieneSymObj* HygieneSymPtr;

struct LambdaObj;
typedef LambdaObj* LambdaPtr;

struct SyntaxObj;
typedef SyntaxObj* SyntaxPtr;

struct ClosureObj;
typedef ClosureObj* ClosurePtr;

struct ContinuationObj;
typedef ContinuationObj* ContinuationPtr;

class ArrayObj;
struct ValuesObj;
class SCompiler;

struct NativeProcObj;

/* Full userdata: a host-owned pointer whose lifetime the VM takes over. */
struct UserDataObj;
// Called once during sweep. Keep it allocation-free: sweep must not re-enter
// the GC.  Deliberately takes no VM*; add it later only if a real need arises.
typedef void (*UserDataDtor)(void* ptr);

struct CallFrame;

/* Type Ref */
#define settyperef(VT, tp, e) ((VT)->v.p = (e), (VT)->t = tp)
#define istype(VT, tp) ((VT)->t == tp)
#define vttype(VT) ((VT)->t)
#define typevt(VT) ((VT)->t)
#define settype(VT, tp) ((VT)->t = tp)
#define refp(VT) ((VT)->v.p)
#define toref(VT, PTR) ((PTR) refp(VT))

/* Ref */
#define setref(VT, e) settyperef(VT, VT_REF, e)
#define isref(VT) ((VT)->t >= VT_REF)

/* Lightuserdata */
#define islightuserdata(VT) istype(VT, VT_LIGHTUSERDATA)
#define setlightuserdata(VT, e) ((VT)->v.p = (RefPtr)(e), (VT)->t = VT_LIGHTUSERDATA)
#define lightuserdataptr(VT) ((void*)(VT)->v.p)

/* Full userdata */
#define isuserdata(VT) istype(VT, VT_REF_USERDATA)
#define setuserdata(VT, e) settyperef(VT, VT_REF_USERDATA, e)
#define userdataref(VT) toref(VT, UserDataObj*)

/* LambdaObj */
#define lambdaref(VT) toref(VT, LambdaObj*)
#define setlambda(VT, e) settyperef(VT, VT_REF_LAMBDA, e)

/* CallFrame */
#define callframeref(VT) toref(VT, CallFrame*)

/* ContinuationObj */
#define iscontinuation(VT) istype(VT, VT_REF_CONTINUATION)
#define setcontinuation(VT, e) settyperef(VT, VT_REF_CONTINUATION, e)
#define continuationref(VT) toref(VT, ContinuationPtr)

/* ClosureObj */
#define isclosure(VT) istype(VT, VT_REF_CLOSURE)
#define setclosure(VT, e) settyperef(VT, VT_REF_CLOSURE, e)
#define closureref(VT) toref(VT, ClosurePtr)

/* PromiseObj */
#define ispromise(VT) istype(VT, VT_REF_PROMISE)
#define setpromise(VT, e) settyperef(VT, VT_REF_PROMISE, e)
#define promiseref(VT) toref(VT, PromiseObj*)

/* BoxObj */
#define isbox(VT) istype(VT, VT_REF_BOX)
#define setbox(VT, e) settyperef(VT, VT_REF_BOX, e)
#define boxref(VT) toref(VT, BoxObj*)

/* HashTableObj */
#define ishashtable(VT) istype(VT, VT_REF_HASH)
#define sethashtable(VT, e) settyperef(VT, VT_REF_HASH, e)
#define hashtableref(VT) toref(VT, HashTableObj*)

/* R7RS bytevector (scheme bytevector), stored as StrObj with bytevector tag */
#define isbytevector(VT) istype(VT, VT_REF_BYTEVECTOR)
#define setbytevector(VT, e) settyperef(VT, VT_REF_BYTEVECTOR, e)
#define bytevectorref(VT) toref(VT, StrPtr)

/* NativeProc */
#define isnativeproc(VT) istype(VT, VT_REF_NATIVE)
#define setnativeproc(VT, f) settyperef(VT, VT_REF_NATIVE, f)
#define nativeprocref(VT) toref(VT, NativeProcObj*)

/* InputPort OutputPort */
#define isiport(VT) istype(VT, VT_REF_IPORT)
#define isoport(VT) istype(VT, VT_REF_OPORT)
#define setiport(VT, e) settyperef(VT, VT_REF_IPORT, e)
#define setoport(VT, e) settyperef(VT, VT_REF_OPORT, e)
#define iportref(VT) toref(VT, InputPortObj*)
#define oportref(VT) toref(VT, OutputPortObj*)
#define oportstrref(VT) toref(VT, OutputPortStrObj*)

/* SymObj Or StrObj */
#define ishygienesym(VT) istype(VT, VT_REF_HYGIENE_SYM)
#define sethygienesym(VT, e) settyperef(VT, VT_REF_HYGIENE_SYM, e)
#define hygienesymref(VT) toref(VT, HygieneSymPtr)

#define issym(VT) istype(VT, VT_REF_SYM)
#define symref(VT) toref(VT, SymPtr)
#define setsym(VT, e) settyperef(VT, VT_REF_SYM, e)

#define vtstr(VT) strref(VT)->str
#define vtstrlen(VT) strref(VT)->len
#define strref(VT) toref(VT, StrPtr)
#define isstr(VT) istype(VT, VT_REF_STR)
#define setstr(VT, e) settyperef(VT, VT_REF_STR, e)

#define Ssstr(VT) ((VT)->str)
#define Sshash(VT) ((VT)->hash)
#define Sslen(VT) ((VT)->len)

/* Pair */
#define PAIR_FOR(p, list) \
  for(ValueT* (p) = (list); !isnull(p); (p) = Scdr(p))

#define ispair(VT) istype(VT, VT_REF_PAIR)
#define pairref(VT) toref(VT, PairPtr)
#define setpair(VT, e) settyperef(VT, VT_REF_PAIR, e)

#define Scdr(VT) (&(pairref(VT)->scdr))
#define Scar(VT) (&(pairref(VT)->scar))
#define Scadr(VT) Scar(Scdr(VT))
#define Scaddr(VT) Scar(Scddr(VT))
#define Scddr(VT) Scdr(Scdr(VT))

/* Array */
#define isarray(VT) istype(VT, VT_REF_ARRAY)
#define arrayref(VT) toref(VT, ArrayObj*)
#define setarray(VT, e) settyperef(VT, VT_REF_ARRAY, e)

/* Values */
#define isvaluesobj(VT) istype(VT, VT_REF_VALUESOBJ)
#define valuesobjref(VT) toref(VT, ValuesObj*)
#define setvaluesobj(VT, e) settyperef(VT, VT_REF_VALUESOBJ, e)

/* SyntaxObj */
#define ismacro(VT) istype(VT, VT_REF_MACRO)
#define setmacro(VT, e) settyperef(VT, VT_REF_MACRO, e)

#define issyntax(VT) istype(VT, VT_REF_SYNTAX)
#define setsyntax(VT, e) settyperef(VT, VT_REF_SYNTAX, e)
#define syntaxref(VT) toref(VT, SyntaxObj*)

#define issyntaxrules(VT) istype(VT, VT_REF_SYNTAX_RULES)
#define setsyntaxrules(VT, e) settyperef(VT, VT_REF_SYNTAX_RULES, e)
#define syntaxrules(VT) toref(VT, SyntaxRules*)

/* Num */
#define isnumber(VT)                                                  \
  (isnumi(VT) || isnumratio(VT) || isnumreal(VT) || isnumcomplex(VT) || isnumbig(VT))

struct NumBigObj;
/* Num Big */
#define isnumbig(VT) istype(VT, VT_REF_NUM_BIG)
#define numbigref(VT) toref(VT, NumBigObj*)
#define setnumbig(VT, e) settyperef(VT, VT_REF_NUM_BIG, e)

/* Num I */
#define setnumi(VT, e) ((VT)->v.num.i = (e),(VT)->t = VT_NUM_INTEGER)
#define numi(VT) (VT)->v.num.i
#define isnumi(VT) istype(VT, VT_NUM_INTEGER)

/* Num Real */
#define setnumreal(VT, e) ((VT)->v.num.r = (e),(VT)->t = VT_NUM_REAL)
#define numreal(VT) (VT)->v.num.r
#define isnumreal(VT) istype(VT, VT_NUM_REAL)

/* Num Ratio */
#define numratioref(VT) toref(VT, NumRatioObj*)
#define setnumratio(VT, e) settyperef(VT, VT_REF_NUM_RATIO, e)
#define isnumratio(VT) istype(VT, VT_REF_NUM_RATIO)
#define numrationu(VT) numratioref(VT)->numerator
#define numratiode(VT) numratioref(VT)->denominator

/* Num Complex */
#define numcomplexref(VT) toref(VT, NumComplexObj*)
#define setnumcomplex(VT, e) settyperef(VT, VT_REF_NUM_COMPLEX, e)
#define isnumcomplex(VT) istype(VT, VT_REF_NUM_COMPLEX)
#define numcomplexreal(VT) numcomplexref(VT)->d[0]
#define numcompleximag(VT) numcomplexref(VT)->d[1]

/* Null */
#define isnull(VT) istype(VT, VT_NULL)
#define setnull(VT) (VT)->reset()

/* Eof */
#define iseof(VT) istype(VT, VT_EOF)

/* True or False */
#define isfalse(VT) istype(VT, VT_FALSE)
#define istrue(VT) istype(VT, VT_TRUE)
#define isboolean(VT) (isfalse(VT) || istrue(VT))

/* Char */
#define SCM_CHAR_MIN 0
#define SCM_CHAR_MAX 255
#define ischar(VT) istype(VT, VT_CHAR)
#define vtchar(VT) (VT)->v.c
#define setchar(VT, e) ((VT)->v.c = (e),(VT)->t = VT_CHAR)

/* undefined */
#define isundefined(VT) istype(VT, VT_UNDEFINED)
#define setundefined(VT) ((VT)->t = VT_UNDEFINED)

#define isvoid(VT) istype(VT, VT_VOID)

#define frombool(STAT) ((STAT) ? Strueref : Sfalseref)

/* AnnotationObj */
#define setannotate(VT, e) settyperef(VT, VT_REF_ANNOTATION, e)
#define isannotate(VT) istype(VT, VT_REF_ANNOTATION)
#define annotateref(VT) toref(VT, AnnotationObj*)
#define annotatevt(VT) (&(annotateref(VT)->vt))
#define annotateline(VT) (annotateref(VT)->line)

/* Const */
#define Strueref (&ValueT::trueref)
#define Sfalseref (&ValueT::falseref)
#define Snullref (&ValueT::nullref)
#define Seofref (&ValueT::eofref)

#define Sundefined (&ValueT::undefined)
#define Svoidref (&ValueT::voidref)

#define Snext (&ValueT::linknext)
#define Sreturn (&ValueT::linkreturn)

#define ishykeyword(VT, VD) (ishygienesym(VT) && hygienesymref(VT)->sym == symref(VD))
#define iskeyword(VT, VD) ((issym(VT) && symref(VT) == symref(VD)) || ishykeyword(VT, VD))

#define iskwdefine(vm, VT) (iskeyword(VT, &G(vm)->definevt))
#define iskwset(vm, VT) (iskeyword(VT, &G(vm)->setvt))
#define iskwbegin(vm, VT) (iskeyword(VT, &G(vm)->beginvt))
#define iskwif(vm, VT) (iskeyword(VT, &G(vm)->ifvt))
#define iskwlambda(vm, VT) (iskeyword(VT, &G(vm)->lambdavt))
#define iskwsyntaxrules(vm, VT) (iskeyword(VT, &G(vm)->syntaxrvt))
#define iskwsyntaxerr(vm, VT) (iskeyword(VT, &G(vm)->syntaxerrvt))
#define iskwdefsyntax(vm, VT) (iskeyword(VT, &G(vm)->defsyntaxvt))
#define iskwellipsis(vm, VT) (iskeyword(VT, &G(vm)->ellipsisvt))
#define iskwdelay(vm, VT) (iskeyword(VT, &G(vm)->delayvt))

#define iskwquote(vm, VT) (iskeyword(VT, &G(vm)->quotevt))
#define iskwqquote(vm, VT) (iskeyword(VT, &G(vm)->qquotevt))
#define iskwuquote(vm, VT) (iskeyword(VT, &G(vm)->uquotevt))
#define iskwuquotes(vm, VT) (iskeyword(VT, &G(vm)->uquotesvt))

enum ValueTEnum {
  VT_UNDEFINED = 0, // internal use
  VT_VOID, // the unspecified value
  VT_NULL, // nil or null
  VT_EOF,
  VT_NUM_INTEGER,
  VT_NUM_REAL,
  VT_FALSE,
  VT_TRUE,
  VT_CHAR,
  VT_LIGHTUSERDATA, /* tagged raw pointer; no payload, not GC-managed */
  VT_REF, /* all types below must be gcref type */
  VT_REF_NUM_RATIO,
  VT_REF_NUM_COMPLEX,
  VT_REF_NUM_BIG,
  VT_REF_STR,
  VT_REF_SYM,
  VT_REF_HYGIENE_SYM,
  VT_REF_PAIR,
  VT_REF_ARRAY,
  VT_REF_VALUESOBJ,
  VT_REF_NATIVE,
  VT_REF_IPORT,
  VT_REF_OPORT,
  VT_REF_LAMBDA,
  VT_REF_CLOSURE,
  VT_REF_PROMISE,
  VT_REF_CONTINUATION,
  VT_REF_MACRO,
  VT_REF_SYNTAX,
  VT_REF_SYNTAX_RULES,
  VT_REF_ANNOTATION,
  VT_REF_STACKSEG,
  VT_REF_FRAMESEG,
  VT_REF_BOX,
  VT_REF_HASH,
  VT_REF_BYTEVECTOR,
  VT_REF_STACK,
  VT_REF_USERDATA, /* GC-owned pointer + destructor; host hands over ownership */
};

union BasicNum {
  scm_int i; // integer
  double r; // real
};

union ValueU {
  RefPtr p;
  BasicNum num;
  uchar c;
};

struct ValueT {
  static ValueT eofref;

  static ValueT nullref;
  static ValueT undefined;
  static ValueT voidref;

  static ValueT trueref;
  static ValueT falseref;

  static ValueT linknext;
  static ValueT linkreturn;

  ValueU v;

  byte t;

  ValueT() { reset(); }
  ValueT(int type) { reset(); t = type; }

  ValueT(const ValueT& rhs) { reset(); t = rhs.t; v = rhs.v; }
  ValueT(ValueT* rhs) { reset(); copy(rhs); }

  const ValueT& operator = (const ValueT& rhs) {
    t = rhs.t; v = rhs.v;
    return *this;
  }
  void copy(ValueT* rhs) { t = rhs->t; v = rhs->v; }
  const ValueT& operator = (ValueT* rhs) { copy(rhs); return *this; }

  void reset() { t = VT_NULL; v.p = NULL; }
private:
  ValueT(bool);
};

#define CONST     0
#define GROUP0BIT 1 // object is put in group0
#define GROUP1BIT 2 // object is put in group1
#define IMMUTABLE 4

#define bitmask(a) (1 << (a))

#define constmask bitmask(CONST)
#define bit0mask bitmask(GROUP0BIT)
#define bit1mask bitmask(GROUP1BIT)
#define immutmask bitmask(IMMUTABLE)

#define GCBITS (bit0mask | bit1mask)

#define setgcmask(bitmask) do {                 \
    bitmask[0] = bit0mask;                      \
    bitmask[1] = bit1mask;} while(0)


#define Check(a) G(vm)->getgc()->trace(a)

#define Visit1(a) virtual void visit(VM* vm) {Check(a);}
#define Visit2(a, b) virtual void visit(VM* vm) {Check(a);Check(b);}
#define Visit3(a, b, c) virtual void visit(VM* vm) {Check(a);Check(b);Check(c);}
#define Visit4(a, b, c, d) virtual void visit(VM* vm) {Check(a);Check(b);Check(c);Check(d);}
#define Visit5(a, b, c, d, e) virtual void visit(VM* vm) {Check(a);Check(b);Check(c);Check(d);Check(e);}
#define GetSize(T) virtual int getsize() { return sizeof(T); }

struct RefObject {
  RefObject() { marked = 0; gcnxt = NULL; gclist = NULL; }
  virtual ~RefObject() {}

  bool isimmutable() { return marked & immutmask; }
  void setimmutable() { marked |= immutmask; }

  bool isconst() { return marked & constmask; }
  void markconst() { marked |= constmask; }

  bool isgcmark(byte bits) { return bits & marked; }
  void gcmark(byte bit) { marked = ((marked & ~GCBITS) | bit); }

  RefPtr link(RefPtr ref) { gcnxt = ref; return this; }

  virtual void visit(VM* vm) {}

  /* Runs before finz() on every dead object of a sweep, while all of them are
     still intact.  A type that must read another dead object undoes its
     effect here (a continuation unfreezes the segments it captured). */
  virtual void detach(VM* vm) {}

  virtual void finz(VM* vm);

  virtual int getsize() = 0;

  RefPtr gcnxt;
  RefPtr gclist;  /* gray-list link; only meaningful while a cycle is marking */
  byte marked;
};

#define VEC_REVERSE_FOR(i, vec) for(int i = (vec)->n-1; i >=0; i--)

#define VEC_FOR(i, vec) for(int i = 0; i < (vec)->n; i++)

#define vec_finz(T, vm, arr) do {                     \
    if ((arr)->ptr)                                   \
      vm->free((arr)->ptr, (arr)->size * sizeof(T));  \
    (arr)->init();                                    \
  } while(0)
#define vec_shrink(T, vm, arr) do {                   \
    if ((arr)->size > (arr)->n) {                     \
      (vm)->shrinkvec(arr);                           \
    }                                                 \
  } while(0)

/* Array, Vector */
template<typename T>
struct VecT {
  VecT() { init(); }

  void init() {ptr = NULL; n = 0; size = 0;}

  void set(int i, T t) { ptr[i] = t; }
  void set(int i, T* t) { ptr[i] = *t; }
  T get(int i) { return ptr[i]; }
  T* getptr(int i) { return &ptr[i]; }
  const T operator [] (int i) { return get(i); }

  T* ptr;
  int n;
  int size;
};

#define vec_fill1(T) (ptr)[i] = T
#define vec_fill2(T) new (&(ptr)[i]) T

#define vec_init(T, vm, arr, count, fill) do{    \
    int size = (arr)->size = count;              \
    T* ptr = (arr)->ptr =                        \
      (T*)vm->alloc((arr)->size*sizeof(T));      \
    for(int i=0;i<size;i++)                      \
      fill;                                      \
  }while(0)

/* Note: old must be read before growvec, which already updates arr->size.
   Reading it after leaves the fresh slots unconstructed (growvec only
   zeroes the new tail), and a slot whose vptr is zero crashes the mark
   phase the first time visit() is dispatched on it. */
#define vec_ensure(T, vm, arr, fill) do{           \
    if ((arr)->n >= (arr)->size) {                 \
      int old = (arr)->size;                       \
      (vm)->growvec(arr);                          \
      T* ptr = (arr)->ptr;                         \
      for(int i=old;i<(arr)->size;i++)             \
        fill;                                      \
    }                                              \
  }while(0)

#define MINVEC_SIZE 4

#define vec_add1(T, vm, ks, v)                 \
  vec_ensure(T, (vm), &(ks), vec_fill1(0));    \
  (ks).set((ks).n++, (v));

#define vec_add2(T, vm, ks, v)                    \
  vec_ensure(T, (vm), &(ks), vec_fill2(T ()));    \
  (ks).set((ks).n++, (v));

class IntArray {
public:
  IntArray(VM* v):vm(v){}
  ~IntArray();
  int get(int i) { return vec.get(i); }
  void suffixset(int i, int v);
  void set(int i, int v) { vec.set(i, v); }
  VecT<int> vec;
  VM* vm;
};

class ArrayObj : public RefObject {
public:
  static ArrayObj empty;
public:
  ArrayObj() {}
  ArrayObj(VM* vm, int c);
  void set(int i, ValueT* ele) { array.set(i, *ele); }
  int arrayn() { return array.n; }
  ValueT* get(int i) { return array.getptr(i); }
  void shrink(VM* vm);
  int add(VM* vm, ValueT* ele);
  virtual void visit(VM* vm);
  virtual void finz(VM* vm);

  GetSize(ArrayObj)

  VecT<ValueT> array;
};

struct ValuesObj : public RefObject {
  ValuesObj() {}

  virtual void visit(VM*);
  GetSize(ValuesObj)

  ValueT data;
};

class SCM {
public:
  static uint hash(const char* s, int l, int seed);
  static void assert(bool flag, const char* info, const char* fmt, ...);
  static bool strcaseeql(const char* str1, int len1, const char* str2);
public:
  static PairPtr list(VM* vm, ValueT* a);
  static ValueT packvalues(VM* vm, ValueT* lst);  /* list -> 0/1/multi values */
  static int length(VM* vm, ValueT* a, const char* prompt);
  static int length(VM* vm, ValueT* a) { return length(vm, a, NULL); }
  static int length(ValueT* a);
  static int thlength(ValueT* a);
  static bool listp(ValueT* a);
  static ValueT* listlast(ValueT* a);
  static ValueT* listlastlen(ValueT* a, int* len);
  static bool eqp(ValueT* p1, ValueT* p2);
  static bool eqvp(ValueT* p1, ValueT* p2);
  static bool equalp(ValueT* p1, ValueT* p2);

  static ValueT* lastappend(VM* vm, ValueT* h, ValueT* t);
  static ValueT* append(VM* vm, ValueT* h, ValueT* t);
  static PairPtr cons(VM* vm, ValueT* h, ValueT* t);

  static void tokwform(VM* vm, ValueT* kw, ValueT* v, int line, bool);
  static void toAnnotation(VM* vm, ValueT* v, int line);

  /* Copies a datum into a tree of annotations: every node, pair or atom, is
     wrapped in an AnnotationObj carrying `line`, and each pair is a fresh
     copy, so the input is never modified.  A node that is already annotated
     is unwrapped first.  `out` must be a rooted slot: the copy allocates. */
  static void annotate(VM* vm, ValueT* out, ValueT* in, int line);

  static PairPtr list(VM* vm, ValueT* a, ValueT* b);
  static PairPtr list(VM* vm, ValueT* a, ValueT* b, ValueT* c);
  static PairPtr list(VM* vm, ValueT* a, ValueT* b, ValueT* c, ValueT* d);

  static scm_uint div128by64(scm_uint, scm_uint, scm_uint, scm_uint*);
  static NumBigObj* numbigdiv(VM*, NumBigObj*, NumBigObj*);
  static NumBigObj* numbigmod(VM*, NumBigObj*, NumBigObj*);
  static void numbig2str(VM* vm, NumBigObj* num, Lbuffer* buf);

  static const char* costatename(VM* vm, VM* stk);

  static ValueT invokecall(VM* vm, ValueT* proc, ValueT** argv, int argc);
  static void copystripanno(VM* vm, ValueT* out, ValueT* a);
  static ValueT* copylist(VM* vm, ValueT* out, ValueT* a);
  static void vector2cons(VM* vm, ValueT* out, ArrayObj* arr);
  static void list2vector(VM* vm, ValueT* lst, ValueT* out);
  static void reverselist(VM* vm, ValueT* lst);
};

struct NumRatioObj : public RefObject {
  NumRatioObj(scm_int n, scm_int d): numerator(n), denominator(d) {}
  GetSize(NumRatioObj)

  scm_int numerator;
  scm_int denominator;
};

struct NumComplexObj : public RefObject {
  NumComplexObj(double r, double i) { d[0] = r;d[1]=i; }
  GetSize(NumComplexObj)

  double d[2];//real+imag
};

struct NumBigDivRes {
    NumBigObj* quot;
    NumBigObj* rem;
};

#define Sbigzero (&NumBigObj::zero)

struct NumBigObj : public RefObject {
  NumBigObj(int l, char s): len(l),sign(s) {
    for (int i = 0; i < len; i++) data[i] = 0;
  }
  static int totalsize(int l) {
    return offsetof(NumBigObj, data) + sizeof(scm_uint) * l;
  }
  int bitlength();
  NumBigObj* normalize() {
    while (len > 1 && data[len - 1] == 0) len--;
    if (len == 1 && data[0] == 0) sign = 1;
    return this;
  }
  bool iszero() {
    for (int i = 0; i < len; i++) if (data[i] != 0) return false;
    return true;
  }
  int cmpabs(NumBigObj* other) {
    if (len != other->len) return len > other->len ? 1 : -1;
    for (int i = len - 1; i >= 0; i--) {
      if (data[i] != other->data[i]) return data[i] > other->data[i] ? 1 : -1;
    }
    return 0;
  }
  int cmp(NumBigObj* other) {
    bool az = iszero(), bz = other->iszero();
    if (az && bz) return 0;
    if (az) return other->sign > 0 ? -1 : 1;
    if (bz) return sign > 0 ? 1 : -1;
    if (sign != other->sign) return sign > other->sign ? 1 : -1;
    int m = cmpabs(other);
    return other->sign > 0 ? m : -m;
  }
  void tostr(VM* vm, Lbuffer* buf);
  static NumBigObj zero;
  NumBigObj* addabs(VM* vm, NumBigObj* other);
  NumBigObj* subabs(VM* vm, NumBigObj* other);
  NumBigObj* mulabs(VM* vm, NumBigObj* other);
  NumBigObj* add(VM* vm, NumBigObj* other);
  NumBigObj* sub(VM* vm, NumBigObj* other);
  NumBigObj* mul(VM* vm, NumBigObj* other);
  NumBigObj* copy(VM* vm);
  virtual int getsize() { return totalsize(len); }

  char sign;
  scm_int len;
  scm_uint data[1];
};

struct StrObj : public RefObject {
  StrObj(const char* s, int n, uint h): len(n), hash(h) {
    memcpy(str, s, n);
    str[n] = '\0';
  }
  StrObj(char c, int n, uint h): len(n), hash(h) {
    memset(str, c, n);
    str[n] = '\0';
  }
  StrObj(int n, uint h): len(n), hash(h) {
    str[n] = '\0';
  }

  bool equalp(StrObj* p) {
    if (len != p->len) return false;
    if (len <= MAXSHORTLEN && this == p)
      return true;
    return 0 == memcmp(str, p->str, len);
  }

  static int totalsize(int n) {
    return (offsetof(StrObj, str) + sizeof(char) * ((n) + 1));
  }

  virtual int getsize() { return totalsize(len); }

  int len;
  uint hash;

  char str[1];
};

/* Full userdata: the pointer is owned by the VM.  `dtor` (when non-null) is
   called once from finz() with the payload pointer, then RefObject::finz
   frees the wrapper.
   `metatable` is a GC-managed hash-table (or null): it is traced in visit(),
   carried by the wrapper, and compared by identity (SCM::eqp) for type
   checks.  It may hold __name / __index / __newindex.
   `uservalue` is one arbitrary GC-managed value attached to this userdata
   (null by default), for script-side state the host wants associated with it. */
struct UserDataObj : public RefObject {
  UserDataObj(void* p, UserDataDtor d): ptr(p), dtor(d) {}

  virtual void visit(VM* vm);
  virtual void finz(VM* vm);

  GetSize(UserDataObj)

  void* ptr;
  UserDataDtor dtor;
  ValueT metatable;
  ValueT uservalue;
};

struct PairObj : public RefObject {
  PairObj(ValueT* h, ValueT* t): scar(*h), scdr(*t) {}
  PairObj() {}

  ValueT* car() { return &scar; }
  ValueT* cdr() { return &scdr; }

  void car(ValueT* obj) { scar = obj; }
  void cdr(ValueT* obj) { scdr = obj; }

  virtual void visit(VM* vm);
  virtual void finz(VM* vm);

  GetSize(PairObj)

  ValueT scar;
  ValueT scdr;
};

/* Cursor over the variadic arguments of a native call.  The VM constructs it
   for the duration of the call and passes its address to a CProcVarN stub;
   scm_args_next advances it over the flat caller-frame slots first and then
   over the tail list (when apply supplied one).  The pointer is only valid
   until the stub returns. */
struct ValueTArgs {
  ValueT* flat;
  int flatn;
  ValueT* tail;
};

inline ValueT* scm_args_next(VM* vm, ValueTArgs* args)
{
  (void)vm;
  if (args->flatn > 0)
  {
    args->flatn--;
    return args->flat++;
  }
  if (args->tail != NULL && ispair(args->tail))
  {
    ValueT* p = args->tail;
    args->tail = Scdr(p);
    return Scar(p);
  }
  return NULL;
}


#define CONCAT(A, B) A##B
#define VARNAME(NAME) CONCAT(NAME, _stk_)
//#define VARNAME2(NAME) CONCAT(NAME, _gc_)
//#define VARNAME3(NAME) CONCAT(NAME, __LINE__)

#define Sgcvar1(vm, NAME) __s_gcvar(vm, NAME)
#define Sgcvar2(vm, a, b) Sgcvar1(vm,a);__s_gcvar(vm,b);
#define Sgcvar3(vm, a, b, c) Sgcvar2(vm,a,b);__s_gcvar(vm,c);
#define Sgcvar4(vm, a, b, c, d) Sgcvar3(vm,a,b,c);__s_gcvar(vm,d);
#define Sgcvar5(vm, a, b, c, d, e) Sgcvar4(vm,a,b,c,d);__s_gcvar(vm,e);
#define Sgcvar6(vm, a, b, c, d, e, f) Sgcvar5(vm,a,b,c,d,e);__s_gcvar(vm,f);

#define __s_gcvar(vm, NAME) Scheme::StkVar VARNAME(NAME)(vm); Scheme::ValueT* NAME = &(VARNAME(NAME) .val);

struct StkVar {
  ValueT val;
  StkVar* prev;
  StkVar* next;
  VM* vm;

  void init(VM*);
  StkVar(VM* v);
  StkVar(GlobalVM* v);
  ~StkVar();
};

/* Non-destructive check for an exhausted argument cursor. */
inline bool scm_args_empty(const ValueTArgs* args)
{
  return args->flatn <= 0 && (args->tail == NULL || !ispair(args->tail));
}

/* Number of arguments in a view: flat prefix plus the tail list length.
   Non-destructive; the cursor is left untouched. */
inline int scm_args_count(VM* vm, const ValueTArgs* args)
{
  int n = args->flatn;
  if (args->tail == NULL)
    return n;
  int tailn = SCM::thlength(args->tail);
  CheckCond(vm, tailn >= 0, "internal error, argument tail is not a proper list");
  return n + tailn;
}

#define SEGMENT_SLOTS_SIZE 128
class StackSegment : public RefObject {
public:
  StackSegment(int n): nslots(n), frozen(0) {
    for (int i = 1; i < n; i++)
      new (&slots[i]) ValueT();
  }

  static int totalsize(int n) {
    return (sizeof(StackSegment) + sizeof(ValueT) * (n - 1));
  }
  virtual int getsize() { return totalsize(nslots); }

  ValueT* first() { return &slots[0]; }
  ValueT* end() { return slots + nslots; }

  int nslots;
  int frozen;
  ValueT slots[1];
};

typedef void (*UnWindFrame)(VM*, CallFrame*);
struct DynamicWindObj;
struct PromiseObj;
struct InputPortObj;
struct OutputPortObj;

struct DynamicEnv {
  DynamicEnv(): curiport(NULL), curoport(NULL) {}
  InputPortObj* curiport;
  OutputPortObj* curoport;

  void visit(VM*);
};

#define MAXFRMPOOL 64

struct CallFrame : public RefObject {
  CallFrame() { reinit(); }

  /* Reset every field the constructor sets.  A pooled frame is reused without
     running the constructor, so this list is the single source of truth;
     gcnxt / marked / gclist belong to RefObject and must stay untouched. */
  void reinit();

  void setpc(int p) { pc = p; }
  int getpc() { return pc; }

  GetSize(CallFrame)
  virtual void visit(VM* vm);
  CallFrame* copy(VM* vm);

  int pc;
  int oldpc;      /* last pc traced by the hook engine in this frame */
  bool tailcall;  /* frame was entered by a tail call */
  CallFrame* poolnext;  /* free-list link; only meaningful while returned */
  StackSegment* seg;
  CallFrame* prev;
  ValueT* start;
  ValueT* base;
  ValueT* top; // not included
  UnWindFrame unwind;
  PromiseObj* force;
  DynamicWindObj* dynwind;
  DynamicEnv env;
};

struct DynamicWindObj;
class VM;

enum CoState {
  CO_OK = 0,
  CO_SUSPENDED,
  CO_DEAD,
};

class SGC;
class RefObjGroup;
class Interns;
class Lexer;
class VM : public RefObject {
public:
  VM(GlobalVM* v);
  void fullmark();
  void stepmark();
  virtual void visit(VM* vm);
  GetSize(VM)
  void setvoid(ValueT* s, ValueT* e);

  StrObj* strintern(int len);
  StrObj* strintern(int len, char c);
  ValueT evalstr(const char* str);
  void loadfile(const char* fname);
  ValueT compile(const char* str) { return compile(str, NULL); }
  ValueT compile(const char* str, const char* sourcename) { return compile(str, sourcename, NULL); }
  ValueT compile(const char* str, const char* sourcename, ValueT* env);

  /* Compiles a datum instead of source text: the expression is copied into an
     annotation tree (line 0) and compiled to a closure that takes no arguments
     and returns the value of the expression.  The closure reads and writes
     through `env` as outers[0]; NULL means the global environment.  The source
     name of the compiled code is "<eval>". */
  ValueT compile(ValueT* expr, ValueT* env);
  NumBigObj* newnumbig(int, char);
  bool dolex(Lexer* lex, StrPtr source);
  template<class T>
  void shrinkvec(VecT<T> *arr) { arr->ptr = (T*)shrinkvec(arr->ptr, &arr->size, arr->n, sizeof(T)); }
  template<class T>
  void growvec(VecT<T> *arr) { arr->ptr = (T*)growvec(arr->ptr, &arr->size, arr->n + 1, sizeof(T), INT_MAX, ""); }
  void* shrinkvec(void* ptr, int *psize, int fn, int esize);
  void* growvec(void* ptr, int *psize, int ne, int esize, int limit, const char* what);
  void free(void* ptr, size_t size);
  void getuniquesym(SymPtr sym, ValueT* out);
  const char* gettopsource();
  Interns* getintern();
  StrObj* strintern(const char* str, int len);
  void* alloc(size_t size);
  void* realloc(void* ptr, size_t osize, size_t nsize);

  void printvalue(ValueT* val);
  void printvalue0(OutputPortObj*, ValueT* val, bool stripanno);
  void printvalue0(OutputPortObj* o, ValueT* val) { printvalue0(o, val, false); }
  void printvalue0(ValueT* val);
  void printvalue0(ValueT* val, bool strip);
  void printccode0(FILE *f, LambdaPtr lambda, int pc);
  void printccode(FILE *f, LambdaPtr lambda);
  void printccode(LambdaObj* lambda) { printccode(stderr, lambda); }
  void stepmarkframes();
  void regfullmark();
  void checkgc();
  void execute(CallFrame* frm);
  void execute0(CallFrame* frm);

  CallFrame* rtnfrm(CallFrame*);
  CallFrame* newfrm(CallFrame*, ValueT* base, int argnum, int arity);

  GlobalVM* g;
  StkVar* sv;
  DynamicWindObj* dywind;
  CallFrame* curfrm;
  int state;
  VM* callerstk;
  ValueT* resslot;
  ValueT* retreg;
  bool tail;
  CallFrame* c0;

  DebugState debug;  /* hook engine state (see scmdebug.h) */
  ValueT hookfn;     /* Scheme-side hook closure (debug-sethook); null when absent */
};

#define isstack(VT) istype(VT, VT_REF_STACK)
#define setstack(VT, e) settyperef(VT, VT_REF_STACK, e)
#define stackref(VT) toref(VT, VM*)

class ReserveStack {
public:
  ReserveStack(VM* vm);
  ~ReserveStack();
protected:
  VM* vm;
  CallFrame* curfrm;
  DynamicWindObj* dywind;
  StkVar oldfrm;   // keep the saved chain alive while detached
  StkVar olddw;
};

class RefObjGroup {
public:
  void swapobjset() { othIdx = curIdx; curIdx ^= 1; }

  void fullsweep();
  bool stepsweep();

  byte othbit() { return bitmask[othIdx]; }
  byte curbit() { return bitmask[curIdx]; }

  void addrefcur(RefPtr ref) { addref(ref, curIdx); }
  RefPtr recobj(RefPtr ref);

  /* teardown: finz + delete every object still tracked */
  void releaseall();

protected:
  void addref(RefPtr ref, int idx) {
    ref->link(gclst[idx]);
    gclst[idx] = ref;
  }

  friend class GlobalVM;
  RefObjGroup(GlobalVM* v) {
    g = v;

    gclst[0] = NULL;
    gclst[1] = NULL;

    setgcmask(bitmask);

    curIdx = 0;
    othIdx = 1;
  }
protected:
  GlobalVM* g;

  static const int SIZE = 2;

  RefPtr gclst[SIZE];
  byte bitmask[SIZE];

  byte curIdx;
  byte othIdx;
};

class CacheGroup {
public:
  void addref(PairPtr ref);

  PairPtr getonepair();
  void fullsweep();
protected:
  friend class GlobalVM;
  CacheGroup(GlobalVM* v): g(v) { pairs = NULL; }
protected:
  GlobalVM* g;
  PairPtr pairs;
};

enum GCState {
  GCSNone,
  GCSMarkStk,
  GCSMarkReg,
  GCSMarkFrame,
  GCSMarkGray,
  GCSSweepObjGroup,
  GCSSweepInterns,
  GCSSweepEnd,
  GCSEnd,
};

class SGC {
public:
  typedef void (SGC::*TouchPtr)(RefPtr ptr);
protected:
  TouchPtr ftouchptr;

  void addgraylst(RefPtr ptr);
  void touchchild(RefPtr ptr);
public:
  void stepfullgc();

  void singlestep();

  void checkBarrier(RefPtr ptr);
  void trace(ValueT v) { trace(&v); }
  void trace(ValueT* v) {
    if (isref(v))
      trace(refp(v));
  }
  void trace(RefPtr ptr);

  void startstep();

  int getstate() { return state; }
  void fullgc();

  /* Pure query: should a cycle run now?  Kept apart from fullgc() so a caller
     can ask at a point where collecting is not yet safe, root whatever it must
     keep, and only then collect. */
  bool needgc() { return threshold > 0 && debtbytes > threshold; }

  void toDel(RefPtr ref);

  void toDelOrMark(RefPtr ref);
public:
  void debt(long size) { debtbytes = size; }
  long debt() { return debtbytes; }

  void setthreshold() { threshold = 2 * debtbytes; }
  long threshold;
  long debtbytes;
protected:
  bool markgray();

  void clearDel();

  friend class GlobalVM;
  friend class RefObjGroup;
  SGC(GlobalVM* v):threshold(0) {
    g = v;
    state = GCSNone;
    toDelLst = NULL;
    graylst = NULL;
    ftouchptr = NULL;
    debtbytes = 0;
  }
protected:
  GlobalVM* g;

  int state;

  RefPtr graylst;

  RefPtr toDelLst;
};

class Interns {
public:
  SymPtr intern(const char* str) { return intern(str, strlen(str)); }
  SymPtr intern(const char* str, int n);

  SymPtr internsym(const char* str, int n);
  SymPtr internsym(const char* str) { return internsym(str, strlen(str)); }
  SymPtr internsym(const char* str, ValueT* out);

  void checkResize();

  void fullsweep();
  bool stepsweep();

  void startstep() { bidx = 0; }

protected:
  void rehash(int oldl, int newl);

  friend class GlobalVM;
  Interns(GlobalVM* v);

  ~Interns();
  void init();

  Lbuffer buf;

protected:
  GlobalVM* g;

  const static int INIT_LEN;

  int bidx;

  SymPtr* bucketlist;
  int blistlen;
  int bcount;
};

#define twoto(x)	(1<<(x))

#define G(vm) ((vm)->g)
#define GC(vm) G(vm)->getgc()
#define Cache(vm) G(vm)->getcachegroup()
#define ObjGroup(vm) G(vm)->getobjgroup()
#define Intern(vm) G(vm)->getintern()
#define GEnv(vm) G(vm)->getgenv()

#define Snew0(vm, TYPE) new (vm->alloc(sizeof(TYPE))) TYPE ()
#define Snew1(vm, TYPE, a) new (vm->alloc(sizeof(TYPE))) TYPE (a)
#define Snew2(vm, TYPE, a, b) new (vm->alloc(sizeof(TYPE))) TYPE (a, b)
#define Snew3(vm, TYPE, a, b, c) new (vm->alloc(sizeof(TYPE))) TYPE (a, b, c)
#define Snew4(vm, TYPE, a, b, c, d) new (vm->alloc(sizeof(TYPE))) TYPE (a, b, c, d)
#define Snew5(vm, TYPE, a, b, c, d, e) new (vm->alloc(sizeof(TYPE))) TYPE (a, b, c, d, e)

#define Sr0(vm, TYPE) (TYPE*)ObjGroup(vm)->recobj(Snew0(vm, TYPE))
#define Sr1(vm, TYPE, a) (TYPE*)ObjGroup(vm)->recobj(Snew1(vm, TYPE, a))
#define Sr2(vm, TYPE, a, b) (TYPE*)ObjGroup(vm)->recobj(Snew2(vm, TYPE, a, b))
#define Sr3(vm, TYPE, a, b, c) (TYPE*)ObjGroup(vm)->recobj(Snew3(vm, TYPE, a, b, c))
#define Sr4(vm, TYPE, a, b, c, d) (TYPE*)ObjGroup(vm)->recobj(Snew4(vm, TYPE, a, b, c, d))
#define Sr5(vm, TYPE, a, b, c, d, e) (TYPE*)ObjGroup(vm)->recobj(Snew5(vm, TYPE, a, b, c, d, e))

#define STUB_REG1(X) RegCProc(#X, scm_stub_##X)

#define regcfunc(vm, FUNCS) do{                             \
 for (const RegCProc *l = FUNCS; l->name != NULL; l++)      \
   G(vm)->regcproc(*l);                                      \
 }while(0)

#define REGCPROC(CTYPE, n, cp)                                          \
  RegCProc(const char* na, CTYPE f):                                    \
    name(na),complexid(-1),argnum(n),argrest(false) {                 \
      cf. cp = f;                                                       \
    }

#define REGCPROV(CTYPE, n, cv)                                         \
  RegCProc(const char* na, CTYPE f):                                   \
    name(na),complexid(-1),argnum((n)+1),argrest(true) {             \
      cf. cv = f;                                                      \
    }

struct RegCProc {
  const char* name;

  int complexid;

  CProc cf;
  int argnum;
  bool argrest;

  RegCProc(const char* na, int i):
    name(na),complexid(i),argnum(0),argrest(false) {
      cf.cp0 = NULL;
    }
  RegCProc(const char* na, CProc0 f):
    name(na),complexid(-1),argnum(0),argrest(false) {
      cf.cp0 = f;
    }

  REGCPROC(CProc1, 1, cp1)
  REGCPROC(CProc2, 2, cp2)
  REGCPROC(CProc3, 3, cp3)
  REGCPROC(CProc4, 4, cp4)
  REGCPROC(CProc5, 5, cp5)
  REGCPROC(CProc6, 6, cp6)
  REGCPROC(CProc7, 7, cp7)
  REGCPROC(CProc8, 8, cp8)
  REGCPROC(CProc9, 9, cp9)
  REGCPROC(CProc10, 10, cp10)

  REGCPROV(CProcVar0, 0, cv0)
  REGCPROV(CProcVar1, 1, cv1)
  REGCPROV(CProcVar2, 2, cv2)
  REGCPROV(CProcVar3, 3, cv3)
  REGCPROV(CProcVar4, 4, cv4)
  REGCPROV(CProcVar5, 5, cv5)
  REGCPROV(CProcVar6, 6, cv6)
  REGCPROV(CProcVar7, 7, cv7)
  REGCPROV(CProcVar8, 8, cv8)
  REGCPROV(CProcVar9, 9, cv9)
};

enum NATIVE_COMPLEX_PROC {
  NATIVE_COMPLEX_APPLY,
  NATIVE_COMPLEX_CALLCC,
  NATIVE_COMPLEX_WITH_IN_FILE,
  NATIVE_COMPLEX_WITH_OUT_FILE,
  NATIVE_COMPLEX_FORCE,
  NATIVE_COMPLEX_DYNAMIC_WIND,
  NATIVE_COMPLEX_VALUES,
  NATIVE_COMPLEX_VALUES2LIST,
  NATIVE_COMPLEX_EVAL,
  NATIVE_COMPLEX_COROUTINE_RESUME,
  NATIVE_COMPLEX_COROUTINE_YIELD,
  NATIVE_COMPLEX_MAX,
};

enum EKConst {
  K_NULL,
  K_UNDEFINED,
  K_UNQUOTE,
  K_UNQUOTES,
  K_QQUOTE,
  K_ConstMax,
};

class Lexer;
struct InputPortObj;
struct OutputPortObj;

class GlobalVM {
public:
  ValueT* kconst[K_ConstMax];

  ValueT quotevt;
  ValueT qquotevt;
  ValueT uquotevt;
  ValueT uquotesvt;

  ValueT definevt;
  ValueT setvt;
  ValueT beginvt;
  ValueT ifvt;
  ValueT lambdavt;
  ValueT syntaxrvt;
  ValueT syntaxerrvt;
  ValueT defsyntaxvt;
  ValueT ellipsisvt;
  ValueT delayvt;

  ValueT indexmeta;      /* "__index" */
  ValueT newindexmeta;   /* "__newindex" */
  ValueT memerrmsg;      /* "not enough memory", pre-registered for alloc */

  ValueT ac0;
  InputPortObj* iport;
  OutputPortObj* oport;
public:
  GlobalVM(ScmAlloc a = salloc, void* ud = NULL);

  void regcproc(RegCProc regc);
  void regComplex(const char* name, int id);
  void regNative(const char* name, CProc f, int n, bool rest);
public:
  void getuniquesym(SymPtr sym, ValueT* out);
  int uniquen;

public:
  void dorepl();
  void loadfile(const char* fname);
  ValueT evalstr(const char* str);
  ValueT call(const char* name, ValueT** argv, int argc);
  bool pcall(ValueT* fn, ValueT** argv, int argc, ValueT* out);
  bool dolex(Lexer* lex, StrPtr source);

  void printvalue0(ValueT* val, bool strip) { main.printvalue0(val, strip); }
  void printvalue0(ValueT* val) { main.printvalue0(val); }
public:
  LambdaPtr gettoplambda();
  const char* gettopsource();
protected:
  ScmAlloc frealloc;
  void* allocud;  /* opaque allocator context */
public:
  StrObj* newstr(const char* str, int len, uint h);
  StrObj* newstr(char c, int len, uint h);
  StrObj* newstr(int len, uint h);
  NumBigObj* newnumbig(int, char);
  ByteVectorPtr newbytevector(int n);
public:
  ClosurePtr newclosure(int n);
  StackSegment* newsegment(int n);

  /* Frame pool: a cache, not a GC root.  A full cycle unlinks the pool
     before marking, so the frames it held are swept in that same cycle. */
  CallFrame* getframe();
  void putframe(CallFrame*);
  void flushcaches();

  /* Compile-scoped annotations.  They are GC objects (visited through the
     gray list) but are tracked by the active AnnoScope instead of gclst, so
     the scope can reclaim all of them on exit without a full collection. */
  AnnotationObj* newannotation(VM* vm);
  void sweepannotations(VM* vm);
public:
  void* alloc(size_t size);
  void* realloc(void* ptr, size_t osize, size_t nsize);

  /* Raise the pre-registered "not enough memory" error.  Both the error
     object and its text exist before the failing allocation, so raising it
     allocates nothing (the G(L)->memerrmsg idiom); a fully exhausted heap
     still gets a catchable error instead of a crash. */
  void memoryerror();

  template<class T>
  void shrinkvec(VecT<T> *arr) {
    arr->ptr = (T*)shrinkvec(arr->ptr, &arr->size, arr->n, sizeof(T));
  }

  template<class T>
  void growvec(VecT<T> *arr) {
    arr->ptr = (T*)growvec(arr->ptr, &arr->size, arr->n + 1, sizeof(T), INT_MAX, "");
  }

  void* shrinkvec(void* ptr, int *psize, int fn, int esize);
  void* growvec(void *ptr, int *psize, int ne, int esize, int limit, const char* what);
  void free(void* ptr, size_t size) {
    frealloc(allocud, ptr, size, 0);
    long debt = getgc()->debt();
    getgc()->debt(debt - size);
    debt = getgc()->debt();

    DebugMem(Print("free mem(%u) -> %p \n", size, ptr));
  }

  StrObj* ninstrintern(const char* str, int len);

  /* The error value for a caught message: the memory message is returned
     as it is, because copying it would allocate while the allocator is
     refusing; anything else is interned as usual. */
  StrObj* errvalue(const char* err);
  StrObj* strintern(const char* str, int len);
  StrObj* strintern(const char* str);
  StrObj* strintern(const char* str, ValueT* out);
  StrObj* strintern(int len);
  StrObj* strintern(int len, char c);

public:
  void makeseed();
  int seed;
  scm_uint randstate;  /* SRFI-27 random source state */
  ValueT registry;  /* GC-root value registry; traced in fullmark */
  ValueT compiling;  /* lambda being compiled: gettoplambda() falls back to it, so
                        compile errors report the source they come from */
protected:
  void init();
  void initprimitive();

public:
  CacheGroup* getcachegroup() { return &cacheGroup; }
  SGC* getgc() { return &gc; }
  RefObjGroup* getobjgroup() { return &objGroup; }
  Interns* getintern() { return &intern; }
  HashTableObj* getgenv() { return hashtableref(&genv); }
  ValueT* getgenvref() { return &genv; }
  VM* mainstk() { return &main; }
  ScmAlloc getfrealloc() { return frealloc; }
  void* getallocud() { return allocud; }
  /* Roots owned by GlobalVM itself.  genv / registry / ac0 hold live objects.
     The reserved-keyword symbols need no tracing: initreserve2 marks them
     const and the intern sweep skips const entries, so they are permanent.
     indexmeta / newindexmeta / memerrmsg are interned strings, which have no
     const bit, so they are traced here. */
  void fullmark() {
    SGC* gc = getgc();
    mainstk()->fullmark();
    gc->trace(registry);
    gc->trace(ac0);
    gc->trace(genv);
    gc->trace(compiling);
    gc->trace(indexmeta);
    gc->trace(newindexmeta);
    gc->trace(memerrmsg);
  }
  void stepmarkframes() { mainstk()->stepmarkframes(); }
  void regfullmark() { mainstk()->regfullmark(); }
  void printccode(LambdaObj* lambda) { mainstk()->printccode(lambda); }

protected:
  VM main;
  GlobalVM* g;
  RefObjGroup objGroup;
  CacheGroup cacheGroup;
  SGC gc;
  Interns intern;
  ValueT genv;   /* VT_REF_HASH: the global environment table */

  /* Reuse cache for CallFrame.  Kept out of fullmark on purpose: it survives
     only between full cycles, and flushcaches() drops it at the start of one. */
  CallFrame* frmpool;
  int frmpooln;

  /* Innermost active compile scope; nested compiles link through prev. */
  AnnoScope* annoscope;
  friend struct AnnoScope;
};

struct LocalVar {
  SymPtr sym;
  bool capture;
  bool assigned;
  Visit1(sym);
  LocalVar():sym(NULL), capture(false), assigned(false) {}
  LocalVar(SymPtr s, bool c):sym(s), capture(c), assigned(false) {}
};

struct BoxVar {
  SymPtr name;
  short idx;
  bool islocal;

  void visit(VM* vm) {
    Check(name);
  }
  BoxVar():name(NULL),idx(-1),islocal(false) {}
};

struct BoxObj : public RefObject {
  BoxObj(ValueT v): val(v) {}
  Visit1(val)
  GetSize(BoxObj)

  ValueT val;
};

/* max size of the array part is 2^MAXBITS (BITS_INT-2, capped at 24) */
#if INT_MAX > 16777215 /* int has more than 24 bits */
#define SCMMAXBITS 24
#else
#define SCMMAXBITS 22
#endif
#define scmtoobig(x) ((((x) - 1) >> SCMMAXBITS) != 0)

struct TableNode {
  ValueU v;
  byte t;
  byte keyt;
  int next;
  ValueU keyv;

  TableNode() { v.p = NULL; t = 0; keyt = 0; next = 0; keyv.p = NULL; }
  TableNode(const TableNode& o) { memcpy((void*)this, (const void*)&o, sizeof(*this)); }
  TableNode& operator = (const TableNode& o) {
    if (this != &o) memcpy((void*)this, (const void*)&o, sizeof(*this));
    return *this;
  }

  void getvalue(ValueT* out) const { out->t = t; out->v = v; }
  void setvalue(ValueT* val) { t = val->t; v = val->v; }
  bool valueundefined() const { return t == VT_UNDEFINED; }
  void setvalueundefined() { t = VT_UNDEFINED; }
  ValueT key() const { ValueT k; k.t = keyt; k.v = keyv; return k; }
  void setkey(ValueT* k) { keyt = k->t; keyv = k->v; }
  bool keyundefined() const { return keyt == VT_UNDEFINED; }
  void setkeyundefined() { keyt = VT_UNDEFINED; }
  TableNode* nextnode() { return next ? this + next : NULL; }
  void linkto(TableNode* n) { next = n ? (int)(n - this) : 0; }
};

class HashTableObj : public RefObject {
public:
  HashTableObj(VM* v);

  static const int MINLSIZE = 4;

  virtual void visit(VM* vm);
  virtual void finz(VM* vm);

  GetSize(HashTableObj)

  bool get(ValueT* key, ValueT* out);
  bool get(SymPtr key, ValueT* out);
  void set(VM* vm, ValueT* key, ValueT* val);
  void set(VM* vm, SymPtr sym, ValueT* val);
  /* remove: the key stays as a tombstone (undefined value) until a rehash */
  bool remove(VM* vm, ValueT* key);
  bool remove(VM* vm, SymPtr key);
  /* given previous result kv (#f = start), return next (key . val) or #f */
  ValueT next(VM* vm, ValueT* kv);

  /* metatable: __index / __newindex lookup */
  void setmetatable(ValueT* mt) { metatable = *mt; }
  ValueT* getmetatable() { return &metatable; }

protected:
  uint gethash(ValueT* v); /* instance: lazily backfills string hashes */
  static int arrayindex(ValueT* key); /* array candidate index (>=1), or -1 */
  TableNode* mainposition(uint h);
  TableNode* mainposition(ValueT* key);
  TableNode* getfreepos();
  bool keyeq(ValueT* a, ValueT* b); /* eq? with string content comparison */
  int nodeindex(ValueT* key); /* hash-part slot of key, or -1 */
  void initnodes(int size);
  void fixfirstfree();
  void insertkey(ValueT* key, ValueT* val);
  void reinsert(ValueT* key, ValueT* val);
  void rehash(VM* vm);
  void numuse(int* narray, int* nhash);
  void setarrayvector(VM* vm, int size);
  void setnodevector(VM* vm, int lsize);
  void resize(VM* vm, int nasize, int nhsize);
  static int log2i(int x);

  /* raw lookup: this table only, no metatable recursion */
  bool rawget(ValueT* key, ValueT* out);
  bool rawget(SymPtr key, ValueT* out);
  void rawset(ValueT* key, ValueT* val);
  /* follow metatable.__index (table or procedure); a procedure returning
     the undefined value means the key stays absent */
  bool indexfallback(VM* vm, ValueT* key, ValueT* out);
  /* follow metatable.__newindex (table or procedure); returns true if handled
     (a procedure returning #f declines the write) */
  bool newindexfallback(VM* vm, ValueT* key, ValueT* val);

protected:
  VM* vm;
  ValueT* array;    /* array part: keys 1..sizearray map to array[0..sizearray-1] */
  int sizearray;    /* size of the array part */
  byte lsizenode;
  TableNode* node;  /* hash part: 2^lsizenode nodes */
  TableNode* firstfree;
  ValueT metatable;  /* metatable (a HashTableObj* in VT_REF_HASH), or null */
};

class LambdaVarsObj : public RefObject {
public:
  LambdaVarsObj() {}

  SymPtr reflocal(int n) { return local.get(n).sym; }
  bool iscapture(int n) { return local.get(n).capture; }
  BoxVar* refbvar(int n) { return bvar.getptr(n); }

  bool isvalidloc(int n) { return n >= 0 && n < local.n; }
  bool isvalidboxvar(int n) { return n >= 1 && n <= bvar.n; }

  int addlocal(VM* vm, SymPtr sym);
  int looklocal(SymPtr sym);

  int addbvar(VM* vm, SymPtr sym, int idx, bool islocal);
  int lookbvar(SymPtr sym);

  void addsyntax(VM* vm, SyntaxObj*);
  int looksyntax(SymPtr sym, SyntaxPtr* sp);

  virtual void visit(VM* vm);
  void shrink(VM* vm);
  virtual void finz(VM* vm);
  GetSize(LambdaVarsObj)

  VecT<LocalVar> local;
  VecT<BoxVar> bvar;
  VecT<SyntaxObj*> syntax;
};

struct AbsLine {
  int pc;
  int line;
  AbsLine():pc(0), line(0) {}
};

#define ABSLINE	(-0x80)
#define MLINEDIFF	0x80

struct LambdaObj : public RefObject {
  LambdaObj():top(0), source(NULL), defline(0),
              lines(NULL), sizelines(0), argnum(0), argrest(false), vars(NULL) {}

  int getcodestart() { return code.n-1; }
  void saveline(VM* vm, int pc, int line, int preline);
  int getline(int pc);
  int pushcode(VM* vm, Instruction i);
  VecT<Instruction>* fetchcode() { return &code; }
  int fetchi(int pc) { return code.get(pc); }
  int addk(VM* vm, ValueT* v);
  ValueT* getk(int i) { return ks.getptr(i); }
  int addl(VM* vm, LambdaPtr l);
  LambdaPtr getl(int i) { return ksl.get(i); }
  virtual void visit(VM* vm);
  void shrink(VM* vm);
  virtual void finz(VM* vm);
  void patchinstruction(VM* vm);
  GetSize(LambdaObj)

  int top;
  StrPtr source;
  int defline;
  byte* lines;
  int sizelines;
  VecT<AbsLine> abslines;
  int argnum;
  bool argrest;
  LambdaVarsObj* vars;
  VecT<Instruction> code;
  VecT<ValueT> ks;
  VecT<LambdaPtr> ksl;
};

struct HygieneSymObj : public RefObject {
  HygieneSymObj(SymPtr s, SymPtr c): sym(s), hysym(c) {}

  Visit2(sym, hysym)

  GetSize(HygieneSymObj)

  SymPtr sym;
  SymPtr hysym;
};

struct NativeProcObj : public RefObject {
  NativeProcObj(SymPtr s, CProc f, int n, bool rest):
    var(s), cf(f), complexid(-1), argnum(n), argrest(rest) {}

  NativeProcObj(SymPtr s, int i):
    var(s), complexid(i), argnum(-1), argrest(false) {
      cf.cp0 = NULL;
    }

  bool iscomplex() { return complexid >= 0; }

  Visit1(var)
  GetSize(NativeProcObj)

  SymPtr var;
  CProc cf;
  int argnum;
  bool argrest;

  int complexid;
};

struct InputPortObj : public RefObject {
  InputPortObj(): fname(NULL), file(NULL), size(0), n(0), eof(false) {}

  virtual void close() {
    if (file) {
      fclose(file);
      file = NULL;
      size = 0;
    }
    eof = true;
  }
  virtual void finz(VM* vm);
  Visit1(fname)
  GetSize(InputPortObj)

  void read(VM* vm, ValueT* vt);
  int peekchar() { return n < size ? buff[n] : fillbuff(0); }
  int readchar() { return n < size ? buff[n++] : fillbuff(1); }
  int nextc() { return readchar(); }
  void unreadchar(int c) { if (n > 0) n--; }
  virtual int fillbuff(int initn) {
    if (!file) return -1;
    if (eof) return -1;

    /* A terminal delivers input line by line, so a full-buffer fread would
       block until sizeof(buff) bytes arrive.  Ask stdio for one byte there. */
    size_t want = sizeof(buff);
#if defined(SCM_PLATFORM_WINDOWS)
    if (_isatty(_fileno(file))) want = 1;
#elif defined(SCM_PLATFORM_APPLE) || defined(SCM_PLATFORM_LINUX)
    if (isatty(fileno(file))) want = 1;
#else
    /* WASM and other platforms: keep the bulk fread path */
#endif

    size = (int)fread(buff, 1, want, file);
    if (size > 0)
      return (n = initn, buff[0]);

    eof = true;
    return -1;
  }

  uchar buff[32];
  int n;
  int size;
  bool eof;

  StrPtr fname;
  FILE* file;
};

struct InputPortStrObj : public InputPortObj {
  InputPortStrObj(): srcpos(0), srcstr(NULL) {}

  virtual void close() {
    srcstr = NULL;
    srcpos = 0;
    n = 0;
    size = 0;
    eof = true;
  }
  Visit2(fname, srcstr)
  GetSize(InputPortStrObj)

  virtual int fillbuff(int initn) {
    if (eof) return -1;
    if (!srcstr || srcpos >= srcstr->len) {
      eof = true;
      return -1;
    }
    buff[0] = (uchar)srcstr->str[srcpos++];
    n = initn;
    size = 1;
    return buff[0];
  }

  int srcpos;
  StrPtr srcstr;
};

struct OutputPortObj : public RefObject {
  virtual void close() = 0;
  virtual int write(VM* vm, ValueT* vt) = 0;
  virtual int writestr(const char* str) { return writestr(str, strlen(str)); }
  virtual int writestr(const char* str, int len) = 0;
  virtual int writechar(char c) = 0;
  void finz(VM* vm) {
    close();
    RefObject::finz(vm);
  }
  virtual int flush() { return 0; }
};

struct OutputPortStrObj : public OutputPortObj {
  OutputPortStrObj(VM* vm): strbuf(vm), closed(false) {}

  /* Keep strbuf alive after close: get-output-string may read it afterwards.
     The buffer is released by Lbuffer's destructor when the port is collected. */
  virtual void close() { closed = true; }
  virtual int write(VM* vm, ValueT* vt);
  virtual int writestr(const char* str, int len) { strbuf.put(str, len); return len; }
  virtual int writechar(char c) { strbuf.put(c); return c; }
  StrObj* getstr(VM* vm) {
    return vm->strintern(strbuf.buf ? strbuf.buf : "", strbuf.count);
  }

  GetSize(OutputPortStrObj)

  bool closed;
  Lbuffer strbuf;
};

struct OutputPortFileObj : public OutputPortObj {
  OutputPortFileObj(): fname(NULL), file(NULL) {}

  virtual void close() {
    if (file && fname) {
      fclose(file);
      file = NULL;
    }
  }
  virtual int write(VM* vm, ValueT* vt);
  virtual int writestr(const char* str, int len) {
    if (!file) return -1;
    fwrite(str, 1, len, file);
    fflush(file);
    return 1;
  }
  virtual int writechar(char c) {
    if (!file) return -1;
    putc(c, file);
    fflush(file);
    return c;
  }
  virtual int flush() { if(file) fflush(file); return 0; }
  Visit1(fname)
  GetSize(OutputPortFileObj)

  StrPtr fname;
  FILE* file;
};

struct AnnotationObj : public RefObject {
  AnnotationObj() : line(-1), scopeNext(NULL) {}

  Visit1(vt)
  GetSize(AnnotationObj)

  ValueT vt;
  int line;
  AnnotationObj* scopeNext;  /* live-object list owned by the active AnnoScope */
};

/* One invocation of the reader/compiler owns its annotations.  They are not
   registered in RefObjGroup, so an ordinary sweep cannot see them; a full
   collection sweeps every active scope explicitly, and the destructor frees
   whatever is left when compilation ends (normally or by exception). */
struct AnnoScope {
  explicit AnnoScope(VM* v);
  ~AnnoScope();

  AnnotationObj* alloc(VM* v);
  void sweep(VM* v);

  VM* vm;
  AnnoScope* prev;
  AnnotationObj* liveHead;
};

struct ClosureObj : public RefObject {
  ClosureObj(int no): n(no), lambda(NULL) {
    for (int i = 1; i < n ; i++)
      new (&outers[i]) ValueT();
  }

  static int totalsize(int n) {
    return (sizeof(ClosureObj) + sizeof(ValueT) * (n-1));
  }
  virtual int getsize() { return totalsize(n); }
  virtual void visit(VM* vm);
  void initouters(VM*, StackSegment* seg, ValueT* base, ValueT* encbox);

  LambdaPtr lambda;
  short n;
  ValueT outers[1];
};

enum PromiseState { PROMISE_NONE, PROMISE_LAZY, PROMISE_EAGER };
struct PromiseCellObj : public RefObject {
  PromiseCellObj(): clo(NULL) { setundefined(&val); state = PROMISE_NONE; }

  virtual void visit(VM* vm);
  GetSize(PromiseCellObj)

  PromiseState state;
  ClosureObj* clo;
  ValueT val;
};

struct PromiseObj : public RefObject {
  PromiseObj(): cell(NULL) { }

  virtual void visit(VM* vm) { Check(cell); }  /* cell is its own GC object */
  GetSize(PromiseObj)

  PromiseCellObj* cell;
};

#define DW_BEFORE 1
#define DW_BODY   2
#define DW_AFTER  3

struct DynamicWindObj : public RefObject {
  DynamicWindObj(): state(-1), istail(false), parent(NULL) {}

  Visit5(parent, before, body, after, retval);
  GetSize(DynamicWindObj)

  DynamicWindObj* parent;

  ValueT before;
  ValueT body;
  ValueT after;

  int state;
  bool istail;
  ValueT retval;
};

struct ContinuationObj : public RefObject {
  ContinuationObj(CallFrame* s, ValueT* base, bool istail);
  virtual void detach(VM* vm);   /* unfreeze segments while frames are alive */
  virtual void finz(VM* vm);
  Visit3(frm, base, dywind)
  GetSize(ContinuationObj)
  CallFrame* frm;
  ValueT* base;
  DynamicWindObj* dywind;
  int dystage;
  bool tail; // the call/cc that captured it was in tail position
};

class Reader {
public:
  virtual ~Reader() {}
  virtual int nextc() = 0;
  virtual void unread(int) = 0;
};

class ReaderPort : public Reader {
public:
  ReaderPort(InputPortObj* p):port(p) {}
  virtual int nextc() { return port->readchar(); }
  virtual void unread(int c) { port->unreadchar(c); }
  InputPortObj* port;
};

class ReaderF : public Reader {
public:
  ReaderF(const char* filename):n(0) {
    file = fopen(filename, "r");
    if (file == NULL) {
      Print("error read file %s", filename);
      throw "ReadError: failed to read file";
    }

    Debug(Print("read file from %s\n", filename));

    size = fread(buff, 1, sizeof(buff), file);
  }

  ~ReaderF() { if (file) { fclose(file); file = NULL; } }

  virtual int nextc() { return n < size ? buff[n++] : fillbuff(1); }
  virtual void unread(int c) { n--; }
  int fillbuff(int initn) {
    size = fread(buff, 1, sizeof(buff), file);
    if (size > 0)
      return (n=initn, buff[0]);
    else
      return -1;
  }

  FILE* file;
  uchar buff[32];
  int n;
  int size;
};

class ReaderS : public Reader {
public:
  ReaderS(const char* p): buff(p), n(0) {
    size = strlen(p);
  }

  virtual int nextc() { return n < size ? buff[n++] : -1; }
  virtual void unread(int c) { n--; }

  const char* buff;
  int n;
  int size;
};

class ReaderI : public Reader {
public:
  ReaderI(VM* v): lexer(NULL),buff(v),n(0) {}

  void prompt(char c) {
    if (c)
      putc(c, stdout);
    putc(' ', stdout);
    fflush(stdout);
  }

  virtual int nextc() { return n < buff.count ? buff.buf[n++] : fillbuff(1); }
  virtual void unread(int c) { n--; }

  int fillbuff(int);
  Lexer* lexer;
  Lbuffer buff;
  int n;
};

#define READ_END -1

enum TokenType {
	TOKEN_UNKNOWN,
	TOKEN_END,
	TOKEN_NUM,
  TOKEN_CHAR,
	TOKEN_STRING,
	TOKEN_DOT,
  TOKEN_VECTOR,
	TOKEN_LEFT_PAREN,
	TOKEN_RIGHT_PAREN,
	TOKEN_SYMBOL,
  TOKEN_BOOL,
	TOKEN_QUOTE,
	TOKEN_UNQUOTE,
	TOKEN_UNQUOTE_SPLICING,
	TOKEN_QUASIQUOTE,
  TOKEN_MAX,
};

class Lexer {
public:
  Lexer(VM* v, Reader* r):anno(true),
                          vm(v), reader(r), buff(v), aheadToken(TOKEN_UNKNOWN),linenum(1),
                          srcname(NULL) {
    nextc();
  }

  void setsource(const char* s) { srcname = s; }
  VM* getvm() { return vm; }
  const char* getsource() { return srcname; }
  bool anno;
  int aheadToken;
  void readOne(ValueT* v);
  void unread() { if (curchar != READ_END) reader->unread(curchar); }
protected:
  void nextc() { curchar = reader->nextc(); }
  void plusline();
  int dLex();
protected:
  int readNum(char init);
  int readNum();
  int readString();
  int readChar();
  int readBool();
  int readSymbol(char init);
  int readSymbol();

  void readValueT(ValueT* v);
  void readListT(ValueT* v);
  void readListT0(ValueT* v);
  void readVector(ValueT* v);
protected:
  VM* vm;

  bool readT;
  uchar readC;

  Lbuffer buff;
  Reader* reader;

  int curchar;
  int startline;
  int linenum;
  const char* srcname;
};

};

// scmapi.h declares the C-facing extension API (registry / tostring / predicates /
// constructors / table access / error). Every file only needs to include "vm.h".
#include "scmapi.h"
