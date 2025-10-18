#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "buffer_mgr.h"
#include "buffer_mgr_stat.h"
#include "storage_mgr.h"
#include "dberror.h"
#include "dt.h"

#ifndef RC_INVALID_HANDLE
#define RC_INVALID_HANDLE 1001
#endif
#ifndef RC_PINNED_PAGES_IN_BUFFER
#define RC_PINNED_PAGES_IN_BUFFER 1002
#endif
#ifndef RC_BUFFER_POOL_FULL
#define RC_BUFFER_POOL_FULL 1003
#endif

typedef struct Frame { PageNumber pageNum; char *data; bool dirty; int fixCount; long long lastAccess; long long loadSeq; } Frame;
typedef struct PoolMgmt { SM_FileHandle fh; Frame *frames; int numFrames; long long tick; ReplacementStrategy strategy; int numReadIO; int numWriteIO; } PoolMgmt;

static int findFrameByPage(PoolMgmt *pm, PageNumber p){ for(int i=0;i<pm->numFrames;i++) if(pm->frames[i].pageNum==p) return i; return -1; }
static int findEmptyFrame(PoolMgmt *pm){ for(int i=0;i<pm->numFrames;i++) if(pm->frames[i].pageNum==-1) return i; return -1; }
static int chooseVictim(PoolMgmt *pm){ int v=-1; long long best=LLONG_MAX; for(int i=0;i<pm->numFrames;i++){ Frame *fr=&pm->frames[i]; if(fr->pageNum==-1||fr->fixCount!=0) continue; long long key=(pm->strategy==RS_LRU)?fr->lastAccess:fr->loadSeq; if(key<best){best=key; v=i;}} return v; }
static RC writeBackIfDirty(PoolMgmt *pm, int idx){ if(idx<0) return RC_OK; Frame *fr=&pm->frames[idx]; if(fr->pageNum==-1) return RC_OK; if(fr->dirty && fr->fixCount==0){ RC rc=writeBlock(fr->pageNum,&pm->fh,fr->data); if(rc!=RC_OK) return rc; pm->numWriteIO++; fr->dirty=false;} return RC_OK; }
static RC loadPageIntoFrame(PoolMgmt *pm, int idx, PageNumber pageNum){ if(pageNum>=pm->fh.totalNumPages){ RC rc=ensureCapacity(pageNum+1,&pm->fh); if(rc!=RC_OK) return rc;} RC rc=readBlock(pageNum,&pm->fh,pm->frames[idx].data); if(rc!=RC_OK) return rc; pm->numReadIO++; pm->frames[idx].pageNum=pageNum; pm->tick++; pm->frames[idx].loadSeq=pm->tick; pm->frames[idx].lastAccess=pm->tick; pm->frames[idx].dirty=false; pm->frames[idx].fixCount=0; return RC_OK; }

RC initBufferPool(BM_BufferPool *const bm, const char *const pageFileName, const int numPages, ReplacementStrategy strategy, void *stratData){
  (void)stratData; if(!bm||!pageFileName||numPages<=0) return RC_INVALID_HANDLE;
  PoolMgmt *pm=(PoolMgmt*)calloc(1,sizeof(PoolMgmt));
  pm->frames=(Frame*)calloc(numPages,sizeof(Frame)); pm->numFrames=numPages; pm->strategy=strategy; pm->tick=0; pm->numReadIO=0; pm->numWriteIO=0;
  RC rc=openPageFile((char*)pageFileName,&pm->fh); if(rc!=RC_OK){ free(pm->frames); free(pm); return rc; }
  for(int i=0;i<numPages;i++){ pm->frames[i].pageNum=-1; pm->frames[i].data=(char*)calloc(PAGE_SIZE,1); }
  bm->pageFile=strdup(pageFileName); bm->numPages=numPages; bm->strategy=strategy; bm->mgmtData=pm; return RC_OK;
}
RC shutdownBufferPool(BM_BufferPool *const bm){
  if(!bm||!bm->mgmtData) return RC_INVALID_HANDLE; PoolMgmt *pm=(PoolMgmt*)bm->mgmtData;
  for(int i=0;i<pm->numFrames;i++) if(pm->frames[i].fixCount>0) return RC_PINNED_PAGES_IN_BUFFER;
  for(int i=0;i<pm->numFrames;i++){ if(pm->frames[i].dirty && pm->frames[i].fixCount==0){ RC rc=writeBlock(pm->frames[i].pageNum,&pm->fh,pm->frames[i].data); if(rc!=RC_OK) return rc; pm->numWriteIO++; pm->frames[i].dirty=false; } }
  closePageFile(&pm->fh); for(int i=0;i<pm->numFrames;i++) free(pm->frames[i].data); free(pm->frames); free(bm->pageFile); free(pm); bm->mgmtData=NULL; return RC_OK;
}
RC forceFlushPool(BM_BufferPool *const bm){
  if(!bm||!bm->mgmtData) return RC_INVALID_HANDLE; PoolMgmt *pm=(PoolMgmt*)bm->mgmtData;
  for(int i=0;i<pm->numFrames;i++){ Frame *fr=&pm->frames[i]; if(fr->pageNum!=-1 && fr->dirty && fr->fixCount==0){ RC rc=writeBlock(fr->pageNum,&pm->fh,fr->data); if(rc!=RC_OK) return rc; pm->numWriteIO++; fr->dirty=false; } } return RC_OK;
}
RC markDirty (BM_BufferPool *const bm, BM_PageHandle *const page){ if(!bm||!bm->mgmtData||!page) return RC_INVALID_HANDLE; PoolMgmt *pm=(PoolMgmt*)bm->mgmtData; int idx=findFrameByPage(pm,page->pageNum); if(idx<0) return RC_READ_NON_EXISTING_PAGE; pm->frames[idx].dirty=true; return RC_OK; }
RC unpinPage (BM_BufferPool *const bm, BM_PageHandle *const page){ if(!bm||!bm->mgmtData||!page) return RC_INVALID_HANDLE; PoolMgmt *pm=(PoolMgmt*)bm->mgmtData; int idx=findFrameByPage(pm,page->pageNum); if(idx<0) return RC_READ_NON_EXISTING_PAGE; if(pm->frames[idx].fixCount>0) pm->frames[idx].fixCount--; if(pm->frames[idx].fixCount<0) pm->frames[idx].fixCount=0; return RC_OK; }
RC forcePage (BM_BufferPool *const bm, BM_PageHandle *const page){ if(!bm||!bm->mgmtData||!page) return RC_INVALID_HANDLE; PoolMgmt *pm=(PoolMgmt*)bm->mgmtData; int idx=findFrameByPage(pm,page->pageNum); if(idx<0) return RC_READ_NON_EXISTING_PAGE; RC rc=writeBlock(pm->frames[idx].pageNum,&pm->fh,pm->frames[idx].data); if(rc!=RC_OK) return rc; pm->numWriteIO++; pm->frames[idx].dirty=false; return RC_OK; }
RC pinPage (BM_BufferPool *const bm, BM_PageHandle *const page, const PageNumber pageNum){
  if(!bm||!bm->mgmtData||!page) return RC_INVALID_HANDLE; PoolMgmt *pm=(PoolMgmt*)bm->mgmtData;
  int idx=findFrameByPage(pm,pageNum); if(idx>=0){ pm->frames[idx].fixCount++; pm->tick++; pm->frames[idx].lastAccess=pm->tick; page->pageNum=pageNum; page->data=pm->frames[idx].data; return RC_OK; }
  int empty=findEmptyFrame(pm); if(empty>=0){ RC rc=loadPageIntoFrame(pm,empty,pageNum); if(rc!=RC_OK) return rc; pm->frames[empty].fixCount=1; page->pageNum=pageNum; page->data=pm->frames[empty].data; return RC_OK; }
  int victim=chooseVictim(pm); if(victim<0) return RC_BUFFER_POOL_FULL; RC rc=writeBackIfDirty(pm,victim); if(rc!=RC_OK) return rc; rc=loadPageIntoFrame(pm,victim,pageNum); if(rc!=RC_OK) return rc; pm->frames[victim].fixCount=1; page->pageNum=pageNum; page->data=pm->frames[victim].data; return RC_OK;
}
PageNumber *getFrameContents (BM_BufferPool *const bm){ PoolMgmt *pm=(PoolMgmt*)bm->mgmtData; PageNumber *arr=(PageNumber*)malloc(sizeof(PageNumber)*pm->numFrames); for(int i=0;i<pm->numFrames;i++) arr[i]=pm->frames[i].pageNum; return arr; }
bool *getDirtyFlags (BM_BufferPool *const bm){ PoolMgmt *pm=(PoolMgmt*)bm->mgmtData; bool *arr=(bool*)malloc(sizeof(bool)*pm->numFrames); for(int i=0;i<pm->numFrames;i++) arr[i]= pm->frames[i].pageNum==-1? false: pm->frames[i].dirty; return arr; }
int *getFixCounts (BM_BufferPool *const bm){ PoolMgmt *pm=(PoolMgmt*)bm->mgmtData; int *arr=(int*)malloc(sizeof(int)*pm->numFrames); for(int i=0;i<pm->numFrames;i++) arr[i]= pm->frames[i].pageNum==-1? 0: pm->frames[i].fixCount; return arr; }
int getNumReadIO (BM_BufferPool *const bm){ return ((PoolMgmt*)bm->mgmtData)->numReadIO; }
int getNumWriteIO (BM_BufferPool *const bm){ return ((PoolMgmt*)bm->mgmtData)->numWriteIO; }
