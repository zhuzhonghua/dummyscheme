#pragma once

#undef vmdispatch
#undef vmcase
#undef vmbreak

#define vmdispatch(o) goto *disptab[o];
#define vmcase(l) L_##l:
#define vmbreak() do { pcnext(); vmfetch(); icode = GET_OP(i); vmdispatch(icode); } while (0)

static const void *const disptab[SCM_NUM_OPCODES] = {
  &&L_OP_CONS,
  &&L_OP_CONSEXT,
  &&L_OP_LIST,
  &&L_OP_LISTK,
  &&L_OP_LIST2VEC,
  &&L_OP_APPEND,
  &&L_OP_APPEND0,
  &&L_OP_APPENDEXT,
  &&L_OP_CALLAPP,
  &&L_OP_TAILCALLAPP,
  &&L_OP_LAMBDA,
  &&L_OP_PROMISE,
  &&L_OP_IFFALSEJUMP,
  &&L_OP_SETLOCAL,
  &&L_OP_SETBVAR,
  &&L_OP_SETOUT0,
  &&L_OP_DEFOUT0,
  &&L_OP_DEFLOCAL,
  &&L_OP_REFLOCAL,
  &&L_OP_REFOUT0,
  &&L_OP_REFBVAR,
  &&L_OP_SETBOX,
  &&L_OP_REFBOX,
  &&L_OP_ASSIGN,
  &&L_OP_JUMPLABEL,
  &&L_OP_RETURN,
};
