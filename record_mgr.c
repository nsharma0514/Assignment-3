#include "record_mgr.h"
#include "buffer_mgr.h"
#include "storage_mgr.h"
#include <stdlib.h>
#include <string.h>

#ifndef RC_RM_NO_MORE_TUPLES
#define RC_RM_NO_MORE_TUPLES 2001
#endif
#ifndef RC_INVALID_HANDLE
#define RC_INVALID_HANDLE 1001
#endif

typedef struct RM_TableMgmt { BM_BufferPool bp; char *fileName; int recordSize; int numTuples; int firstDataPage; } RM_TableMgmt;
typedef struct ScanMgmt { Expr *cond; RID cursor; int lastPage; } ScanMgmt;

static int computeRecordSize(Schema *schema){ int size=0; for(int i=0;i<schema->numAttr;i++){ switch(schema->dataTypes[i]){ case DT_INT: size+=sizeof(int); break; case DT_FLOAT: size+=sizeof(float); break; case DT_BOOL: size+=sizeof(bool); break; case DT_STRING: size+=schema->typeLength[i]; break; } } return size; }

static RC writeTableInfo(RM_TableMgmt *tm){ BM_PageHandle ph; pinPage(&tm->bp, &ph, 0); memset(ph.data, 0, PAGE_SIZE); memcpy(ph.data, &tm->numTuples, sizeof(int)); memcpy(ph.data+sizeof(int), &tm->recordSize, sizeof(int)); markDirty(&tm->bp, &ph); forcePage(&tm->bp, &ph); unpinPage(&tm->bp, &ph); return RC_OK; }
static RC readTableInfo(RM_TableMgmt *tm){ BM_PageHandle ph; pinPage(&tm->bp, &ph, 0); memcpy(&tm->numTuples, ph.data, sizeof(int)); memcpy(&tm->recordSize, ph.data+sizeof(int), sizeof(int)); unpinPage(&tm->bp, &ph); return RC_OK; }

static int slotsPerPage(RM_TableMgmt *tm){ int header=sizeof(int); int max=(PAGE_SIZE - header) / (tm->recordSize + 1); if(max<1) max=1; return max; }
static char* slotPtr(char *pageData, RM_TableMgmt *tm, int slot){ int header=sizeof(int); int n=slotsPerPage(tm); char *bitmap=pageData+header; char *base=bitmap+n; return base + slot * tm->recordSize; }
static unsigned char* bitmapPtr(char *pageData, RM_TableMgmt *tm){ return (unsigned char*)(pageData + sizeof(int)); }

RC initRecordManager (void *mgmtData){ (void)mgmtData; initStorageManager(); return RC_OK; }
RC shutdownRecordManager (){ return RC_OK; }

RC createTable (char *name, Schema *schema){
  SM_FileHandle fh; CHECK(createPageFile(name)); CHECK(openPageFile(name, &fh)); CHECK(ensureCapacity(2, &fh)); CHECK(closePageFile(&fh));
  BM_BufferPool bp; CHECK(initBufferPool(&bp, name, 10, RS_LRU, NULL));
  BM_PageHandle ph0; CHECK(pinPage(&bp, &ph0, 0)); memset(ph0.data, 0, PAGE_SIZE); int numTuples=0; int recordSize=computeRecordSize(schema); memcpy(ph0.data, &numTuples, sizeof(int)); memcpy(ph0.data+sizeof(int), &recordSize, sizeof(int)); CHECK(markDirty(&bp, &ph0)); CHECK(forcePage(&bp, &ph0)); CHECK(unpinPage(&bp, &ph0));
  BM_PageHandle ph1; CHECK(pinPage(&bp, &ph1, 1)); memset(ph1.data, 0, PAGE_SIZE); int used=0; memcpy(ph1.data, &used, sizeof(int)); CHECK(markDirty(&bp, &ph1)); CHECK(forcePage(&bp, &ph1)); CHECK(unpinPage(&bp, &ph1));
  CHECK(shutdownBufferPool(&bp)); return RC_OK;
}

RC openTable (RM_TableData *rel, char *name){
  if (!rel || !name) return RC_INVALID_HANDLE;
  RM_TableMgmt *tm=(RM_TableMgmt*)calloc(1,sizeof(RM_TableMgmt));
  CHECK(initBufferPool(&tm->bp, name, 10, RS_LRU, NULL));
  tm->fileName=name; tm->firstDataPage=1; CHECK(readTableInfo(tm));
  rel->mgmtData=tm; rel->name=name; return RC_OK;
}

RC closeTable (RM_TableData *rel){ if (!rel || !rel->mgmtData) return RC_INVALID_HANDLE; RM_TableMgmt *tm=(RM_TableMgmt*)rel->mgmtData; CHECK(writeTableInfo(tm)); CHECK(shutdownBufferPool(&tm->bp)); free(tm); rel->mgmtData=NULL; return RC_OK; }
RC deleteTable (char *name){ return destroyPageFile(name); }
int getNumTuples (RM_TableData *rel){ if(!rel||!rel->mgmtData) return 0; return ((RM_TableMgmt*)rel->mgmtData)->numTuples; }

static RC ensureDataPage(RM_TableMgmt *tm, int pageNum){ SM_FileHandle fh; CHECK(openPageFile(tm->fileName, &fh)); CHECK(ensureCapacity(pageNum+1, &fh)); CHECK(closePageFile(&fh)); BM_PageHandle ph; CHECK(pinPage(&tm->bp, &ph, pageNum)); int used=0; memcpy(ph.data, &used, sizeof(int)); CHECK(markDirty(&tm->bp,&ph)); CHECK(forcePage(&tm->bp,&ph)); CHECK(unpinPage(&tm->bp,&ph)); return RC_OK; }

static RC findFree(RM_TableData *rel, RID *out){ RM_TableMgmt *tm=(RM_TableMgmt*)rel->mgmtData; int nslots=slotsPerPage(tm); int page=tm->firstDataPage;
  while (1) {
    BM_PageHandle ph; RC rc=pinPage(&tm->bp,&ph,page); if(rc!=RC_OK){ CHECK(ensureDataPage(tm,page)); CHECK(pinPage(&tm->bp,&ph,page)); }
    int used=0; memcpy(&used, ph.data, sizeof(int)); unsigned char *bm=bitmapPtr(ph.data, tm);
    if (used < nslots) { for(int s=0;s<nslots;s++){ if(bm[s]==0){ out->page=page; out->slot=s; unpinPage(&tm->bp,&ph); return RC_OK; } } }
    unpinPage(&tm->bp,&ph); page++; if (page>10000) return RC_WRITE_FAILED;
  }
}

RC insertRecord (RM_TableData *rel, Record *record){
  if (!rel || !rel->schema || !rel->mgmtData || !record) return RC_INVALID_HANDLE;
  RM_TableMgmt *tm=(RM_TableMgmt*)rel->mgmtData; RID rid; CHECK(findFree(rel,&rid)); BM_PageHandle ph; CHECK(pinPage(&tm->bp,&ph,rid.page));
  int used=0; memcpy(&used, ph.data, sizeof(int)); unsigned char *bm=bitmapPtr(ph.data, tm); char *ptr=slotPtr(ph.data, tm, rid.slot);
  memcpy(ptr, record->data, tm->recordSize); if (bm[rid.slot]==0){ bm[rid.slot]=1; used++; memcpy(ph.data, &used, sizeof(int)); }
  CHECK(markDirty(&tm->bp, &ph)); CHECK(unpinPage(&tm->bp, &ph)); record->id=rid; tm->numTuples += 1; return RC_OK;
}

RC deleteRecord (RM_TableData *rel, RID id){
  if (!rel || !rel->mgmtData) return RC_INVALID_HANDLE; RM_TableMgmt *tm=(RM_TableMgmt*)rel->mgmtData; BM_PageHandle ph; CHECK(pinPage(&tm->bp,&ph,id.page));
  unsigned char *bm=bitmapPtr(ph.data, tm); int used=0; memcpy(&used, ph.data, sizeof(int)); if (bm[id.slot]) { bm[id.slot]=0; used--; if(used<0) used=0; memcpy(ph.data, &used, sizeof(int)); }
  CHECK(markDirty(&tm->bp,&ph)); CHECK(unpinPage(&tm->bp,&ph)); if (tm->numTuples>0) tm->numTuples--; return RC_OK;
}

RC updateRecord (RM_TableData *rel, Record *record){
  if (!rel || !rel->mgmtData || !rel->schema) return RC_INVALID_HANDLE; RM_TableMgmt *tm=(RM_TableMgmt*)rel->mgmtData; BM_PageHandle ph; CHECK(pinPage(&tm->bp,&ph,record->id.page));
  unsigned char *bm=bitmapPtr(ph.data, tm); if (!bm[record->id.slot]) { unpinPage(&tm->bp,&ph); return RC_READ_NON_EXISTING_PAGE; }
  char *ptr=slotPtr(ph.data, tm, record->id.slot); memcpy(ptr, record->data, tm->recordSize); CHECK(markDirty(&tm->bp,&ph)); CHECK(unpinPage(&tm->bp,&ph)); return RC_OK;
}

RC getRecord (RM_TableData *rel, RID id, Record *record){
  if (!rel || !rel->mgmtData || !rel->schema) return RC_INVALID_HANDLE; RM_TableMgmt *tm=(RM_TableMgmt*)rel->mgmtData; BM_PageHandle ph; CHECK(pinPage(&tm->bp,&ph,id.page));
  unsigned char *bm=bitmapPtr(ph.data, tm); if (!bm[id.slot]) { unpinPage(&tm->bp,&ph); return RC_READ_NON_EXISTING_PAGE; }
  char *ptr=slotPtr(ph.data, tm, id.slot); memcpy(record->data, ptr, tm->recordSize); record->id=id; CHECK(unpinPage(&tm->bp,&ph)); return RC_OK;
}

RC startScan (RM_TableData *rel, RM_ScanHandle *scan, Expr *cond){ if (!rel || !rel->mgmtData) return RC_INVALID_HANDLE; ScanMgmt *sm=(ScanMgmt*)calloc(1,sizeof(ScanMgmt)); sm->cond=cond; sm->cursor.page=1; sm->cursor.slot=0; sm->lastPage=1000000; scan->rel=rel; scan->mgmtData=sm; return RC_OK; }

RC next (RM_ScanHandle *scan, Record *record){
  if (!scan || !scan->rel || !scan->mgmtData || !scan->rel->schema) return RC_INVALID_HANDLE;
  RM_TableData *rel=scan->rel; RM_TableMgmt *tm=(RM_TableMgmt*)rel->mgmtData; ScanMgmt *sm=(ScanMgmt*)scan->mgmtData;
  int nslots = slotsPerPage(tm);
  for (int page=sm->cursor.page; page<sm->lastPage; page++) {
    BM_PageHandle ph; if (pinPage(&tm->bp,&ph,page)!=RC_OK) break;
    int used=0; memcpy(&used, ph.data, sizeof(int));
    if (used>0) {
      unsigned char *bm=bitmapPtr(ph.data, tm);
      for (int slot=(page==sm->cursor.page? sm->cursor.slot:0); slot<nslots; slot++) {
        if (bm[slot]) {
          char *ptr=slotPtr(ph.data, tm, slot); memcpy(record->data, ptr, tm->recordSize); record->id.page=page; record->id.slot=slot;
          if (!sm->cond) { unpinPage(&tm->bp,&ph); sm->cursor.page=page; sm->cursor.slot=slot+1; return RC_OK; }
          Value *res; evalExpr(record, rel->schema, sm->cond, &res); bool pass=(res->dt==DT_BOOL && res->v.boolV); freeVal(res);
          if (pass) { unpinPage(&tm->bp,&ph); sm->cursor.page=page; sm->cursor.slot=slot+1; return RC_OK; }
        }
      }
    }
    unpinPage(&tm->bp,&ph); sm->cursor.slot=0;
  }
  return RC_RM_NO_MORE_TUPLES;
}

RC closeScan (RM_ScanHandle *scan){ if(!scan||!scan->mgmtData) return RC_INVALID_HANDLE; free(scan->mgmtData); scan->mgmtData=NULL; return RC_OK; }

int getRecordSize (Schema *schema){ return computeRecordSize(schema); }
Schema *createSchema (int numAttr, char **attrNames, DataType *dataTypes, int *typeLength, int keySize, int *keys){
  Schema *schema=(Schema*)malloc(sizeof(Schema)); schema->numAttr=numAttr;
  schema->attrNames=(char**)malloc(sizeof(char*)*numAttr); schema->dataTypes=(DataType*)malloc(sizeof(DataType)*numAttr); schema->typeLength=(int*)malloc(sizeof(int)*numAttr);
  schema->keyAttrs=(int*)malloc(sizeof(int)*keySize); schema->keySize=keySize;
  for(int i=0;i<numAttr;i++){ schema->attrNames[i]=(char*)malloc(strlen(attrNames[i])+1); strcpy(schema->attrNames[i], attrNames[i]); schema->dataTypes[i]=dataTypes[i]; schema->typeLength[i]=typeLength[i]; }
  for(int i=0;i<keySize;i++) schema->keyAttrs[i]=keys[i]; return schema;
}
RC freeSchema (Schema *schema){ if(!schema) return RC_OK; for(int i=0;i<schema->numAttr;i++) free(schema->attrNames[i]); free(schema->attrNames); free(schema->dataTypes); free(schema->typeLength); free(schema->keyAttrs); free(schema); return RC_OK; }

static int attrOffset(Schema *schema, int attrNum){ int off=0; for(int i=0;i<attrNum;i++){ switch(schema->dataTypes[i]){ case DT_INT: off+=sizeof(int); break; case DT_FLOAT: off+=sizeof(float); break; case DT_BOOL: off+=sizeof(bool); break; case DT_STRING: off+=schema->typeLength[i]; break; } } return off; }

RC createRecord (Record **record, Schema *schema){ *record=(Record*)malloc(sizeof(Record)); (*record)->id.page=-1; (*record)->id.slot=-1; (*record)->data=(char*)calloc(getRecordSize(schema),1); return RC_OK; }
RC freeRecord (Record *record){ if(!record) return RC_OK; free(record->data); free(record); return RC_OK; }

RC getAttr (Record *record, Schema *schema, int attrNum, Value **value){
  *value=(Value*)malloc(sizeof(Value)); DataType dt=schema->dataTypes[attrNum]; (*value)->dt=dt; char *base=record->data + attrOffset(schema, attrNum);
  if(dt==DT_INT) memcpy(&(*value)->v.intV, base, sizeof(int));
  else if(dt==DT_FLOAT) memcpy(&(*value)->v.floatV, base, sizeof(float));
  else if(dt==DT_BOOL) memcpy(&(*value)->v.boolV, base, sizeof(bool));
  else if(dt==DT_STRING){ int len=schema->typeLength[attrNum]; (*value)->v.stringV=(char*)malloc(len+1); memcpy((*value)->v.stringV, base, len); (*value)->v.stringV[len]='\0'; }
  return RC_OK;
}
RC setAttr (Record *record, Schema *schema, int attrNum, Value *value){
  DataType dt=schema->dataTypes[attrNum]; char *base=record->data + attrOffset(schema, attrNum);
  if(dt==DT_INT) memcpy(base, &value->v.intV, sizeof(int));
  else if(dt==DT_FLOAT) memcpy(base, &value->v.floatV, sizeof(float));
  else if(dt==DT_BOOL) memcpy(base, &value->v.boolV, sizeof(bool));
  else if(dt==DT_STRING){ int len=schema->typeLength[attrNum]; memset(base,0,len); strncpy(base, value->v.stringV, len); }
  return RC_OK;
}
