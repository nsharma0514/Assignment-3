#include "record_mgr.h"
#include "buffer_mgr.h"
#include "storage_mgr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main() {
  initRecordManager(NULL);
  char *names[] = {"id","name"};
  DataType dts[] = {DT_INT, DT_STRING};
  int lens[] = {0, 5};
  int keys[] = {0};
  Schema *schema = createSchema(2, names, dts, lens, 1, keys);

  char fname[] = "table_r.tbl";
  createTable(fname, schema);
  RM_TableData rel; openTable(&rel, fname);
  rel.schema = schema;

  for (int i=0;i<3;i++) {
    Record *r; createRecord(&r, schema);
    Value *id; MAKE_VALUE(id, DT_INT, i+1); setAttr(r, schema, 0, id);
    Value *nm; MAKE_STRING_VALUE(nm, "abcde"); setAttr(r, schema, 1, nm);
    insertRecord(&rel, r);
    printf("inserted RID=(%d,%d)\n", r->id.page, r->id.slot);
    freeVal(id); freeVal(nm); freeRecord(r);
  }
  printf("tuples=%d\n", getNumTuples(&rel));

  Expr *lhs; MAKE_ATTRREF(lhs, 0);
  Value *two; MAKE_VALUE(two, DT_INT, 2);
  Expr *rhs; MAKE_CONS(rhs, two);
  Expr *cmp; MAKE_BINOP_EXPR(cmp, lhs, rhs, OP_COMP_EQUAL);
  RM_ScanHandle sh; startScan(&rel, &sh, cmp);
  Record *out; createRecord(&out, schema);
  while (next(&sh, out) == RC_OK) {
    Value *v; getAttr(out, schema, 0, &v);
    printf("scan id=%d\n", v->v.intV);
    freeVal(v);
  }
  closeScan(&sh);

  closeTable(&rel);
  deleteTable(fname);
  freeSchema(schema);
  shutdownRecordManager();
  return 0;
}
