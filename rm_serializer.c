#include "tables.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

char *serializeSchema(Schema *schema) {
  char *buf = (char*)malloc(1024); buf[0]='\0'; strcat(buf, "(");
  for (int i=0;i<schema->numAttr;i++) {
    strcat(buf, schema->attrNames[i]); strcat(buf, ":");
    switch (schema->dataTypes[i]) {
      case DT_INT: strcat(buf, "INT"); break;
      case DT_FLOAT: strcat(buf, "FLOAT"); break;
      case DT_BOOL: strcat(buf, "BOOL"); break;
      case DT_STRING: { char t[32]; sprintf(t, "STRING[%d]", schema->typeLength[i]); strcat(buf, t);} break;
    }
    if (i+1<schema->numAttr) strcat(buf, ",");
  }
  strcat(buf, ")"); return buf;
}
char *serializeRecord(Record *record, Schema *schema) {
  char *buf = (char*)malloc(1024); buf[0]='\0'; strcat(buf, "<");
  for (int i=0;i<schema->numAttr;i++) { char *a = serializeAttr(record, schema, i); strcat(buf, a); free(a); if (i+1<schema->numAttr) strcat(buf, ","); }
  strcat(buf, ">"); return buf;
}
char *serializeAttr(Record *record, Schema *schema, int attrNum) {
  char *buf = (char*)malloc(256); int off=0;
  for (int i=0;i<attrNum;i++) { switch (schema->dataTypes[i]) { case DT_INT: off+=sizeof(int); break; case DT_FLOAT: off+=sizeof(float); break; case DT_BOOL: off+=sizeof(bool); break; case DT_STRING: off+=schema->typeLength[i]; break; } }
  char *base = record->data + off;
  switch (schema->dataTypes[attrNum]) {
    case DT_INT: { int v; memcpy(&v, base, sizeof(int)); sprintf(buf, "%d", v);} break;
    case DT_FLOAT: { float v; memcpy(&v, base, sizeof(float)); sprintf(buf, "%g", v);} break;
    case DT_BOOL: { bool v; memcpy(&v, base, sizeof(bool)); sprintf(buf, "%s", v?"true":"false");} break;
    case DT_STRING: { int len = schema->typeLength[attrNum]; char *s=(char*)malloc(len+1); memcpy(s, base, len); s[len]='\0'; sprintf(buf, "%s", s); free(s);} break;
  }
  return buf;
}
char *serializeValue(Value *val) { char *buf = (char*)malloc(256); switch (val->dt) { case DT_INT: sprintf(buf, "%d", val->v.intV); break; case DT_FLOAT: sprintf(buf, "%g", val->v.floatV); break; case DT_BOOL: sprintf(buf, "%s", val->v.boolV?"true":"false"); break; case DT_STRING: sprintf(buf, "%s", val->v.stringV); break; } return buf; }
char *serializeTableInfo(struct RM_TableData *rel) { char *s = serializeSchema(rel->schema); char *buf = (char*)malloc(strlen(s)+64); sprintf(buf, "Table %s %s", rel->name, s); free(s); return buf; }
char *serializeTableContent(struct RM_TableData *rel) { char *buf = (char*)malloc(32); sprintf(buf, "Content"); return buf; }
