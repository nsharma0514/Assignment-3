#include "expr.h"
#include <stdlib.h>
#include <string.h>

RC valueEquals (Value *left, Value *right, Value *result) {
  result->dt = DT_BOOL;
  switch (left->dt) {
    case DT_INT:   result->v.boolV = (left->v.intV == right->v.intV); break;
    case DT_FLOAT: result->v.boolV = (left->v.floatV == right->v.floatV); break;
    case DT_BOOL:  result->v.boolV = (left->v.boolV == right->v.boolV); break;
    case DT_STRING: result->v.boolV = (strcmp(left->v.stringV, right->v.stringV) == 0); break;
    default: result->v.boolV = false;
  }
  return RC_OK;
}
RC valueSmaller (Value *left, Value *right, Value *result) {
  result->dt = DT_BOOL;
  switch (left->dt) {
    case DT_INT:   result->v.boolV = (left->v.intV < right->v.intV); break;
    case DT_FLOAT: result->v.boolV = (left->v.floatV < right->v.floatV); break;
    case DT_STRING: result->v.boolV = (strcmp(left->v.stringV, right->v.stringV) < 0); break;
    default: result->v.boolV = false;
  }
  return RC_OK;
}
RC boolNot (Value *input, Value *result) { result->dt=DT_BOOL; result->v.boolV = !input->v.boolV; return RC_OK; }
RC boolAnd (Value *left, Value *right, Value *result) { result->dt=DT_BOOL; result->v.boolV = left->v.boolV && right->v.boolV; return RC_OK; }
RC boolOr  (Value *left, Value *right, Value *result) { result->dt=DT_BOOL; result->v.boolV = left->v.boolV || right->v.boolV; return RC_OK; }

RC evalExpr (Record *record, Schema *schema, Expr *expr, Value **result) {
  *result = (Value*)malloc(sizeof(Value));
  if (expr->type == EXPR_CONST) { CPVAL(*result, expr->expr.cons); return RC_OK; }
  else if (expr->type == EXPR_ATTRREF) {
    int off = 0;
    for (int i=0;i<expr->expr.attrRef;i++) {
      switch (schema->dataTypes[i]) {
        case DT_INT: off += sizeof(int); break;
        case DT_FLOAT: off += sizeof(float); break;
        case DT_BOOL: off += sizeof(bool); break;
        case DT_STRING: off += schema->typeLength[i]; break;
      }
    }
    DataType dt = schema->dataTypes[expr->expr.attrRef];
    (*result)->dt = dt;
    char *base = record->data + off;
    if (dt==DT_INT) memcpy(&(*result)->v.intV, base, sizeof(int));
    else if (dt==DT_FLOAT) memcpy(&(*result)->v.floatV, base, sizeof(float));
    else if (dt==DT_BOOL) memcpy(&(*result)->v.boolV, base, sizeof(bool));
    else if (dt==DT_STRING) { int len = schema->typeLength[expr->expr.attrRef]; (*result)->v.stringV = (char*)malloc(len+1); memcpy((*result)->v.stringV, base, len); (*result)->v.stringV[len]='\0'; }
    return RC_OK;
  } else {
    Operator *op = expr->expr.op;
    if (op->type == OP_BOOL_NOT) { Value *a,*r=(Value*)malloc(sizeof(Value)); evalExpr(record,schema,op->args[0],&a); boolNot(a,r); *result=r; freeVal(a); return RC_OK; }
    else { Value *l,*r,*out=(Value*)malloc(sizeof(Value)); evalExpr(record,schema,op->args[0],&l); evalExpr(record,schema,op->args[1],&r);
      switch(op->type){ case OP_BOOL_AND: boolAnd(l,r,out); break; case OP_BOOL_OR: boolOr(l,r,out); break; case OP_COMP_EQUAL: valueEquals(l,r,out); break; case OP_COMP_SMALLER: valueSmaller(l,r,out); break; default: out->dt=DT_BOOL; out->v.boolV=false; break; }
      *result=out; freeVal(l); freeVal(r); return RC_OK; }
  }
}
RC freeExpr (Expr *expr) { if (!expr) return RC_OK; if (expr->type == EXPR_CONST) { freeVal(expr->expr.cons); } else if (expr->type == EXPR_OP) { free(expr->expr.op->args); free(expr->expr.op); } free(expr); return RC_OK; }
void freeVal(Value *val) { if (!val) return; if (val->dt==DT_STRING && val->v.stringV) free(val->v.stringV); free(val); }
