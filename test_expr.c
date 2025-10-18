#include "expr.h"
#include "tables.h"
#include "record_mgr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>



int main() {
  char *names[] = {"a","b"};
  DataType dts[] = {DT_INT, DT_STRING};
  int lens[] = {0, 4};
  int keys[] = {0};
  Schema *s = createSchema(2, names, dts, lens, 1, keys);

  Record *r; createRecord(&r, s);
  Value *v1; MAKE_VALUE(v1, DT_INT, 42); setAttr(r, s, 0, v1);
  Value *v2; MAKE_STRING_VALUE(v2, "hi!!"); setAttr(r, s, 1, v2);

  Expr *lhs; MAKE_ATTRREF(lhs, 0);
  Expr *rhs; MAKE_CONS(rhs, v1);
  Expr *cmp; MAKE_BINOP_EXPR(cmp, lhs, rhs, OP_COMP_EQUAL);
  Value *out;
  evalExpr(r, s, cmp, &out);
  printf("equal? %s\n", out->v.boolV? "true":"false");
  return 0;
}
