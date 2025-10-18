#include "buffer_mgr_stat.h"
#include <stdlib.h>
#include <stdio.h>
char *sprintPoolContent (BM_BufferPool *const bm) {
  char *buf = (char*)malloc(64); sprintf(buf, "{%s %d}:", bm->strategy==RS_LRU?"LRU":"FIFO", bm->numPages); return buf;
}
