#pragma once
// =====================================================================
// scmapi.h — Scheme extension (stub) API
//
// Design principles:
//   · Strict typing: no implicit conversion. 2.0 is NOT treated as 2.
//   · No type enum exposed; integers/floats use vm.h's scm_int/scm_float,
//     chars use scm_char (= uchar).
//   · Rest parameters are read through a ValueTArgs cursor — no array and no
//     pair list packed for the stub.
//   · Errors print only "expected <type>, got <value>".
//   · Registration reuses the existing mechanism: RegCProc[] + regcfunc.
//
//
// ── 1. Function signatures ─────────────────────────────
//   fixed N args: static ValueT fn(VM* vm, ValueT* p1, ..., ValueT* pN);
//   rest:         static ValueT fn(VM* vm, ValueTArgs* args);
//                 static ValueT fn(VM* vm, ValueT* p1, ValueTArgs* args);
//                 (read remaining args with scm_args_next; no pair list is
//                  packed for the stub)
//
// ── 2. Registration (same as builtin libs, no new macros) ─
//   static const RegCProc myext[] = {
//     RegCProc("my-add", scm_stub_my_add),        // CProc2 → fixed 2 args
//     RegCProc("my-sum", scm_stub_my_sum),        // CProcVar0 → cursor rest
//     RegCProc(NULL, -1)
//   };
//   scm_register_lib(vm, myext);   // bulk-register; arity inferred from the fn type
//
// ── 3. Type API ─────────────────────────────────────────
//   if (scm_is_string(vm, p)) { ... }              // branch by type
//   scm_int x = scm_get_int(vm, p);                // strict: integer only
//   scm_float f = scm_get_float(vm, p);            // strict: float only
//   ValueT r = scm_make_int(vm, x);                // build; return it
//   return_void();                                 // return void
// =====================================================================

#if defined(_WIN32) && defined(SCMAPI_EXPORTS)
#define SCM_API extern __declspec(dllexport)
#elif defined(_WIN32)
#define SCM_API extern __declspec(dllimport)
#else
#define SCM_API extern
#endif

// scm_Debug (frame info struct) comes from scmdebug.h, which is
// self-contained and safe to include here.
#include "scmdebug.h"

namespace Scheme {

// All host-provided `const char*` arguments must be NUL-terminated.  For
// functions that also take an explicit input length `len`, it is the byte
// length excluding the terminator.

// ---------- type predicates (dispatch branches by arg type) ----------
SCM_API bool scm_is_int(VM* vm, ValueT* p);      // plain integer only (big not exposed yet)
SCM_API bool scm_is_float(VM* vm, ValueT* p);
SCM_API bool scm_is_string(VM* vm, ValueT* p);
SCM_API bool scm_is_bool(VM* vm, ValueT* p);
SCM_API bool scm_is_true(VM* vm, ValueT* p);     // the #t value only
SCM_API bool scm_is_false(VM* vm, ValueT* p);    // the #f value only
SCM_API bool scm_is_char(VM* vm, ValueT* p);
SCM_API bool scm_is_symbol(VM* vm, ValueT* p);   // interned symbol
SCM_API bool scm_is_pair(VM* vm, ValueT* p);     // non-empty list
SCM_API bool scm_is_list(VM* vm, ValueT* p);     // pair or '()
SCM_API bool scm_is_null(VM* vm, ValueT* p);
SCM_API bool scm_is_vector(VM* vm, ValueT* p);
SCM_API bool scm_is_table(VM* vm, ValueT* p);

// ---------- getters (strict; error: expected <type>, got <value>) ----------
SCM_API scm_int     scm_get_int(VM* vm, ValueT* p);
SCM_API scm_float   scm_get_float(VM* vm, ValueT* p);
SCM_API const char* scm_get_string(VM* vm, ValueT* p, int* len);
SCM_API bool        scm_get_bool(VM* vm, ValueT* p);
SCM_API scm_char    scm_get_char(VM* vm, ValueT* p);

// ---------- list access (pair list; all return ValueT* slots) ----------
SCM_API ValueT* scm_car(VM* vm, ValueT* p);
SCM_API ValueT* scm_cdr(VM* vm, ValueT* p);
SCM_API ValueT* scm_caar(VM* vm, ValueT* p);
SCM_API ValueT* scm_cadr(VM* vm, ValueT* p);
SCM_API ValueT* scm_cdar(VM* vm, ValueT* p);
SCM_API ValueT* scm_cddr(VM* vm, ValueT* p);
SCM_API ValueT* scm_caaar(VM* vm, ValueT* p);
SCM_API ValueT* scm_caadr(VM* vm, ValueT* p);
SCM_API ValueT* scm_cadar(VM* vm, ValueT* p);
SCM_API ValueT* scm_caddr(VM* vm, ValueT* p);
SCM_API ValueT* scm_cdaar(VM* vm, ValueT* p);
SCM_API ValueT* scm_cdadr(VM* vm, ValueT* p);
SCM_API ValueT* scm_cddar(VM* vm, ValueT* p);
SCM_API ValueT* scm_cdddr(VM* vm, ValueT* p);
SCM_API ValueT* scm_caaaar(VM* vm, ValueT* p);
SCM_API ValueT* scm_caaadr(VM* vm, ValueT* p);
SCM_API ValueT* scm_caadar(VM* vm, ValueT* p);
SCM_API ValueT* scm_caaddr(VM* vm, ValueT* p);
SCM_API ValueT* scm_cadaar(VM* vm, ValueT* p);
SCM_API ValueT* scm_cadadr(VM* vm, ValueT* p);
SCM_API ValueT* scm_caddar(VM* vm, ValueT* p);
SCM_API ValueT* scm_cadddr(VM* vm, ValueT* p);
SCM_API ValueT* scm_cdaaar(VM* vm, ValueT* p);
SCM_API ValueT* scm_cdaadr(VM* vm, ValueT* p);
SCM_API ValueT* scm_cdadar(VM* vm, ValueT* p);
SCM_API ValueT* scm_cdaddr(VM* vm, ValueT* p);
SCM_API ValueT* scm_cddaar(VM* vm, ValueT* p);
SCM_API ValueT* scm_cddadr(VM* vm, ValueT* p);
SCM_API ValueT* scm_cdddar(VM* vm, ValueT* p);
SCM_API ValueT* scm_cddddr(VM* vm, ValueT* p);
SCM_API int     scm_list_len(VM* vm, ValueT* list);
// Length of a proper list, or -1 when the value is not one (a dotted pair or
// a non-list).  Unlike scm_list_len, this never throws on a dotted pair.
SCM_API int     scm_proper_list_len(VM* vm, ValueT* list);
SCM_API ValueT* scm_list_ref(VM* vm, ValueT* list, int i);   // i-th element slot (0-based)

// Search helpers.  Each walks a proper list and returns the slot it found:
// assq/assv/assoc return the matching element pair, memq/memv/member the tail
// starting at the match.  No match yields #f (the #f slot), so a Scheme-facing
// host function can return the result unchanged.  Comparisons: assq/memq use
// eq?, assv/memv use eqv?, assoc/member use equal?.  A non-list or an improper
// list is an error, as is an alist element that is not a pair.
SCM_API ValueT* scm_assq(VM* vm, ValueT* key, ValueT* alist);
SCM_API ValueT* scm_assv(VM* vm, ValueT* key, ValueT* alist);
SCM_API ValueT* scm_assoc(VM* vm, ValueT* key, ValueT* alist);
SCM_API ValueT* scm_memq(VM* vm, ValueT* obj, ValueT* list);
SCM_API ValueT* scm_memv(VM* vm, ValueT* obj, ValueT* list);
SCM_API ValueT* scm_member(VM* vm, ValueT* obj, ValueT* list);

// ---------- constructors (return ValueT) ----------
SCM_API ValueT scm_make_int(VM* vm, scm_int x);
SCM_API ValueT scm_make_float(VM* vm, scm_float x);
SCM_API ValueT scm_make_bool(VM* vm, bool b);
SCM_API ValueT scm_make_char(VM* vm, scm_char c);
SCM_API ValueT scm_make_string(VM* vm, const char* s);             // len = strlen(s)
SCM_API ValueT scm_make_string(VM* vm, const char* s, int len);    // s NUL-terminated; len excludes it
// Interned symbol: the same name always yields an eq? value, and the symbol
// stays alive as long as the VM does (the intern table roots it).
SCM_API ValueT scm_make_symbol(VM* vm, const char* s);             // len = strlen(s)
SCM_API ValueT scm_make_symbol(VM* vm, const char* s, int len);    // s NUL-terminated; len excludes it
SCM_API ValueT scm_make_vector(VM* vm, int n);
SCM_API ValueT scm_make_list(VM* vm, ValueT* items, int n);
SCM_API ValueT scm_make_pair(VM* vm, ValueT* a, ValueT* b);
SCM_API ValueT scm_make_table(VM* vm);
SCM_API void   scm_vector_set(VM* vm, ValueT* vec, int i, ValueT v);
SCM_API ValueT scm_vector_ref(VM* vm, ValueT* vec, int i);
SCM_API int    scm_vector_len(VM* vm, ValueT* vec);
SCM_API void   scm_table_set(VM* vm, ValueT* tbl, ValueT* key, ValueT val);
SCM_API ValueT scm_table_ref(VM* vm, ValueT* tbl, ValueT* key);
// Value of tbl[key], or null when the key is absent.  Unlike scm_table_ref,
// this never throws on a missing key (like scm_registry_get).
SCM_API ValueT scm_table_get(VM* vm, ValueT* tbl, ValueT* key);

// ---------- error (throws Scheme exception after printing fmt) ----------
SCM_API void scm_error(VM* vm, const char* fmt, ...);

// ---------- global registry (GC-root value slots) ----------
// Registry is a ValueT field on GlobalVM and traced by GC (GlobalVM::fullmark),
// so values survive across calls.
SCM_API void scm_registry_set(VM* vm, const char* name, ValueT v);
SCM_API ValueT scm_registry_get(VM* vm, const char* name);   // null when absent
SCM_API void scm_registry_unset(VM* vm, const char* name);   // remove a slot (stores null)

// ---------- global variables (Scheme top-level environment) ----------
// Define or update a top-level variable, like `(define name value)` written at
// the top level.  Scheme code sees the value immediately; the slot is
// GC-rooted by the global environment, so it survives across calls.
SCM_API void   scm_set_global(VM* vm, const char* name, ValueT v);
// Value of a top-level variable; null when it is not defined.
SCM_API ValueT scm_get_global(VM* vm, const char* name);

// Installs `mt` as the metatable of the global environment: reads of names
// not present in the global table follow mt.__index, and writes to such
// names follow mt.__newindex.  __index and
// __newindex may be tables or procedures.  A procedure __index returning the
// undefined value means the name stays absent; a procedure __newindex
// returning #f declines the write and the table stores the value normally.
// This lets an embedder expose a virtual global (e.g. a response status
// backed by host state) without adding a slot to the global table.
SCM_API void scm_set_global_metatable(VM* vm, ValueT* mt);

// ---------- VM entry ----------
SCM_API VM* scm_create_vm(ScmAlloc a = salloc, void* ud = NULL);
SCM_API void scm_destroy_vm(VM* vm);

// ---------- garbage collection ----------
// Runs a complete stop-the-world collection now: marks from all VM roots
// (global environment, registry, constants, live frames and registered
// stack slots) and frees every unreachable object.
//
// Contract: the host must own no *unregistered* ValueT across this call.  A
// value is registered when it lives in the registry, a global, a reachable
// Scheme object, or an Sgcvar slot.  Values the host keeps in its own C++
// locals must be copied into the registry (or re-rooted) before collecting,
// then read back afterwards -- a bare ValueT sitting in a local is invisible
// to the collector and its object may be freed.
//
// Safe points: end of scm_eval_string / loadfile already collects, so a
// request-scoped host can simply let each request collect on exit.  Long
// lived hosts holding one VM call this every N requests (or on a memory
// threshold) instead.
SCM_API void scm_gc_collect(VM* vm);

// Bytes currently held by the VM: allocations minus frees, including the
// pair cache.  Useful as a host-side health signal (after scm_gc_collect it
// is the live set) and for tests.
SCM_API long scm_gc_live_bytes(VM* vm);

// ---------- host library registration & eval (embedding helpers) ----------
// Registers a library of host functions.  funcs is a
// NULL-terminated RegCProc array (last entry RegCProc(NULL, -1)) in exactly
// the style the builtin libraries use (see SCMMath::init): the RegCProc
// constructor infers the arity from the function type; a ValueTArgs* tail
// parameter marks a variadic (cursor) function.  Used by the nginx module to provide
// `ngx-say`: the scheme code calls it to hand strings to nginx, which
// writes them into its own output chain -- the host never touches the VM's
// IO streams.
SCM_API void scm_register_lib(VM* vm, const RegCProc* funcs);

// Creates a native C procedure value WITHOUT binding it into genv (unlike
// scm_register_lib, which defines a global for each entry).  `def` is built
// exactly like a registration entry: the RegCProc constructor infers the
// arity from the function type, a ValueTArgs* tail parameter marks a
// variadic (cursor) function, and the name is used only for debugging/display.  Plain C
// function entries only.  Typical use is metatable callbacks that must not
// be reachable as script globals.  The returned value is unrooted: store it
// into a root (an Sgcvar slot or a reachable table) before the next
// allocation.
SCM_API ValueT scm_make_native_proc(VM* vm, const RegCProc& def);

// Evaluates `s` (NUL-terminated; `len` excludes the terminator) and returns
// the value of the last expression.  Throws like evalstr (const char*).
SCM_API ValueT scm_eval_string(VM* vm, const char* s, int len);

// Compiles `s` (NUL-terminated; `len` excludes the terminator) without
// executing it.  The source is wrapped in one (begin ...) form and compiled by
// VM::compile into a reusable, no-vars top-level closure (top-level define
// writes genv).
SCM_API ValueT scm_compile(VM* vm, const char* s, int len);

// Compiles `s` in the hash-table `env` instead of genv. `s` must be
// NUL-terminated; `len` excludes the terminator. Installs { __index = genv }
// on `env`, then VM::compile uses `env` as the closure's outers[0], so
// define/set! write into `env` while missing reads fall back to genv.
// The caller keeps `env` alive for the closure's lifetime; genv itself is not
// accepted.
SCM_API ValueT scm_compile(VM* vm, ValueT* env, const char* s, int len);

// Applies a closure / native proc to `argv`.  Reuses GlobalVM::pcall:
// returns true on success and stores the result in *out; on error returns
// false and stores the error string in *out.
SCM_API bool scm_apply(VM* vm, ValueT* fn, ValueT** argv, int argc, ValueT* out);

// Set the RNG seed for random-integer / random-real.  Call once before
// running a script to make its random sequence deterministic and reproducible
// across replicas.
SCM_API void scm_set_rng_seed(VM* vm, scm_uint seed);

// ---------- option args / type names (all take VM only; GlobalVM is never exposed) ----------
SCM_API scm_int      scm_opt_int(VM* vm, ValueT* p, scm_int def);  // nil/absent -> def, non-integer -> error
SCM_API bool         scm_is_none_or_nil(VM* vm, ValueT* p);         // absent arg (NULL p) or null
SCM_API const char*  scm_typename(VM* vm, ValueT* p);              // static type name (never GC'd)

// ---------- lightuserdata (tagged raw pointer; no payload, no GC) ----------
// The pointed-to object is never traced or finalized by the VM: its lifetime
// must be managed by the embedder and stay valid while the value is reachable.
SCM_API ValueT scm_make_lightuserdata(VM* vm, void* p);   // wrap a raw pointer as a lightuserdata value
SCM_API bool    scm_is_lightuserdata(VM* vm, ValueT* p);  // type predicate
SCM_API void*   scm_to_lightuserdata(VM* vm, ValueT* p);  // unwrap; raises an error on non-lightuserdata

// ---------- full userdata (GC-owned pointer with destructor + metatable) ----------
// Hands `p` to the VM: when the value becomes unreachable the GC calls
// dtor(p) (if non-null) once, then reclaims the wrapper.  After the call
// the embedder must not free `p` or keep using it.
//
// Each full userdata carries a GC-managed metatable (a hash-table, initially
// none).  Type identity is by object identity: scm_check_userdata /
// scm_test_userdata compare against a *named* metatable registered under
// `name`.  The metatable may also carry __name (used by tostring/typename)
// and __index / __newindex (field access + method dispatch).
SCM_API ValueT scm_make_userdata(VM* vm, void* p, UserDataDtor dtor);
SCM_API bool    scm_is_userdata(VM* vm, ValueT* p);  // type predicate
SCM_API void*   scm_to_userdata(VM* vm, ValueT* p);  // unwrap; raises on a non-userdata (no type check)

// Named metatables, stored in the VM registry.
// new: create-and-register on first call, return the existing one afterwards,
//      and set __name = name when first created.
// get: look up by name, return null when absent.
SCM_API ValueT scm_new_usermetatable(VM* vm, const char* name);
SCM_API ValueT scm_get_usermetatable(VM* vm, const char* name);

// Per-userdata metatable access.
// Passing a null/undefined mt clears it.  Returns null when the value is not
// a userdata.
SCM_API void   scm_set_userdata_metatable(VM* vm, ValueT* ud, ValueT* mt);
SCM_API ValueT scm_get_userdata_metatable(VM* vm, ValueT* ud);

// One GC-tracked value slot per userdata, for host-associated script state.
// Any Scheme value may be stored; it is kept alive while the userdata is
// reachable.  Null/undefined means no value.  Defaults to null.
SCM_API void   scm_set_uservalue(VM* vm, ValueT* ud, ValueT* val);
SCM_API ValueT scm_get_uservalue(VM* vm, ValueT* ud);

// Type-checked unwrap: compare the userdata's metatable against the named
// metatable by identity.  check raises on mismatch, test returns NULL.
SCM_API void*  scm_check_userdata(VM* vm, ValueT* p, const char* name);
SCM_API void*  scm_test_userdata(VM* vm, ValueT* p, const char* name);
// Display name from metatable.__name, or "userdata" (static, never GC'd).
SCM_API const char* scm_userdata_typename(VM* vm, ValueT* p);

// ---------- value -> string (write semantics) ----------
// Result is a Scheme string.  The returned pointer is
// valid only until the next scm_tostring call (the result is kept in the registry
// internal slot "~tostring", which the next call overwrites); callers that need
// the text across VM/GC activity must copy it (strdup) or hold the string ValueT
// (e.g. via scm_registry_set).
SCM_API const char* scm_tostring(VM* vm, ValueT* p, int* len);

// ---------- debugger (Phase 2) ----------
// Installs a C hook, in the shape of lua_sethook: `mask` selects the events
// (SCM_MASKCALL / SCM_MASKRET / SCM_MASKLINE / SCM_MASKCOUNT), `count` is the
// instruction interval of the count event and is 0-safe for the others.  A
// NULL fn (or mask 0) turns the hook off again.
//
// There is one slot, exactly like Lua: installing a hook drops whatever was
// installed before, so a host hook and the script's own debug-sethook cannot
// both be active.  The hook runs on the VM's thread, at an instruction
// boundary, and may call back into the API.
//
// A host stops a runaway script from the hook by calling scm_error (the
// analogue of lua_error): the error travels like any other, so pcall / xpcall
// and scm_apply report it -- and a script-level pcall can absorb it.  The
// hook stays installed after the error, so the next call is bounded again.
SCM_API void      scm_sethook(VM* vm, ScmHookFn fn, int mask, int count);
SCM_API ScmHookFn scm_gethook(VM* vm);      // NULL when no C hook is installed
SCM_API int       scm_gethookmask(VM* vm);
SCM_API int       scm_gethookcount(VM* vm); // reload interval of the count event

// The inspected chain: the hook-paused chain while a hook runs, the live
// chain otherwise.  scm_getstack fills 'ar' from the frame 'level' calls
// deep (0 = innermost) and returns false when the level is out of range;
// ar->i_frm stays valid only while the inspected chain is alive.
SCM_API bool scm_getstack(VM* vm, int level, scm_Debug* ar);

// Frame locals/outers of the frame in 'ar'.  'n' must be within
// [0, count); 'name' receives the interned variable name (permanent).
// The setters write through to the frame slot (boxed variables deref the
// box); uninitialized slots hold the void value.
SCM_API int  scm_localcount(VM* vm, const scm_Debug* ar);
SCM_API bool scm_getlocal(VM* vm, const scm_Debug* ar, int n,
                          const char** name, ValueT* out);
SCM_API bool scm_setlocal(VM* vm, const scm_Debug* ar, int n, ValueT* value);
SCM_API int  scm_outercount(VM* vm, const scm_Debug* ar);
SCM_API bool scm_getouter(VM* vm, const scm_Debug* ar, int n,
                          const char** name, ValueT* out);
SCM_API bool scm_setouter(VM* vm, const scm_Debug* ar, int n, ValueT* value);

// Traceback text of the inspected chain as a Scheme string; 'msg' (may be
// NULL) becomes the first line.
SCM_API ValueT scm_traceback(VM* vm, const char* msg);

// ---------- void return macro (contains return; just write return_void();) ----------
#define return_void() return (*Svoidref)

} // namespace Scheme
